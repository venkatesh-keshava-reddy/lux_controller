# DFrobot Lux Sensor Implementation Plan

## Component: `lux_sensor_dfrobot`

**Location:** `components/lux_sensor_dfrobot/`

**Purpose:** High-level wrapper for DFrobot RS-485 lux sensor using Modbus-RTU protocol.

## API (Already Defined)

```c
esp_err_t lux_sensor_dfrobot_init(void);
esp_err_t lux_sensor_dfrobot_read(float* lux_out);
```

## DFrobot Sensor Protocol (Modbus-RTU)

### Specifications
- **Protocol:** Modbus-RTU
- **Default address:** 0x01
- **Baud rate:** 9600 (configurable: 2400, 4800, 9600)
- **Range:** 0-200,000 lux
- **Function codes:**
  - 0x03: Read holding registers
  - 0x06: Write single register

### Register Map
| Address | Description | Type | Notes |
|---------|-------------|------|-------|
| 0x0000 | Illumination low byte | uint16 | LSB of lux value |
| 0x0001 | Illumination high byte | uint16 | MSB of lux value |
| 0x0002 | Device address | uint16 | Modbus slave address |
| 0x0003 | Baud rate | uint16 | 0=2400, 1=4800, 2=9600 |
| 0x0004 | Software version | uint16 | Read-only |

### Lux Value Encoding
- Lux value is 32-bit unsigned integer split across two 16-bit registers
- **Low byte (0x0000):** Lower 16 bits
- **High byte (0x0001):** Upper 16 bits
- **Calculation:** `lux = (high << 16) | low`

### Read Illumination Command

**Request frame (8 bytes):**
```
[Addr] [Func] [RegH] [RegL] [LenH] [LenL] [CRCH] [CRCL]
 0x01   0x03   0x00   0x00   0x00   0x02   CRC16
```
- Addr: 0x01 (sensor address)
- Func: 0x03 (read holding registers)
- Reg: 0x0000 (starting register)
- Len: 0x0002 (read 2 registers)
- CRC: Modbus CRC-16

**Response frame (9 bytes):**
```
[Addr] [Func] [Bytes] [LowH] [LowL] [HighH] [HighL] [CRCH] [CRCL]
 0x01   0x03   0x04    ...lux_low...  ...lux_high...  CRC16
```
- Bytes: 0x04 (4 bytes of data)
- Data: 4 bytes representing lux value

**Example:**
- Response: `01 03 04 00 64 00 00 FA 33`
- Low: 0x0064 = 100
- High: 0x0000 = 0
- Lux: (0 << 16) | 100 = 100 lux

## Configuration

### Config Store Keys (Namespace: "cfg")
- `rs485/address`: Sensor Modbus address (default: 0x01)
- `sensor/read_interval_ms`: Poll interval (default: 200ms)

## Implementation Details

### Internal State
```c
typedef struct {
    uint8_t sensor_addr;      // Modbus address
    uint32_t read_interval_ms; // Poll interval
    float last_lux;           // Last valid reading
    uint8_t fault_count;      // Consecutive failure counter
    bool is_faulted;          // Fault flag
} lux_sensor_state_t;

static lux_sensor_state_t s_sensor_state;
```

### Initialization (`lux_sensor_dfrobot_init`)

1. **Load configuration:**
   ```c
   uint32_t addr = 0x01;
   config_store_get_u32("cfg", "rs485/address", &addr);
   s_sensor_state.sensor_addr = (uint8_t)addr;

   uint32_t interval = 200;
   config_store_get_u32("cfg", "sensor/read_interval_ms", &interval);
   s_sensor_state.read_interval_ms = interval;
   ```

2. **Initialize RS-485 driver:**
   ```c
   esp_err_t err = rs485_drv_init();
   if (err != ESP_OK) {
       ESP_LOGE(TAG, "RS-485 init failed: %d", err);
       return err;
   }
   ```

3. **Initialize state:**
   ```c
   s_sensor_state.last_lux = 0.0f;
   s_sensor_state.fault_count = 0;
   s_sensor_state.is_faulted = false;
   ```

