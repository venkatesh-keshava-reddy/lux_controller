# Controller HTTP API Reference

## Base URL

```
http://<controller-ip>:8080
```

Default port: 8080 (configurable via `ctrl/api_port`)

---

## Endpoints

### 1. GET /status

Get current controller telemetry and status.

#### Request
```http
GET /status HTTP/1.1
Host: 192.168.1.100:8080
```

#### Response (200 OK)
```json
{
  "name": "Controller-A1B2C3",
  "lux": 12345.6,
  "duty": 0.75,
  "target_lux": 15000.0,
  "mode": "auto",
  "status": "OK",
  "fault": false,
  "timestamp": 123456789
}
```

#### Fields

| Field | Type | Description |
|-------|------|-------------|
| `name` | string | Device name from config |
| `lux` | float | Current illumination reading in lux |
| `duty` | float | Current PWM duty cycle (0.0-1.0) |
| `target_lux` | float | Target lux setpoint (0 if manual mode) |
| `mode` | string | Control mode: "manual" or "auto" |
| `status` | string | "OK", "SENSOR_FAULT", or "ERROR" |
| `fault` | boolean | True if sensor communication has failed |
| `timestamp` | uint32 | Milliseconds since boot |

#### Notes
- `lux` holds last valid reading if sensor is faulted
- `duty` is actual output, clamped to min/max limits
- Poll this endpoint for real-time monitoring

---

### 2. POST /pwm

Set PWM duty cycle directly (switches to manual mode).

#### Request
```http
POST /pwm HTTP/1.1
Host: 192.168.1.100:8080
Content-Type: application/json

{
  "duty": 0.5
}
```

#### Parameters

| Parameter | Type | Required | Range | Description |
|-----------|------|----------|-------|-------------|
| `duty` | float | Yes | 0.0-1.0 | Desired PWM duty cycle |

#### Response (200 OK)
```json
{
  "ok": true
}
```

#### Error Response (400 Bad Request)
```json
{
  "ok": false,
  "error": "Invalid duty value (must be between 0.0 and 1.0)"
}
```

#### Error Response (500 Internal Server Error)
```json
{
  "ok": false,
  "error": "PWM service error"
}
```

#### Behavior
- Switches controller to manual mode
- Sets PWM duty immediately
- Duty is clamped to configured min/max limits
- Disables auto mode (target_lux ignored)

#### Example (curl)
```bash
curl -X POST http://192.168.1.100:8080/pwm \
  -H "Content-Type: application/json" \
  -d '{"duty":0.5}'
```

---

### 3. POST /target

Set target lux for auto mode (switches to auto mode).

#### Request
```http
POST /target HTTP/1.1
Host: 192.168.1.100:8080
Content-Type: application/json

{
  "lux": 15000
}
```

#### Parameters

| Parameter | Type | Required | Range | Description |
|-----------|------|----------|-------|-------------|
| `lux` | float | Yes | >= 0.0 | Target illumination in lux |

#### Response (200 OK)
```json
{
  "ok": true
}
```

#### Error Response (400 Bad Request)
```json
{
  "ok": false,
  "error": "Invalid lux value (must be >= 0.0)"
}
```

#### Error Response (503 Service Unavailable)
```json
{
  "ok": false,
  "error": "Sensor is faulted, cannot enable auto mode"
}
```

#### Behavior
- Switches controller to auto mode
- Stores target lux setpoint (persists to NVS)
- Control loop adjusts PWM to reach target
- Fails if sensor is currently faulted

#### Example (curl)
```bash
curl -X POST http://192.168.1.100:8080/target \
  -H "Content-Type: application/json" \
  -d '{"lux":15000}'
```

---

### 4. POST /mode

Switch between manual and auto modes without changing setpoints.

#### Request
```http
POST /mode HTTP/1.1
Host: 192.168.1.100:8080
Content-Type: application/json

{
  "mode": "manual"
}
```

#### Parameters

| Parameter | Type | Required | Values | Description |
|-----------|------|----------|--------|-------------|
| `mode` | string | Yes | "manual" or "auto" | Desired control mode |

#### Response (200 OK)
```json
{
  "ok": true
}
```

#### Error Response (400 Bad Request)
```json
{
  "ok": false,
  "error": "Invalid mode (must be 'manual' or 'auto')"
}
```

#### Error Response (503 Service Unavailable)
```json
{
  "ok": false,
  "error": "Cannot enable auto mode: sensor faulted"
}
```

#### Behavior
- Switches mode without changing duty or target
- Manual→Auto: Requires sensor to be healthy
- Auto→Manual: Freezes current PWM duty
- Mode persists across reboots

#### Example (curl)
```bash
curl -X POST http://192.168.1.100:8080/mode \
  -H "Content-Type: application/json" \
  -d '{"mode":"auto"}'
```

---

### 5. GET /config

Get current configuration (read-only for PoC).

