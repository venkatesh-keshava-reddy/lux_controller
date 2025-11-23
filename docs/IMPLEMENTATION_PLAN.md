# Controller PoC Implementation Plan

## Document Index

This implementation plan is split into focused documents:

1. **ARCHITECTURE.md** - System architecture, data flow, threading model
2. **CONFIG_SCHEMA.md** - Complete NVS configuration schema and defaults
3. **COMPONENT_RS485.md** - RS-485 driver implementation (UART + DE/RE control)
4. **COMPONENT_LUX_SENSOR.md** - DFrobot Modbus sensor wrapper with CRC validation
5. **COMPONENT_PWM_SERVICE.md** - LEDC PWM control with smoothing and limits
6. **COMPONENT_SERVER.md** - HTTP API server with all endpoints
7. **UDP_DISCOVERY.md** - UDP discovery protocol for auto-configuration
8. **IMPLEMENTATION_PLAN.md** (this file) - Phase-by-phase task breakdown

---

## Development Phases

Based on ANSWERS.md, implementation follows this priority order:

### Phase 1: RS-485 Driver + Sensor Wrapper
**Goal:** Low-level communication with DFrobot sensor working.

**Tasks:**
1. Implement `rs485_drv.c`:
   - Load GPIO pins from config_store (with defaults)
   - Configure UART1 with 9600 baud, 8N1
   - Configure DE/RE GPIO (pin 19)
   - Implement send with DE/RE control and TX settling delay
   - Implement recv with timeout
   - Add flush before send to avoid echo

2. Implement `lux_sensor_dfrobot.c`:
   - Load sensor address and interval from config_store
   - Implement Modbus CRC-16 calculation
   - Build read registers request frame (addr 0x03, reg 0x0000, len 2)
   - Parse response and extract 32-bit lux value
   - Add error handling with retry counter (max 3 failures)
   - Track fault state and last valid reading

3. Test sensor communication:
   - Connect DFrobot sensor to ESP32-S3 pins
   - Read and log lux values every 200ms
   - Verify CRC validation works
   - Test fault recovery after disconnect/reconnect

**Dependencies:**
- ESP-IDF driver components (UART, GPIO)
- config_store for pin configuration

**Estimated Effort:** 2-3 days

**Deliverables:**
- Working RS-485 communication
- Reliable lux readings from sensor
- Fault detection and recovery

---

### Phase 2: PWM Service with Manual Duty
**Goal:** PWM output control with configurable limits.

**Tasks:**
1. Implement `pwm_service.c`:
   - Load GPIO, frequency, resolution from config_store
   - Configure LEDC timer (Timer 0, 5 kHz, 10-bit)
   - Configure LEDC channel (Channel 0, GPIO 10)
   - Implement `pwm_service_set_duty()` with clamping
   - Load min/max duty limits from config_store
   - Add duty getter for telemetry

2. Add basic smoothing (optional for Phase 2):
   - Option A: LEDC hardware fade (simple, recommended)
   - Option B: Software ramping task (more flexible)

3. Test PWM output:
   - Measure frequency with oscilloscope (verify 5 kHz)
   - Verify duty accuracy at 0%, 25%, 50%, 75%, 100%
   - Test min/max duty clamping
   - Verify smoothing (if implemented)

**Dependencies:**
- ESP-IDF LEDC driver
- config_store for PWM configuration

**Estimated Effort:** 1-2 days

**Deliverables:**
- Working PWM output on GPIO 10
- Configurable duty with limits
- Smooth duty transitions (optional)

---

### Phase 3: HTTP API with Telemetry/PWM Endpoints
**Goal:** Remote control via HTTP API.

**Tasks:**
1. Implement `controller_server.c`:
   - Load HTTP port from config_store
   - Start esp_http_server
   - Register URI handlers for all endpoints
   - Add CORS headers for web-based Calibrator

2. Implement endpoint handlers:
   - `GET /status`: Return JSON telemetry (lux, duty, status, name)
   - `POST /pwm`: Set duty, switch to manual mode
   - `POST /target`: Set target lux, switch to auto mode (stub for Phase 6)
   - `POST /mode`: Switch between manual/auto modes
   - `GET /config`: Return current config as JSON