4. **Test communication (optional):**
   - Perform one read to verify sensor is responding
   - Log warning if initial read fails (don't abort)

5. **Return ESP_OK**

### Read Lux (`lux_sensor_dfrobot_read`)

**Purpose:** Read current illumination value from sensor.

**Steps:**

1. **Build Modbus request frame:**
   ```c
   uint8_t request[8];
   request[0] = s_sensor_state.sensor_addr; // Address
   request[1] = 0x03;                       // Function: Read holding registers
   request[2] = 0x00;                       // Reg high byte
   request[3] = 0x00;                       // Reg low byte (0x0000)
   request[4] = 0x00;                       // Length high byte
   request[5] = 0x02;                       // Length low byte (2 registers)
   uint16_t crc = modbus_crc16(request, 6);
   request[6] = crc & 0xFF;                 // CRC low
   request[7] = (crc >> 8) & 0xFF;          // CRC high
   ```

2. **Send request:**
   ```c
   esp_err_t err = rs485_drv_send(request, 8);
   if (err != ESP_OK) {
       handle_error("Send failed");
       return err;
   }
   ```

3. **Receive response:**
   ```c
   uint8_t response[16]; // Buffer for response
   size_t resp_len = 0;
   err = rs485_drv_recv(response, sizeof(response), &resp_len, 500); // 500ms timeout
   if (err != ESP_OK) {
       handle_error("Receive timeout");
       return err;
   }
   ```

4. **Validate response:**
   - Check length: Should be 9 bytes
   - Check address: Should match request
   - Check function: Should be 0x03
   - Check byte count: Should be 0x04
   - **Verify CRC:**
     ```c
     uint16_t recv_crc = response[resp_len - 2] | (response[resp_len - 1] << 8);
     uint16_t calc_crc = modbus_crc16(response, resp_len - 2);
     if (recv_crc != calc_crc) {
         handle_error("CRC mismatch");
         return ESP_ERR_INVALID_CRC;
     }
     ```

5. **Extract lux value:**
   ```c
   uint16_t lux_low = (response[3] << 8) | response[4];
   uint16_t lux_high = (response[5] << 8) | response[6];
   uint32_t lux_raw = ((uint32_t)lux_high << 16) | lux_low;
   float lux = (float)lux_raw;
   ```

6. **Update state:**
   ```c
   s_sensor_state.last_lux = lux;
   s_sensor_state.fault_count = 0;
   s_sensor_state.is_faulted = false;
   *lux_out = lux;
   ```

7. **Return ESP_OK**

### Error Handling (`handle_error`)

**Purpose:** Track consecutive failures and set fault flag.

```c
#define MAX_CONSECUTIVE_FAILURES 3
#define RETRY_INTERVAL_MS 500  // Fixed interval between retries

static void handle_error(const char* msg) {
    ESP_LOGW(TAG, "Sensor error: %s", msg);
    s_sensor_state.fault_count++;

    if (s_sensor_state.fault_count >= MAX_CONSECUTIVE_FAILURES) {
        s_sensor_state.is_faulted = true;
        ESP_LOGE(TAG, "Sensor marked as faulted after %d failures",
                 s_sensor_state.fault_count);
    }
}
```

**Retry Strategy (Fixed Interval):**
- On communication failure, retry immediately (next read cycle)
- Fixed retry interval: 500ms (same as normal read interval)
- No exponential backoff for PoC (keeps implementation simple)
- After MAX_CONSECUTIVE_FAILURES (3), mark sensor as faulted

**Behavior:**
- Retry on failure (up to 3 consecutive failures)
- After 3 failures, set `is_faulted = true`
- Hold last valid lux reading
- Reset fault count on successful read
- Fault auto-clears on next successful read (recovery)

### Status Query (Add to API)

```c
bool lux_sensor_dfrobot_is_faulted(void) {
    return s_sensor_state.is_faulted;
}

float lux_sensor_dfrobot_get_last_lux(void) {
    return s_sensor_state.last_lux;
}
```

## Modbus CRC-16 Implementation

**Algorithm:** Modbus RTU uses CRC-16 with polynomial 0xA001 (reversed 0x8005).

```c
static uint16_t modbus_crc16(const uint8_t* data, size_t len) {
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
```

## Error Codes

- `ESP_OK`: Success
- `ESP_ERR_TIMEOUT`: No response from sensor
- `ESP_ERR_INVALID_CRC`: CRC mismatch in response
- `ESP_ERR_INVALID_RESPONSE`: Malformed response
- `ESP_ERR_INVALID_ARG`: NULL pointer passed

## Testing

### Unit Tests
- Test CRC-16 calculation with known values
- Test frame parsing with mock responses

### Integration Tests
- Read actual sensor and verify reasonable values (0-200,000 lux)
- Test fault recovery after temporary disconnect

## Dependencies

- `rs485_drv`: Low-level UART communication
- `config_store`: Configuration storage
- ESP-IDF components: `log`

## Notes

- **Blocking operation:** Reads are synchronous with timeout
- **Thread safety:** NOT thread-safe, caller must serialize access
- **Fault recovery:** Automatically recovers when sensor responds again
- **CRC validation:** Always validate CRC to ensure data integrity

## Future Enhancements

- Add mutex for thread-safe operation
- Support sensor configuration (change address, baud rate)
- Add periodic background task for continuous monitoring
- Implement exponential backoff on failures