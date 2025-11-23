#include "lux_sensor_dfrobot.h"
#include "rs485_drv.h"
#include "config_store.h"
#include "esp_log.h"
#include <string.h>
#include <math.h>

static const char *TAG = "lux_dfrobot";

// Default configuration
#define DEFAULT_SENSOR_ADDR     0x01
#define DEFAULT_READ_INTERVAL   200  // ms

// Modbus function codes
#define MODBUS_READ_HOLDING_REGS    0x03

// Register addresses
#define REG_LUX_LOW     0x0000
#define REG_LUX_HIGH    0x0001

// Retry configuration
#define MAX_CONSECUTIVE_FAILURES    3
#define RETRY_INTERVAL_MS          500

// Sensor state
typedef struct {
    uint8_t sensor_addr;
    uint32_t read_interval_ms;
    float last_lux;
    uint8_t fault_count;
    bool is_faulted;
    bool initialized;
} lux_sensor_state_t;

static lux_sensor_state_t s_sensor = {
    .sensor_addr = DEFAULT_SENSOR_ADDR,
    .read_interval_ms = DEFAULT_READ_INTERVAL,
    .last_lux = 0.0f,
    .fault_count = 0,
    .is_faulted = false,
    .initialized = false
};

/**
 * @brief Calculate Modbus CRC-16
 *
 * @param data Data buffer
 * @param len Length of data
 * @return uint16_t CRC value
 */
static uint16_t modbus_crc16(const uint8_t* data, size_t len)
{
    uint16_t crc = 0xFFFF;

    for (size_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (int j = 0; j < 8; j++) {
            if (crc & 0x0001) {
                crc = (crc >> 1) ^ 0xA001;
            } else {
                crc = crc >> 1;
            }
        }
    }

    return crc;
}

/**
 * @brief Handle sensor communication error
 *
 * @param msg Error message
 */
static void handle_error(const char* msg)
{
    ESP_LOGW(TAG, "Sensor error: %s", msg);
    s_sensor.fault_count++;

    if (s_sensor.fault_count >= MAX_CONSECUTIVE_FAILURES) {
        s_sensor.is_faulted = true;
        ESP_LOGE(TAG, "Sensor marked as faulted after %d failures", s_sensor.fault_count);
    }
}

esp_err_t lux_sensor_dfrobot_init(void)
{
    if (s_sensor.initialized) {
        ESP_LOGW(TAG, "Already initialized");
        return ESP_OK;
    }

    // Load configuration from config_store
    uint32_t addr = DEFAULT_SENSOR_ADDR;
    uint32_t interval = DEFAULT_READ_INTERVAL;

    config_store_get_u32("cfg", "rs485/address", &addr);
    config_store_get_u32("cfg", "sensor/read_interval_ms", &interval);

    // Validate sensor address (1-247 for Modbus)
    if (addr < 1 || addr > 247) {
        ESP_LOGW(TAG, "Invalid sensor address %lu, using default %d", addr, DEFAULT_SENSOR_ADDR);
        addr = DEFAULT_SENSOR_ADDR;
    }

    s_sensor.sensor_addr = (uint8_t)addr;
    s_sensor.read_interval_ms = interval;

    ESP_LOGI(TAG, "Initializing lux sensor: addr=0x%02X, interval=%lu ms",
             s_sensor.sensor_addr, s_sensor.read_interval_ms);

    // Initialize RS-485 driver (if not already done)
    esp_err_t err = rs485_drv_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "RS-485 driver init failed: %s", esp_err_to_name(err));
        return err;
    }

    // Reset state
    s_sensor.last_lux = 0.0f;
    s_sensor.fault_count = 0;
    s_sensor.is_faulted = false;
    s_sensor.initialized = true;

    ESP_LOGI(TAG, "Lux sensor initialized successfully");

    // Optional: Test communication with initial read
    float test_lux = 0.0f;
    err = lux_sensor_dfrobot_read(&test_lux);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Initial sensor read failed (sensor may not be connected yet)");
    } else {
        ESP_LOGI(TAG, "Initial lux reading: %.1f lux", test_lux);
    }

    return ESP_OK;
}

