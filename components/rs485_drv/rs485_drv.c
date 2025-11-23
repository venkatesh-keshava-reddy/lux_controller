#include "rs485_drv.h"
#include "esp_log.h"
#include "driver/uart.h"
#include "driver/gpio.h"
#include "config_store.h"
#include <string.h>

static const char *TAG = "rs485_drv";

// Default configuration (ESP32-S3)
#define DEFAULT_UART_NUM    1
#define DEFAULT_TX_PIN      17
#define DEFAULT_RX_PIN      18
#define DEFAULT_DE_PIN      19
#define DEFAULT_BAUD_RATE   9600

// UART buffer sizes
#define RX_BUF_SIZE         512
#define TX_BUF_SIZE         0  // Blocking send

// Driver state
typedef struct {
    uart_port_t uart_num;
    gpio_num_t de_pin;
    uint32_t baud_rate;
    bool initialized;
} rs485_state_t;

static rs485_state_t s_state = {
    .uart_num = UART_NUM_1,
    .de_pin = GPIO_NUM_19,
    .baud_rate = 9600,
    .initialized = false
};

esp_err_t rs485_drv_init(void)
{
    if (s_state.initialized) {
        ESP_LOGW(TAG, "Already initialized");
        return ESP_OK;
    }

    // Load configuration from config_store with defaults
    uint32_t uart_num = DEFAULT_UART_NUM;
    uint32_t tx_pin = DEFAULT_TX_PIN;
    uint32_t rx_pin = DEFAULT_RX_PIN;
    uint32_t de_pin = DEFAULT_DE_PIN;
    uint32_t baud = DEFAULT_BAUD_RATE;

    // Load from NVS (ignore errors, use defaults)
    config_store_get_u32("cfg", "rs485/uart", &uart_num);
    config_store_get_u32("cfg", "rs485/tx", &tx_pin);
    config_store_get_u32("cfg", "rs485/rx", &rx_pin);
    config_store_get_u32("cfg", "rs485/de", &de_pin);
    config_store_get_u32("cfg", "rs485/baud", &baud);

    // Validate UART number
    if (uart_num > UART_NUM_MAX) {
        ESP_LOGW(TAG, "Invalid UART number %lu, using default %d", uart_num, DEFAULT_UART_NUM);
        uart_num = DEFAULT_UART_NUM;
    }

    // Validate GPIO pins (basic check)
    if (tx_pin > 48 || rx_pin > 48 || de_pin > 48) {
        ESP_LOGE(TAG, "Invalid GPIO pins (TX=%lu, RX=%lu, DE=%lu)", tx_pin, rx_pin, de_pin);
        return ESP_ERR_INVALID_ARG;
    }

    // Validate baud rate
    if (baud != 2400 && baud != 4800 && baud != 9600) {
        ESP_LOGW(TAG, "Invalid baud rate %lu, using default %d", baud, DEFAULT_BAUD_RATE);
        baud = DEFAULT_BAUD_RATE;
    }

    // Store validated config
    s_state.uart_num = (uart_port_t)uart_num;
    s_state.de_pin = (gpio_num_t)de_pin;
    s_state.baud_rate = baud;

    ESP_LOGI(TAG, "Initializing RS-485: UART%d, TX=%lu, RX=%lu, DE=%lu, baud=%lu",
             uart_num, tx_pin, rx_pin, de_pin, baud);

    // Configure UART
    uart_config_t uart_config = {
        .baud_rate = baud,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    };

    esp_err_t err = uart_param_config(s_state.uart_num, &uart_config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "UART param config failed: %s", esp_err_to_name(err));
        return err;
    }

    // Set UART pins
    err = uart_set_pin(s_state.uart_num, tx_pin, rx_pin, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "UART set pin failed: %s", esp_err_to_name(err));
        return err;
    }

    // Install UART driver
    err = uart_driver_install(s_state.uart_num, RX_BUF_SIZE, TX_BUF_SIZE, 0, NULL, 0);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "UART driver install failed: %s", esp_err_to_name(err));
        return err;
    }

    // Configure DE/RE GPIO (output, default low = receive mode)
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << de_pin),
        .mode = GPIO_MODE_OUTPUT,
        .pull_down_en = GPIO_PULLDOWN_ENABLE,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };

    err = gpio_config(&io_conf);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "GPIO config failed: %s", esp_err_to_name(err));
        uart_driver_delete(s_state.uart_num);
        return err;
    }

    // Set DE/RE to receive mode (low)
    gpio_set_level(s_state.de_pin, 0);

    s_state.initialized = true;
    ESP_LOGI(TAG, "RS-485 driver initialized successfully");

    return ESP_OK;
}

esp_err_t rs485_drv_send(const uint8_t* data, size_t len)
{
    if (!s_state.initialized) {
        ESP_LOGE(TAG, "Driver not initialized");
        return ESP_ERR_INVALID_STATE;
    }

    if (data == NULL || len == 0) {
        ESP_LOGE(TAG, "Invalid parameters");
        return ESP_ERR_INVALID_ARG;
    }

    // Set DE/RE high (transmit mode)
    gpio_set_level(s_state.de_pin, 1);

    // Flush RX buffer to clear any stale data
    uart_flush_input(s_state.uart_num);

    // Send data
    int written = uart_write_bytes(s_state.uart_num, data, len);
    if (written != len) {
        ESP_LOGE(TAG, "UART write failed: wrote %d/%zu bytes", written, len);
        gpio_set_level(s_state.de_pin, 0);  // Back to receive mode
        return ESP_FAIL;
    }

    // Wait for transmission to complete
    esp_err_t err = uart_wait_tx_done(s_state.uart_num, pdMS_TO_TICKS(100));
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "UART wait TX done timeout");
    }

    // Short delay for transceiver settling
    vTaskDelay(pdMS_TO_TICKS(2));

    // Set DE/RE low (receive mode)
    gpio_set_level(s_state.de_pin, 0);

    ESP_LOGD(TAG, "Sent %zu bytes", len);

    return ESP_OK;
}

esp_err_t rs485_drv_recv(uint8_t* buf, size_t buf_len, size_t* out_len, uint32_t timeout_ms)
{
    if (!s_state.initialized) {
        ESP_LOGE(TAG, "Driver not initialized");
        return ESP_ERR_INVALID_STATE;
    }

    if (buf == NULL || out_len == NULL || buf_len == 0) {
        ESP_LOGE(TAG, "Invalid parameters");
        return ESP_ERR_INVALID_ARG;
    }

    // Ensure DE/RE is low (receive mode)
    gpio_set_level(s_state.de_pin, 0);

    // Read data with timeout
    int len = uart_read_bytes(s_state.uart_num, buf, buf_len, pdMS_TO_TICKS(timeout_ms));

    if (len <= 0) {
        *out_len = 0;
        ESP_LOGD(TAG, "Receive timeout (%lu ms)", timeout_ms);
        return ESP_ERR_TIMEOUT;
    }

    *out_len = len;
    ESP_LOGD(TAG, "Received %d bytes", len);

    return ESP_OK;
}
