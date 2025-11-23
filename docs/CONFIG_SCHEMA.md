# Configuration Schema

## Overview

All configuration is stored in ESP-IDF NVS (Non-Volatile Storage) via the `config_store` component. The namespace is `"cfg"` for all controller settings.

## Namespace: `"cfg"`

### Device Identity

| Key | Type | Default | Description |
|-----|------|---------|-------------|
| `ctrl/name` | string | `"Controller-<MAC>"` | Device name for discovery/telemetry. MAC suffix is last 3 bytes of WiFi MAC in hex (e.g., "Controller-A1B2C3"). |
| `ctrl/api_port` | u32 | `8080` | HTTP API server port |
| `ctrl/udp_port` | u32 | `8888` | UDP discovery listener port |

**Example MAC-based name generation:**
```c
uint8_t mac[6];
esp_wifi_get_mac(ESP_IF_WIFI_STA, mac);
snprintf(name, sizeof(name), "Controller-%02X%02X%02X", mac[3], mac[4], mac[5]);
```

---

### RS-485 Configuration

| Key | Type | Default | Description |
|-----|------|---------|-------------|
| `rs485/uart` | u32 | `1` | UART port number (0, 1, or 2) |
| `rs485/tx` | u32 | `17` | TX GPIO pin (ESP32-S3) |
| `rs485/rx` | u32 | `18` | RX GPIO pin (ESP32-S3) |
| `rs485/de` | u32 | `19` | DE/RE control GPIO (active high for TX) |
| `rs485/baud` | u32 | `9600` | Baud rate (2400, 4800, or 9600) |
| `rs485/address` | u32 | `0x01` | Modbus slave address of sensor |

**Notes:**
- DE/RE pin controls half-duplex transceiver direction
- UART1 recommended to avoid conflict with UART0 (console)
- GPIO pins must be valid for the ESP32 variant

---

### PWM Configuration

| Key | Type | Default | Description |
|-----|------|---------|-------------|
| `pwm/gpio` | u32 | `10` | PWM output GPIO pin |
| `pwm/freq` | u32 | `5000` | PWM frequency in Hz |
| `pwm/res_bits` | u32 | `10` | Resolution in bits (8, 10, 12, or 13) |
| `pwm/min_duty` | u32 | `0` | Minimum duty % (0-100) |
| `pwm/max_duty` | u32 | `100` | Maximum duty % (0-100) |

**Resolution vs Frequency Tradeoffs:**
- 8-bit (256 steps): Max ~312 kHz @ 80 MHz APB
- 10-bit (1024 steps): Max ~78 kHz @ 80 MHz APB
- 13-bit (8192 steps): Max ~10 kHz @ 80 MHz APB
- **Recommendation:** 10-bit @ 5 kHz for LED dimming

**Duty Limits:**
- Used to clamp actual PWM output (e.g., if LED driver has safe range)
- Applied after normalization (0.0-1.0 mapped to min-max %)

---

### Sensor Configuration

| Key | Type | Default | Description |
|-----|------|---------|-------------|
| `sensor/read_interval_ms` | u32 | `200` | Sensor polling interval in milliseconds |

**Notes:**
- Lower interval = more responsive but higher CPU/bus usage
- Recommended range: 100-500 ms
- DFrobot sensor supports continuous polling

---

### Control Loop Configuration

| Key | Type | Default | Description |
|-----|------|---------|-------------|
| `loop/enabled` | u32 | `0` | Control mode: 0=manual, 1=auto |
| `loop/kp` | u32 | `1000` | Proportional gain (scaled by 1000, so 1000 = 1.0) |
| `loop/update_ms` | u32 | `200` | Control loop update interval in milliseconds |
| `loop/target_lux` | u32 | `0` | Target lux setpoint (persisted across reboots) |
| `loop/deadband_lux` | u32 | `50` | Deadband in lux (±deadband around target to reduce chatter) |

**Proportional Gain (Kp):**
- Stored as integer scaled by 1000 to avoid floating-point in NVS
- Example: `kp=500` → actual gain = 0.5
- Typical range: 100-5000 (0.1 to 5.0)

**Control Mode:**
- Manual (0): PWM controlled via API, target_lux ignored
- Auto (1): PWM adjusted automatically to reach target_lux