esp_err_t lux_sensor_dfrobot_read(float* lux_out)
{
    if (!s_sensor.initialized) {
        ESP_LOGE(TAG, "Sensor not initialized");
        return ESP_ERR_INVALID_STATE;
    }

    if (lux_out == NULL) {
        ESP_LOGE(TAG, "Invalid parameter");
        return ESP_ERR_INVALID_ARG;
    }

    // Build Modbus RTU request frame
    // Format: [Addr][Func][RegH][RegL][LenH][LenL][CRCH][CRCL]
    uint8_t request[8];
    request[0] = s_sensor.sensor_addr;          // Address
    request[1] = MODBUS_READ_HOLDING_REGS;      // Function code
    request[2] = (REG_LUX_LOW >> 8) & 0xFF;     // Register high byte
    request[3] = REG_LUX_LOW & 0xFF;            // Register low byte
    request[4] = 0x00;                          // Length high byte
    request[5] = 0x02;                          // Length low byte (read 2 registers)

    // Calculate and append CRC
    uint16_t crc = modbus_crc16(request, 6);
    request[6] = crc & 0xFF;                    // CRC low byte
    request[7] = (crc >> 8) & 0xFF;             // CRC high byte

    // Send request
    esp_err_t err = rs485_drv_send(request, sizeof(request));
    if (err != ESP_OK) {
        handle_error("Send failed");
        *lux_out = s_sensor.last_lux;  // Return last valid reading
        return err;
    }

    // Receive response
    // Expected format: [Addr][Func][Bytes][LowH][LowL][HighH][HighL][CRCH][CRCL]
    // Total: 9 bytes
    uint8_t response[16];
    size_t resp_len = 0;
    err = rs485_drv_recv(response, sizeof(response), &resp_len, 500);  // 500ms timeout
    if (err != ESP_OK) {
        handle_error("Receive timeout");
        *lux_out = s_sensor.last_lux;  // Return last valid reading
        return err;
    }

    // Validate response length
    if (resp_len != 9) {
        handle_error("Invalid response length");
        ESP_LOGW(TAG, "Expected 9 bytes, got %zu", resp_len);
        *lux_out = s_sensor.last_lux;
        return ESP_ERR_INVALID_RESPONSE;
    }

    // Validate address and function code
    if (response[0] != s_sensor.sensor_addr) {
        handle_error("Address mismatch");
        ESP_LOGW(TAG, "Expected addr 0x%02X, got 0x%02X", s_sensor.sensor_addr, response[0]);
        *lux_out = s_sensor.last_lux;
        return ESP_ERR_INVALID_RESPONSE;
    }

    if (response[1] != MODBUS_READ_HOLDING_REGS) {
        handle_error("Function code mismatch");
        ESP_LOGW(TAG, "Expected func 0x%02X, got 0x%02X", MODBUS_READ_HOLDING_REGS, response[1]);
        *lux_out = s_sensor.last_lux;
        return ESP_ERR_INVALID_RESPONSE;
    }

    // Validate byte count
    if (response[2] != 0x04) {
        handle_error("Byte count mismatch");
        ESP_LOGW(TAG, "Expected 4 data bytes, got %d", response[2]);
        *lux_out = s_sensor.last_lux;
        return ESP_ERR_INVALID_RESPONSE;
    }

    // Verify CRC
    uint16_t recv_crc = response[resp_len - 2] | (response[resp_len - 1] << 8);
    uint16_t calc_crc = modbus_crc16(response, resp_len - 2);
    if (recv_crc != calc_crc) {
        handle_error("CRC mismatch");
        ESP_LOGW(TAG, "CRC error: received 0x%04X, calculated 0x%04X", recv_crc, calc_crc);
        *lux_out = s_sensor.last_lux;
        return ESP_ERR_INVALID_CRC;
    }

    // Extract lux value (32-bit across two 16-bit registers)
    // Data bytes: [3]=LowH, [4]=LowL, [5]=HighH, [6]=HighL
    uint16_t lux_low = (response[3] << 8) | response[4];
    uint16_t lux_high = (response[5] << 8) | response[6];
    uint32_t lux_raw = ((uint32_t)lux_high << 16) | lux_low;
    float lux = (float)lux_raw;

    // Validate range (0-200,000 lux per DFrobot spec)
    if (lux < 0.0f || lux > 200000.0f) {
        ESP_LOGW(TAG, "Lux value out of range: %.1f (clamping)", lux);
        lux = (lux < 0.0f) ? 0.0f : 200000.0f;
    }

    // Update state (successful read)
    s_sensor.last_lux = lux;
    s_sensor.fault_count = 0;
    s_sensor.is_faulted = false;
    *lux_out = lux;

    ESP_LOGD(TAG, "Lux reading: %.1f lux", lux);

    return ESP_OK;
}

bool lux_sensor_dfrobot_is_faulted(void)
{
    return s_sensor.is_faulted;
}

float lux_sensor_dfrobot_get_last_lux(void)
{
    return s_sensor.last_lux;
}

uint8_t lux_sensor_dfrobot_get_fault_count(void)
{
    return s_sensor.fault_count;
}
