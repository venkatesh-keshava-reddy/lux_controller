# Implementation Questions

Please answer these questions to guide the implementation plan.

## Hardware Configuration

### 1. RS-485 GPIO Pins
What GPIO pins should be used for RS-485 communication?

**Options:**
- A) Use hardcoded defaults in code (we'll document them clearly)
- B) Make GPIO pins configurable via NVS config_store at runtime

**If Option A, please specify:**
- UART TX pin: `___`
- UART RX pin: `___`
- DE/RE pin (Driver Enable): `___`
- UART port number (0, 1, or 2): `___`

### 2. PWM Output GPIO Pin
What GPIO pin should be used for PWM output to the LED driver?

**Options:**
- A) Use hardcoded default in code (we'll document it)
- B) Make PWM GPIO configurable via NVS config_store

**If Option A, please specify:**
- PWM GPIO pin: `___`
- LEDC timer number (0-3): `___`
- LEDC channel number (0-7): `___`

### 3. ESP32 Target Chip
Which ESP32 variant are you targeting?

**Options:**
- A) ESP32-S3 (e.g., Waveshare Pico mentioned in docs)
- B) ESP32 (classic)
- C) ESP32-C3 (RISC-V)
- D) Other: `___`

## Control Logic

### 4. Control Mode Implementation
Should the controller implement closed-loop control logic locally, or just expose PWM/lux via API?

**Options:**
- A) **API-only mode**: Calibrator sends PWM duty directly; controller just reports lux back. Simple passthrough.
- B) **Local closed-loop PID**: Controller accepts target lux and adjusts PWM locally using PID or simple mapping.
- C) **Hybrid mode**: Support both direct PWM commands AND target lux mode with local control loop.

## Network Configuration

### 5. Default Network Settings
What should the default network configuration be?

- HTTP API port: `___ (suggest: 8080)`
- UDP discovery port: `___ (suggest: 5353 or 8888)`
- Default device name: `___ (suggest: "Controller-1" or use MAC-based)`

### 6. DFrobot Sensor Configuration

**RS-485 Communication:**
- Default sensor address: `___ (suggest: 0x01)`
- Baud rate: `___ (suggest: 9600, options: 2400/4800/9600)`
- Read interval: `___ ms (suggest: 100-500ms)`

## PWM Configuration

### 7. PWM Parameters
What PWM parameters should be used?

- PWM frequency: `___ Hz (suggest: 5000 Hz for LED dimming)`
- PWM resolution: `___ bits (suggest: 10 or 13 bits)`
- Default min duty limit: `___ % (suggest: 0%)`
- Default max duty limit: `___ % (suggest: 100%)`

## Optional Features

### 8. Closed-Loop Control (if implementing Option B or C from Q4)
If implementing local closed-loop control:

- Control algorithm: PID / Simple Linear Mapping / Lookup Table
- Update rate: `___ ms (suggest: 100-200ms)`
- Should controller persist the target lux setpoint? Yes / No

### 9. Additional Features
Which optional features should be included?