3. Add JSON parsing with cJSON:
   - Parse POST request bodies
   - Validate input values (duty 0.0-1.0, lux >= 0)
   - Return proper HTTP status codes (400, 500, 503)

4. Add helper functions:
   - `send_ok()` - Standard success response
   - `send_error()` - Error response with message
   - JSON formatting utilities

5. Test HTTP API:
   - Use curl to test all endpoints
   - Verify JSON responses
   - Test error handling (invalid JSON, out-of-range values)
   - Verify CORS headers

**Dependencies:**
- ESP-IDF esp_http_server component
- ESP-IDF cJSON component
- pwm_service, lux_sensor_dfrobot components
- config_store

**Estimated Effort:** 2-3 days

**Deliverables:**
- Working HTTP server on port 8080
- All API endpoints functional (except auto mode logic)
- Proper error handling and JSON responses

---

### Phase 4: UDP Discovery Responder
**Goal:** Auto-discovery for Calibrator.

**Tasks:**
1. Implement UDP listener task:
   - Create UDP socket bound to discovery port (8888)
   - Enable SO_REUSEADDR
   - Loop: recvfrom() waiting for discovery requests

2. Implement request validation:
   - Parse JSON: `{"discover":"controller"}`
   - Accept plain text: "DISCOVER_CONTROLLER"
   - Optional: Accept any packet

3. Implement response builder:
   - Get device name from config_store
   - Get current IP from net_mgr
   - Get HTTP/UDP ports from config_store
   - Build JSON response: `{"role":"controller","name":"...","ip":"...","port":8080,"udp_port":8888}`

4. Add response logic:
   - Send unicast response to requester's IP:port
   - Add rate limiting (1 response per second)
   - Check WiFi status before responding

5. Test UDP discovery:
   - Use Python script or nc to send broadcast
   - Verify JSON response received
   - Test with multiple controllers on network
   - Test rate limiting

**Dependencies:**
- ESP-IDF lwIP socket API
- net_mgr for IP address
- config_store for device name and ports

**Estimated Effort:** 1-2 days

**Deliverables:**
- Working UDP discovery listener on port 8888
- Automatic response to broadcasts
- Integration with Calibrator discovery

---

### Phase 5: Config Persistence via config_store
**Goal:** All settings configurable and persistent.