**Deadband:**
- If `|current_lux - target_lux| < deadband_lux`, no PWM adjustment is made
- Reduces control chatter and unnecessary PWM changes
- Default 50 lux provides stability without compromising responsiveness

**Persistence Behavior:**
- `loop/enabled` and `loop/target_lux` persist across reboots
- Current PWM duty in manual mode does NOT persist (resets to 0 on reboot)
- On boot, controller restores previous mode and target (if auto mode was active)

---

### Calibration Data (Optional)

For advanced local closed-loop control with calibration curves:

| Key | Type | Default | Description |
|-----|------|---------|-------------|
| `cal/a` | u32 | `0` | Calibration coefficient A (scaled) |
| `cal/b` | u32 | `0` | Calibration coefficient B (scaled) |
| `cal/rms` | u32 | `0` | Calibration RMS error (scaled) |
| `cal/max` | u32 | `0` | Maximum calibrated lux value |
| `cal/points` | u32 | `0` | Number of calibration points |
| `cal/ts` | u32 | `0` | Calibration timestamp (Unix epoch) |
| `cal/controller_name` | string | `""` | Name of controller when calibrated |

**Notes:**
- Not required for PoC (simple proportional control sufficient)
- Future enhancement for storing lux-to-duty mapping curves

---

## Default Initialization

On first boot (NVS empty), `config_store_init()` should populate defaults:

```c
esp_err_t config_init_defaults(void) {
    // Device identity
    config_store_set_if_missing_str("cfg", "ctrl/name", generate_default_name());
    config_store_set_if_missing_u32("cfg", "ctrl/api_port", 8080);
    config_store_set_if_missing_u32("cfg", "ctrl/udp_port", 8888);

    // RS-485
    config_store_set_if_missing_u32("cfg", "rs485/uart", 1);
    config_store_set_if_missing_u32("cfg", "rs485/tx", 17);
    config_store_set_if_missing_u32("cfg", "rs485/rx", 18);
    config_store_set_if_missing_u32("cfg", "rs485/de", 19);
    config_store_set_if_missing_u32("cfg", "rs485/baud", 9600);
    config_store_set_if_missing_u32("cfg", "rs485/address", 0x01);

    // PWM
    config_store_set_if_missing_u32("cfg", "pwm/gpio", 10);
    config_store_set_if_missing_u32("cfg", "pwm/freq", 5000);
    config_store_set_if_missing_u32("cfg", "pwm/res_bits", 10);
    config_store_set_if_missing_u32("cfg", "pwm/min_duty", 0);
    config_store_set_if_missing_u32("cfg", "pwm/max_duty", 100);

    // Sensor
    config_store_set_if_missing_u32("cfg", "sensor/read_interval_ms", 200);

    // Control loop
    config_store_set_if_missing_u32("cfg", "loop/enabled", 0);
    config_store_set_if_missing_u32("cfg", "loop/kp", 1000);
    config_store_set_if_missing_u32("cfg", "loop/update_ms", 200);
    config_store_set_if_missing_u32("cfg", "loop/target_lux", 0);
    config_store_set_if_missing_u32("cfg", "loop/deadband_lux", 50);

    return ESP_OK;
}
```

---

## Configuration Persistence

### When to Persist:
- **On change:** Target lux setpoint (`loop/target_lux`) persisted when set via API
- **On config update:** If `/config` POST endpoint is implemented
- **Not persisted:** Current duty, current lux, sensor status (volatile telemetry)

### Runtime Updates:
Most config changes require restart to take effect:
- GPIO pins (RS-485, PWM)
- UART settings (baud, port)
- PWM frequency/resolution

**Hot-reloadable (no restart):**
- Device name
- Target lux
- Kp gain
- Min/max duty limits

---

## Configuration Access Pattern

### Component Initialization:
Each component loads its config at startup:

```c
// In pwm_service_init():
uint32_t gpio = 10;
config_store_get_u32("cfg", "pwm/gpio", &gpio);
// ... use gpio ...
```

### Runtime Access:
Control loop loads dynamic config each iteration:

```c
// In control_loop_task():
while (1) {
    uint32_t kp_scaled;
    config_store_get_u32("cfg", "loop/kp", &kp_scaled);
    float kp = kp_scaled / 1000.0f;
    // ... use kp ...
}
```

---

## Validation

Components should validate configuration values on load. **If invalid values are detected:**
- **Use default value** instead
- **Log warning** with details
- **Continue boot** (don't abort)

This ensures robustness against NVS corruption or manual config errors.

### GPIO Pin Validation:
```c
bool is_valid_gpio(uint32_t pin) {
    // ESP32-S3 valid GPIO: 0-21, 26-48 (excluding strapping/flash pins)
    if (pin > 48) return false;
    if (pin >= 22 && pin <= 25) return false; // Reserved
    if (pin >= 26 && pin <= 32) return false; // Flash/PSRAM
    return true;
}
```

### Baud Rate Validation:
```c
bool is_valid_baud(uint32_t baud) {
    return (baud == 2400 || baud == 4800 || baud == 9600);
}
```

### Duty Limit Validation:
```c
bool is_valid_duty_pct(uint32_t pct) {
    return (pct <= 100);
}
```

### Example Validation with Fallback:
```c
uint32_t gpio = 10;
if (config_store_get_u32("cfg", "pwm/gpio", &gpio) != ESP_OK || !is_valid_gpio(gpio)) {
    ESP_LOGW(TAG, "Invalid PWM GPIO %lu, using default 10", gpio);
    gpio = 10;
}
```

---

## NVS Namespace Organization

```
NVS Partition "nvs"
├── Namespace: "cfg"              (Controller config)
│   ├── ctrl/name
│   ├── ctrl/api_port
│   ├── rs485/*
│   ├── pwm/*
│   ├── sensor/*
│   └── loop/*
│
├── Namespace: "nvs.net"          (Framework WiFi config)
│   ├── ssid
│   └── password
│
└── Namespace: "config"           (Framework config_mgr)
    ├── device_name
    └── ... (other framework settings)
```

**Note:** Controller uses `"cfg"` to avoid conflicts with framework namespaces.

---

## Example: Full Configuration Dump (JSON)

```json
{
  "ctrl": {
    "name": "Controller-A1B2C3",
    "api_port": 8080,
    "udp_port": 8888
  },
  "rs485": {
    "uart": 1,
    "tx": 17,
    "rx": 18,
    "de": 19,
    "baud": 9600,
    "address": 1
  },
  "pwm": {
    "gpio": 10,
    "freq": 5000,
    "res_bits": 10,
    "min_duty": 0,
    "max_duty": 100
  },
  "sensor": {
    "read_interval_ms": 200
  },
  "loop": {
    "enabled": 0,
    "kp": 1.0,
    "update_ms": 200,
    "target_lux": 0
  }
}
```

This format can be returned by `GET /config` endpoint.

---

## Migration Strategy

### Version Tracking:
Add schema version key for future migrations:
```c
config_store_set_if_missing_u32("cfg", "schema_version", 1);
```

### Migration Example:
```c
void migrate_config_v1_to_v2(void) {
    uint32_t version = 0;
    config_store_get_u32("cfg", "schema_version", &version);

    if (version < 2) {
        // Add new key with default
        config_store_set_if_missing_u32("cfg", "new_feature_flag", 1);
        config_store_set_u32("cfg", "schema_version", 2);
    }
}
```

---

## Security Considerations

- **No sensitive data:** Config contains only operational parameters
- **WiFi credentials:** Stored separately by framework in `nvs.net` namespace
- **Future:** If adding auth tokens, store in separate secure namespace
- **Factory reset:** Erase entire NVS partition to return to defaults

---

## Debugging

### Read Config via Console:
```c
void print_config(void) {
    char name[32];
    config_store_get_str("cfg", "ctrl/name", name, sizeof(name));
    printf("Device name: %s\n", name);

    uint32_t port;
    config_store_get_u32("cfg", "ctrl/api_port", &port);
    printf("API port: %lu\n", port);

    // ... print all config keys ...
}
```

### NVS Tools:
```bash
# Erase NVS partition
idf.py erase-flash

# Read NVS from device
esptool.py --chip esp32s3 read_flash 0x9000 0x6000 nvs.bin
```