- [ ] Smoothing/ramping for PWM changes (prevent sudden brightness jumps)
- [ ] Sensor health monitoring with automatic retry logic
- [ ] Telemetry history buffer (last N readings)
- [ ] Web UI for local configuration (reuse framework's http_ui component)
- [ ] Watchdog timer integration (framework's wdt_mgr)

## Implementation Priority

### 10. Development Phases
What order should implementation follow?

**Suggested priority:**
1. Phase 1: Basic infrastructure (RS-485 driver, sensor wrapper with hardcoded test)
2. Phase 2: PWM service with manual duty control
3. Phase 3: HTTP API server with telemetry/PWM endpoints
4. Phase 4: UDP discovery responder
5. Phase 5: Config persistence via config_store
6. Phase 6: Closed-loop control (if applicable)
7. Phase 7: Polish, error handling, testing

**Your preferred order (if different):** `___`

---

## Follow-up Questions (Based on ANSWERS.md)

### 11. Default GPIO Pin Values
Since GPIO pins are configurable via config_store, what should the hardcoded defaults be?

**Suggested defaults for ESP32-S3:**
- RS-485 UART TX: `GPIO 17`
- RS-485 UART RX: `GPIO 18`
- RS-485 DE/RE: `GPIO 19`
- RS-485 UART port: `UART 1`
- PWM output: `GPIO 10`
- LEDC timer: `Timer 0`
- LEDC channel: `Channel 0`

**Your preferred defaults:** `___` (or confirm above)

### 12. Config Store Key Naming
What naming convention should be used for config_store keys?

**Suggested schema:**
- Namespace: `"controller"` for all controller-specific settings
- Keys:
  - `device_name` (string) - Device name for discovery/telemetry
  - `rs485_tx_pin` (u32) - UART TX GPIO
  - `rs485_rx_pin` (u32) - UART RX GPIO
  - `rs485_de_pin` (u32) - DE/RE control GPIO
  - `rs485_uart_num` (u32) - UART port number (0, 1, 2)
  - `rs485_baud` (u32) - Baud rate
  - `rs485_addr` (u32) - Sensor Modbus address
  - `pwm_gpio` (u32) - PWM output GPIO
  - `pwm_min_duty` (u32) - Min duty % (0-100)
  - `pwm_max_duty` (u32) - Max duty % (0-100)
  - `http_port` (u32) - HTTP API port
  - `udp_port` (u32) - UDP discovery port
  - `target_lux` (u32) - Last target lux setpoint (for persistence)
  - `control_mode` (u32) - 0=manual PWM, 1=auto target-lux

**Acceptable?** Yes / No / Suggest changes: `___`

### 13. HTTP API Endpoints
What should the exact HTTP API endpoints and JSON schemas be?

**Suggested API:**

```
GET /status
Response: {
  "name": "Controller-ABC123",
  "lux": 12345.6,
  "duty": 0.75,
  "target_lux": 15000.0,
  "mode": "auto",
  "status": "OK"
}

POST /pwm
Request: {"duty": 0.5}
Response: {"ok": true} or {"error": "message"}

POST /target
Request: {"lux": 15000}
Response: {"ok": true} or {"error": "message"}

POST /mode
Request: {"mode": "manual"} or {"mode": "auto"}
Response: {"ok": true}

GET /config
Response: {
  "device_name": "Controller-ABC123",
  "http_port": 8080,
  "pwm_min": 0,
  "pwm_max": 100,
  ...
}

POST /config
Request: {"device_name": "NewName", "pwm_max": 90, ...}
Response: {"ok": true, "restart_required": false}
```

**Acceptable?** Yes / No / Suggest changes: `___`

### 14. UDP Discovery Protocol
What should the UDP discovery request/response format be?

**Suggested protocol:**
- Calibrator broadcasts: `{"discover": "controller"}` to `255.255.255.255:8888`
- Controller responds: `{"role": "controller", "name": "Controller-ABC123", "ip": "192.168.1.100", "port": 8080}`

**Acceptable?** Yes / No / Suggest changes: `___`

### 15. Closed-Loop Control Mapping
For the simple proportional/linear mapping from target lux to PWM duty, what approach?

**Options:**
- A) **Direct proportional**: `duty = target_lux / max_lux` (requires max_lux config)
- B) **Calibration-based**: Store lux-to-duty mapping points in config (e.g., 10 points), interpolate
- C) **Simple feedback**: Start at current duty, increment/decrement by small step based on error
- D) Other approach: `___`

**Preferred:** `___`

### 16. Sensor Error Handling
How should the controller behave when sensor communication fails?

**Options:**
- A) Hold last valid lux reading, set status to "SENSOR_ERROR"
- B) Set lux to 0, set status to "SENSOR_ERROR"
- C) Retry N times, then disable auto mode and hold current PWM
- D) Other: `___`

**Preferred:** `___`

**Retry parameters (if Option C):**
- Max retries before giving up: `___ (suggest: 3)`
- Retry interval: `___ ms (suggest: 500ms)`

### 17. Smoothing/Ramping Parameters
For PWM smoothing to prevent sudden brightness changes:

- Ramp time: `___ ms (suggest: 1000ms for 1-second fade)`
- Ramp step interval: `___ ms (suggest: 50ms)`

**Or:**
- Use LEDC hardware fade functionality? Yes / No

---

## Notes
Please fill in the blanks and select options. This will help create a detailed, unambiguous implementation plan.