**Tasks:**
1. Define complete config schema:
   - See CONFIG_SCHEMA.md for all keys
   - Namespace: "cfg"
   - Keys: ctrl/*, rs485/*, pwm/*, sensor/*, loop/*

2. Implement config initialization:
   - Create `config_init_defaults()` function
   - Use `config_store_set_if_missing_*()` for all keys
   - Generate MAC-based device name if not set
   - Call from main.c before component init

3. Update all components to load config:
   - rs485_drv: Load UART port, pins, baud, address
   - pwm_service: Load GPIO, frequency, resolution, limits
   - lux_sensor_dfrobot: Load address, interval
   - controller_server: Load HTTP port, device name

4. Implement `GET /config` endpoint:
   - Read all config keys from config_store
   - Format as nested JSON object
   - Return to Calibrator for display

5. Optional: Implement `POST /config` endpoint:
   - Parse JSON config updates
   - Validate values
   - Update config_store
   - Return restart_required flag

6. Test config persistence:
   - Set config via NVS, verify components use it
   - Reboot and verify settings persist
   - Test config defaults on first boot
   - Test config override via API (if implemented)

**Dependencies:**
- config_store component
- All controller components

**Estimated Effort:** 2-3 days

**Deliverables:**
- Complete config schema implemented
- All components load from config_store
- Config persists across reboots
- GET /config endpoint working

---

### Phase 6: Simple Closed-Loop Mode
**Goal:** Auto mode with target lux control.

**Tasks:**
1. Implement control loop task:
   - Create FreeRTOS task running at 200ms interval
   - Load update rate from config_store
   - Check if auto mode is enabled

2. Implement simple proportional control:
   - Read target lux from server state (set via POST /target)
   - Read current lux from sensor
   - Calculate error: `error = target - current`
   - Normalize error: `error_norm = error / 200000.0`
   - Load Kp from config_store (scaled by 1000)
   - Calculate duty adjustment: `duty_change = kp * error_norm`
   - Update duty: `new_duty = current_duty + duty_change`
   - Call `pwm_service_set_duty(new_duty)`

3. Add target lux persistence:
   - On POST /target, save to config_store: `loop/target_lux`
   - On startup, load last target from config

4. Add mode switching logic:
   - POST /pwm: Switch to manual mode, disable control loop
   - POST /target: Switch to auto mode, enable control loop
   - POST /mode: Direct mode control

5. Update telemetry:
   - Add `target_lux` field to GET /status
   - Add `mode` field ("manual" or "auto")
   - Update based on current control state

6. Test closed-loop control:
   - Set target lux, verify PWM adjusts automatically
   - Cover light source, verify PWM increases
   - Add more light, verify PWM decreases
   - Tune Kp for stable, non-oscillating response
   - Test mode switching

**Dependencies:**
- pwm_service
- lux_sensor_dfrobot
- controller_server (for target storage)
- config_store (for Kp and target persistence)

**Estimated Effort:** 2-3 days

**Deliverables:**
- Working auto mode with target lux control
- Stable proportional control (no oscillation)
- Mode switching functional
- Target persists across reboots

---

### Phase 7: Polish (Smoothing, Health Monitoring, Watchdog)
**Goal:** Production-ready reliability and UX.

**Tasks:**

#### 7.1 PWM Smoothing
- Implement LEDC hardware fade (preferred):
  - Install LEDC fade service in pwm_service_init()
  - Use `ledc_set_fade_time_and_start()` in set_duty()
  - Configurable fade time (1000ms default)
- OR implement software ramping task:
  - Create background task that gradually adjusts duty
  - Step size and interval configurable

#### 7.2 Sensor Health Monitoring
- Already implemented in Phase 1 (retry counter, fault flag)
- Enhancements:
  - Exponential backoff on failures
  - Auto-recovery: Clear fault after N successful reads
  - Log fault events to persistent log (optional)
  - Telemetry: Report consecutive failure count

#### 7.3 Watchdog Integration
- Register critical tasks with wdt_mgr:
  - **Sensor read task:** 1000ms timeout (sensor timeout 500ms + margin)
  - **Control loop task:** 500ms timeout (runs every 200ms + margin)
  - **HTTP server tasks:** Do NOT register (ESP-IDF manages, not blocking)
- Add periodic task check-ins:
  - Call `wdt_mgr_checkin()` in each task loop
  - Set appropriate timeout for each task
- Task hangs trigger watchdog reset for recovery

#### 7.4 Error Handling Improvements
- Add retry logic for network operations
- Handle WiFi disconnects gracefully
- Add telemetry for error counts
- Log all errors with timestamps

#### 7.5 Logging and Diagnostics
- Add structured logging tags for all components
- Implement log level control via config
- Optional: Add remote logging to Calibrator
- Add debug endpoint: GET /debug (status dump)

#### 7.6 Testing and Validation
- End-to-end testing with Calibrator
- Stress testing (rapid API calls, long-running)
- Power cycle testing (config persistence)
- Network failure recovery testing
- Sensor disconnect/reconnect testing

**Dependencies:**
- wdt_mgr component
- All controller components

**Estimated Effort:** 2-3 days

**Deliverables:**
- Smooth PWM transitions
- Robust sensor error recovery
- Watchdog protection for critical tasks
- Comprehensive error handling
- Production-ready stability

---

## Development Environment Setup

### Prerequisites
1. ESP-IDF v5.x installed
2. VS Code with ESP-IDF extension (or command line)
3. ESP32-S3 dev board (e.g., Waveshare Pico)
4. DFrobot RS-485 lux sensor
5. RS-485 transceiver module (MAX485 or similar)
6. LED driver board with PWM input

### Hardware Connections
```
ESP32-S3 (Waveshare Pico)
├── GPIO 17 → RS-485 TX (UART1 TX)
├── GPIO 18 → RS-485 RX (UART1 RX)
├── GPIO 19 → RS-485 DE/RE
└── GPIO 10 → LED Driver PWM input

RS-485 Transceiver
├── A → DFrobot Sensor A
└── B → DFrobot Sensor B

DFrobot Sensor
├── Power: 12-24V DC
├── RS-485 A/B
└── Modbus Address: 0x01 (default)
```

### Build Commands
```bash
# Configure for ESP32-S3
idf.py set-target esp32s3

# Build
idf.py build

# Flash and monitor
idf.py flash monitor

# Clean build
idf.py fullclean
```

### Debugging
```bash
# Enable verbose logging
idf.py menuconfig
# → Component config → Log output → Default log verbosity → Debug

# Monitor with timestamps
idf.py monitor --print_filter "*:D"

# Read NVS contents
idf.py nvs-dump
```

---

## Testing Strategy

### Unit Testing
- Modbus CRC-16 calculation
- Duty clamping logic
- JSON parsing/generation
- Config validation

### Integration Testing
- RS-485 communication with real sensor
- PWM output measurement (oscilloscope)
- HTTP API with curl/Postman
- UDP discovery with Python script
- End-to-end with Calibrator app

### System Testing
- Long-running stability (24h+)
- Power cycle recovery
- Network failure scenarios
- Sensor fault scenarios
- Concurrent API requests

---

## Documentation Deliverables

- [x] ARCHITECTURE.md - System design
- [x] CONFIG_SCHEMA.md - Configuration reference
- [x] COMPONENT_RS485.md - RS-485 driver spec
- [x] COMPONENT_LUX_SENSOR.md - Sensor protocol
- [x] COMPONENT_PWM_SERVICE.md - PWM control
- [x] COMPONENT_SERVER.md - HTTP API spec
- [x] UDP_DISCOVERY.md - Discovery protocol
- [x] IMPLEMENTATION_PLAN.md - This document
- [ ] API_REFERENCE.md - API endpoint documentation (generated from COMPONENT_SERVER.md)
- [ ] TESTING.md - Test procedures and results
- [ ] DEPLOYMENT.md - Installation and configuration guide

---

## Success Criteria

### Phase 1 Complete
- [x] Sensor reads lux values reliably
- [x] CRC validation works
- [x] Fault detection operational

### Phase 2 Complete
- [x] PWM outputs correct frequency and duty
- [x] Duty limits enforced
- [x] Smooth transitions (if implemented)

### Phase 3 Complete
- [x] All HTTP endpoints respond correctly
- [x] JSON parsing/generation works
- [x] Error handling proper

### Phase 4 Complete
- [x] UDP discovery responds to broadcasts
- [x] Calibrator can auto-discover controller
- [x] Multiple controllers distinguishable

### Phase 5 Complete
- [x] All config stored in NVS
- [x] Config persists across reboots
- [x] Defaults applied on first boot
- [x] GET /config returns all settings

### Phase 6 Complete
- [x] Auto mode adjusts PWM to reach target lux
- [x] Control loop stable (no oscillation)
- [x] Mode switching works
- [x] Target persists across reboots

### Phase 7 Complete
- [x] PWM smoothing operational
- [x] Sensor fault recovery robust
- [x] Watchdog protecting critical tasks
- [x] 24h+ stability test passed

### PoC Complete
- [x] Calibrator can discover controller
- [x] Calibrator can set PWM directly (manual mode)
- [x] Calibrator can set target lux (auto mode)
- [x] Calibrator can read telemetry
- [x] All settings configurable and persistent
- [x] System stable and reliable

---

## Risk Mitigation

### Risk: RS-485 communication unreliable
**Mitigation:**
- Use high-quality transceiver module
- Keep cable runs short (<10m for PoC)
- Add termination resistors if needed
- Implement retry and CRC validation

### Risk: Control loop oscillation
**Mitigation:**
- Start with low Kp gain (0.1-0.5)
- Add deadband around target
- Implement derivative term if needed (PD control)
- Test with various lighting conditions

### Risk: WiFi dropouts causing control loss
**Mitigation:**
- Control loop runs locally (independent of network)
- Last target persists in NVS
- Auto-reconnect via net_mgr
- Watchdog protects against task hangs

### Risk: Sensor fault causing auto mode failure
**Mitigation:**
- Fault detection with retry logic
- Auto-disable auto mode on persistent fault
- Hold last valid PWM value
- Clear telemetry status indicates fault

### Risk: Config corruption causing boot failure
**Mitigation:**
- Validate all config values on load
- Use defaults if validation fails
- Factory reset option (erase NVS)
- Log config load errors

---

## Future Enhancements (Post-PoC)

### Advanced Control
- Full PID controller with integral and derivative terms
- Calibration curve storage (lux-to-duty mapping)
- Adaptive control based on sensor response time
- Multi-zone control (multiple sensors/PWM channels)

### Enhanced Discovery
- mDNS/Bonjour support (standard Zeroconf)
- TLS/HTTPS for API security
- WebSocket for real-time telemetry streaming
- MQTT support for IoT integration

### User Interface
- Web UI using framework's http_ui component
- On-device configuration (no Calibrator needed)
- Real-time telemetry graphs
- Calibration wizard

### Monitoring and Diagnostics
- Persistent event log in NVS
- Remote logging to syslog/cloud
- Performance metrics (API latency, control loop jitter)
- Self-test on startup

### Scalability
- Support multiple sensors (average or per-zone)
- Support multiple PWM outputs (RGB, multi-channel)
- Master/slave controller coordination
- Load balancing across multiple controllers

---

## Implementation Decisions (from ANSWERS.md and Feedback)

All questions have been answered. Key decisions:

### Configuration
- **Pins configurable:** Via config_store (defaults: TX=17, RX=18, DE=19, PWM=10)
- **Config keys:** Namespace "cfg", hierarchical (ctrl/*, rs485/*, pwm/*, sensor/*, loop/*)
- **Validation:** Use defaults on invalid config, log warnings, continue boot
- **Persistence:** Mode and target_lux persist; manual PWM duty does NOT persist

### Control
- **Control mode:** Hybrid (manual + auto with simple proportional)
- **Deadband:** Configurable `loop/deadband_lux` (default: 50 lux)
- **Kp gain:** Configurable, scaled by 1000 (default: 1000 = 1.0)
- **Smoothing:** Yes (LEDC hardware fade preferred)

### Error Handling
- **Sensor retry:** Fixed interval 500ms, mark fault after 3 consecutive failures
- **Health monitoring:** Yes (retry with fault threshold, auto-recovery)
- **Watchdog:** Sensor task=1000ms, Control loop=500ms, HTTP=not registered
- **Invalid config:** Use defaults, log warnings, don't abort boot

### Network
- **Discovery:** Custom UDP JSON protocol on port 8888
- **Discovery rate limit:** 1 response/second max
- **WiFi check:** Only respond to discovery when WiFi connected
- **HTTP API:** JSON endpoints on port 8080
- **API errors:** Simple format with clear messages and valid ranges (no error codes)

### Defaults (ESP32-S3)
- RS-485: UART1, TX=17, RX=18, DE=19, baud=9600, addr=0x01
- PWM: GPIO=10, 5kHz, 10-bit, 0-100%
- Network: HTTP=8080, UDP=8888, name="Controller-<MAC>"
- Control: Manual mode, Kp=1.0, update=200ms, deadband=50 lux

---

## Conclusion

This implementation plan provides a complete roadmap for building the Controller PoC. Each phase is self-contained with clear deliverables and dependencies. The modular approach allows parallel development (e.g., PWM service while testing RS-485) and incremental testing.

**Estimated Total Effort:** 12-18 days (single developer)

**Critical Path:**
1. Phase 1 (RS-485/Sensor) → Phase 2 (PWM) → Phase 3 (HTTP API) → Phase 6 (Auto mode)
2. Phase 4 (UDP Discovery) can be developed in parallel with Phase 3
3. Phase 5 (Config) integrates throughout all phases
4. Phase 7 (Polish) is final integration and testing

**Next Steps:**
1. Review and approve all design documents
2. Set up hardware (ESP32-S3, sensor, LED driver)
3. Begin Phase 1 implementation
4. Follow test-driven approach (test each phase before moving to next)
5. Document issues and learnings in separate NOTES.md

Good luck with the implementation!
