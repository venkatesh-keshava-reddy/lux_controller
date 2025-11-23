# RS-485 Driver Implementation Plan

## Component: `rs485_drv`

**Location:** `components/rs485_drv/`

**Purpose:** Low-level UART communication with RS-485 transceiver, including DE/RE control for half-duplex operation.

## API (Already Defined)

```c
esp_err_t rs485_drv_init(void);
esp_err_t rs485_drv_send(const uint8_t* data, size_t len);
esp_err_t rs485_drv_recv(uint8_t* buf, size_t buf_len, size_t* out_len, uint32_t timeout_ms);
```

## Configuration

### Default Values (Overridable via config_store)
- UART port: `UART_NUM_1`
- TX GPIO: `17`
- RX GPIO: `18`
- DE/RE GPIO: `19` (Driver Enable / Receiver Enable, active high for transmit)
- Baud rate: `9600`
- Data bits: `8`
- Parity: `None`
- Stop bits: `1`

### Config Store Keys (Namespace: "cfg")
- `rs485/uart`: UART port number (0, 1, 2)
- `rs485/tx`: TX GPIO pin
- `rs485/rx`: RX GPIO pin
- `rs485/de`: DE/RE control GPIO pin
- `rs485/baud`: Baud rate

## Implementation Details

### Initialization (`rs485_drv_init`)

1. **Load configuration from config_store:**
   ```c
   uint32_t uart_num, tx_pin, rx_pin, de_pin, baud;
   config_store_get_u32("cfg", "rs485/uart", &uart_num);
   config_store_get_u32("cfg", "rs485/tx", &tx_pin);
   // ... (use defaults if keys missing)
   ```

2. **Configure UART:**
   ```c
   uart_config_t uart_config = {
       .baud_rate = baud,
       .data_bits = UART_DATA_8_BITS,
       .parity = UART_PARITY_DISABLE,
       .stop_bits = UART_STOP_BITS_1,
       .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
       .source_clk = UART_SCLK_DEFAULT,
   };
   uart_param_config(uart_num, &uart_config);
   ```

3. **Set UART pins:**
   ```c
   uart_set_pin(uart_num, tx_pin, rx_pin, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
   ```

4. **Install UART driver:**
   ```c
   uart_driver_install(uart_num, BUF_SIZE * 2, 0, 0, NULL, 0);
   ```
   - RX buffer: 256-512 bytes (sufficient for Modbus frames)
   - TX buffer: 0 (blocking send)

5. **Configure DE/RE GPIO:**
   ```c
   gpio_config_t io_conf = {
       .pin_bit_mask = (1ULL << de_pin),
       .mode = GPIO_MODE_OUTPUT,
       .pull_down_en = GPIO_PULLDOWN_ENABLE,
       .pull_up_en = GPIO_PULLUP_DISABLE,
       .intr_type = GPIO_INTR_DISABLE,
   };
   gpio_config(&io_conf);
   gpio_set_level(de_pin, 0); // Receive mode by default
   ```

### Send (`rs485_drv_send`)

**Purpose:** Send a Modbus RTU frame with proper DE/RE control.

**Steps:**
1. **Validate parameters:**
   - Check `data != NULL`, `len > 0`
   - Return `ESP_ERR_INVALID_ARG` if invalid

2. **Set DE/RE high (transmit mode):**
   ```c
   gpio_set_level(de_pin, 1);
   ```

3. **Flush RX buffer (clear any stale data):**
   ```c
   uart_flush_input(uart_num);
   ```

4. **Send data:**
   ```c
   int written = uart_write_bytes(uart_num, data, len);
   if (written != len) return ESP_FAIL;
   ```

5. **Wait for transmission to complete:**
   ```c
   uart_wait_tx_done(uart_num, pdMS_TO_TICKS(100));
   ```

6. **Add short delay for transceiver switching:**
   ```c
   vTaskDelay(pdMS_TO_TICKS(2)); // 2ms settling time
   ```

7. **Set DE/RE low (receive mode):**
   ```c
   gpio_set_level(de_pin, 0);
   ```

8. **Return ESP_OK**

### Receive (`rs485_drv_recv`)

**Purpose:** Receive a Modbus RTU response frame with timeout.

**Steps:**
1. **Validate parameters:**
   - Check `buf != NULL`, `buf_len > 0`, `out_len != NULL`
   - Return `ESP_ERR_INVALID_ARG` if invalid

2. **Ensure DE/RE is low (receive mode):**
   ```c
   gpio_set_level(de_pin, 0);
   ```

3. **Read data with timeout:**
   ```c
   int len = uart_read_bytes(uart_num, buf, buf_len, pdMS_TO_TICKS(timeout_ms));
   if (len <= 0) {
       *out_len = 0;
       return ESP_ERR_TIMEOUT;
   }
   *out_len = len;
   ```

4. **Return ESP_OK**

## Error Handling

- **Invalid parameters:** Return `ESP_ERR_INVALID_ARG`
- **UART init failure:** Log error and abort (critical)
- **Timeout on receive:** Return `ESP_ERR_TIMEOUT`
- **Send failure:** Return `ESP_FAIL`

## Testing

### Unit Tests (Optional)
- Test send/recv with loopback (TX->RX short)
- Verify DE/RE switching logic

### Integration Tests
- Communicate with actual DFrobot sensor
- Verify Modbus frame timing

## Dependencies

- ESP-IDF components: `driver` (UART, GPIO)
- Framework components: `config_store`

## Notes

- **Half-duplex:** RS-485 requires proper DE/RE control. DE=1 enables transmitter, DE=0 enables receiver.
- **Timing:** Short delay after TX to allow transceiver settling before switching to RX.
- **Flush RX:** Always flush before sending to avoid reading echo or stale data.
- **Thread safety:** This driver is NOT thread-safe. Caller must serialize access (or add mutex).

## Future Enhancements

- Add mutex for thread-safe operation
- Support full-duplex RS-422 (no DE/RE control needed)
- DMA for high-speed transfers (not needed for Modbus at 9600 baud)