#### Request
```http
GET /config HTTP/1.1
Host: 192.168.1.100:8080
```

#### Response (200 OK)
```json
{
  "device_name": "Controller-A1B2C3",
  "http_port": 8080,
  "udp_port": 8888,
  "pwm": {
    "gpio": 10,
    "freq_hz": 5000,
    "resolution_bits": 10,
    "min_duty": 0,
    "max_duty": 100
  },
  "rs485": {
    "uart": 1,
    "tx_pin": 17,
    "rx_pin": 18,
    "de_pin": 19,
    "baud": 9600,
    "address": 1
  },
  "sensor": {
    "read_interval_ms": 200
  },
  "control_loop": {
    "kp": 1.0,
    "update_ms": 200,
    "deadband_lux": 50
  }
}
```

#### Fields

| Field | Type | Description |
|-------|------|-------------|
| `device_name` | string | Device name for discovery/telemetry |
| `http_port` | int | HTTP API server port |
| `udp_port` | int | UDP discovery listener port |
| `pwm` | object | PWM configuration |
| `pwm.gpio` | int | PWM output GPIO pin |
| `pwm.freq_hz` | int | PWM frequency in Hz |
| `pwm.resolution_bits` | int | PWM resolution (8, 10, 12, 13 bits) |
| `pwm.min_duty` | int | Minimum duty limit (%) |
| `pwm.max_duty` | int | Maximum duty limit (%) |
| `rs485` | object | RS-485 configuration |
| `rs485.uart` | int | UART port number (0, 1, 2) |
| `rs485.tx_pin` | int | TX GPIO pin |
| `rs485.rx_pin` | int | RX GPIO pin |
| `rs485.de_pin` | int | DE/RE control GPIO pin |
| `rs485.baud` | int | Baud rate (2400, 4800, 9600) |
| `rs485.address` | int | Modbus sensor address |
| `sensor` | object | Sensor configuration |
| `sensor.read_interval_ms` | int | Polling interval in ms |
| `control_loop` | object | Control loop parameters |
| `control_loop.kp` | float | Proportional gain |
| `control_loop.update_ms` | int | Update rate in ms |
| `control_loop.deadband_lux` | int | Deadband in lux |

#### Notes
- Read-only for PoC (no POST /config endpoint)
- Future: Add POST /config for runtime updates

#### Example (curl)
```bash
curl http://192.168.1.100:8080/config
```

---

## HTTP Headers

### CORS Support

All endpoints include CORS headers for web-based clients:

```http
Access-Control-Allow-Origin: *
```

### Content Type

All responses use JSON:

```http
Content-Type: application/json
```

---

## HTTP Status Codes

| Code | Meaning | When |
|------|---------|------|
| 200 | OK | Request successful |
| 400 | Bad Request | Invalid JSON, missing fields, out-of-range values |
| 500 | Internal Server Error | Component failure (PWM service, etc.) |
| 503 | Service Unavailable | Cannot perform operation (sensor faulted) |

---

## Error Response Format

All errors return consistent JSON format:

```json
{
  "ok": false,
  "error": "<Human-readable error message with valid range>"
}
```

**Error messages include validation ranges** to help API consumers:
- "Invalid duty value (must be between 0.0 and 1.0)"
- "Invalid lux value (must be >= 0.0)"
- "Invalid mode (must be 'manual' or 'auto')"

**No numeric error codes** for PoC (simple messages only).

---

## Common Use Cases

### 1. Monitor Telemetry

Poll `/status` periodically (e.g., every second):

```bash
while true; do
  curl -s http://192.168.1.100:8080/status | jq
  sleep 1
done
```

### 2. Manual PWM Control

Set specific brightness levels:

```bash
# 0% (off)
curl -X POST http://192.168.1.100:8080/pwm -H "Content-Type: application/json" -d '{"duty":0.0}'

# 25%
curl -X POST http://192.168.1.100:8080/pwm -H "Content-Type: application/json" -d '{"duty":0.25}'

# 50%
curl -X POST http://192.168.1.100:8080/pwm -H "Content-Type: application/json" -d '{"duty":0.5}'

# 100% (full brightness)
curl -X POST http://192.168.1.100:8080/pwm -H "Content-Type: application/json" -d '{"duty":1.0}'
```

### 3. Auto Mode Control

Set target lux and let controller adjust:

```bash
# Set target to 10,000 lux
curl -X POST http://192.168.1.100:8080/target \
  -H "Content-Type: application/json" \
  -d '{"lux":10000}'

# Monitor progress
watch -n 1 'curl -s http://192.168.1.100:8080/status | jq ".lux, .duty, .mode"'
```

### 4. Calibration Workflow

For calibrator applications:

```bash
# 1. Switch to manual mode
curl -X POST http://192.168.1.100:8080/mode \
  -H "Content-Type: application/json" -d '{"mode":"manual"}'

# 2. Set PWM to 0%
curl -X POST http://192.168.1.100:8080/pwm \
  -H "Content-Type: application/json" -d '{"duty":0.0}'

# 3. Read lux at 0%
curl -s http://192.168.1.100:8080/status | jq ".lux"

# 4. Increment PWM by 10% steps
for duty in 0.1 0.2 0.3 0.4 0.5 0.6 0.7 0.8 0.9 1.0; do
  curl -X POST http://192.168.1.100:8080/pwm \
    -H "Content-Type: application/json" -d "{\"duty\":$duty}"
  sleep 2
  curl -s http://192.168.1.100:8080/status | jq ".duty, .lux"
done
```

---

## Security

### Authentication

- **None** for PoC (open API)
- Future: Add Bearer token authentication

### Network

- HTTP only (no HTTPS for PoC)
- Local network access only
- No encryption

### CORS

- Wildcard origin (`*`) allows all clients
- Suitable for trusted local networks
- Future: Restrict to specific origins

---

## Rate Limiting

### HTTP API
- No rate limiting for PoC
- ESP-IDF HTTP server handles concurrent requests
- Typical response time: <50ms

### Recommendations
- Poll `/status` no faster than 100ms (10 Hz)
- Avoid rapid PWM changes (<100ms between updates)
- Control loop runs at 200ms (5 Hz), faster polling won't see changes

---

## Testing

### Postman Collection

Import this collection for easy testing:

```json
{
  "info": {
    "name": "Controller API",
    "schema": "https://schema.getpostman.com/json/collection/v2.1.0/collection.json"
  },
  "item": [
    {
      "name": "Get Status",
      "request": {
        "method": "GET",
        "url": "http://{{controller_ip}}:8080/status"
      }
    },
    {
      "name": "Set PWM 50%",
      "request": {
        "method": "POST",
        "url": "http://{{controller_ip}}:8080/pwm",
        "header": [{"key": "Content-Type", "value": "application/json"}],
        "body": {
          "mode": "raw",
          "raw": "{\"duty\":0.5}"
        }
      }
    },
    {
      "name": "Set Target 15000 lux",
      "request": {
        "method": "POST",
        "url": "http://{{controller_ip}}:8080/target",
        "header": [{"key": "Content-Type", "value": "application/json"}],
        "body": {
          "mode": "raw",
          "raw": "{\"lux\":15000}"
        }
      }
    },
    {
      "name": "Get Config",
      "request": {
        "method": "GET",
        "url": "http://{{controller_ip}}:8080/config"
      }
    }
  ],
  "variable": [
    {
      "key": "controller_ip",
      "value": "192.168.1.100"
    }
  ]
}
```

### Python Client Example

```python
import requests
import time

BASE_URL = "http://192.168.1.100:8080"

def get_status():
    resp = requests.get(f"{BASE_URL}/status")
    resp.raise_for_status()
    return resp.json()

def set_pwm(duty):
    resp = requests.post(f"{BASE_URL}/pwm", json={"duty": duty})
    resp.raise_for_status()
    return resp.json()

def set_target(lux):
    resp = requests.post(f"{BASE_URL}/target", json={"lux": lux})
    resp.raise_for_status()
    return resp.json()

# Example: Set PWM to 50%
print(set_pwm(0.5))

# Example: Monitor telemetry
for _ in range(10):
    status = get_status()
    print(f"Lux: {status['lux']:.1f}, Duty: {status['duty']:.2f}, Mode: {status['mode']}")
    time.sleep(1)

# Example: Auto mode
set_target(10000)
time.sleep(10)
print(get_status())
```

---

## Troubleshooting

### No Response from API

1. Check network connectivity: `ping 192.168.1.100`
2. Verify controller is on network: UDP discovery
3. Check HTTP port in config: `GET /config`
4. Verify WiFi connected: Check logs

### Sensor Fault

1. Check `/status` endpoint: `"fault": true`
2. Verify RS-485 wiring (A, B, GND)
3. Check sensor power (12-24V DC)
4. Verify baud rate and address match sensor config

### PWM Not Changing

1. Check duty limits in `/config`
2. Verify PWM GPIO connection
3. Check mode: Manual PWM requires `"mode": "manual"`
4. Verify smoothing isn't delaying update

### Auto Mode Not Working

1. Check sensor health: `"fault": false`
2. Verify target is set: `"target_lux" > 0`
3. Check mode: `"mode": "auto"`
4. Verify Kp gain is reasonable (0.1-5.0)
5. Check deadband: Error may be within deadband

---

## Future API Enhancements

- POST /config - Runtime configuration updates
- POST /restart - Remote reboot
- POST /calibration - Store calibration curves
- WebSocket /telemetry - Real-time streaming
- GET /logs - Retrieve diagnostic logs
- POST /auth - Token-based authentication
- HTTPS support with TLS
