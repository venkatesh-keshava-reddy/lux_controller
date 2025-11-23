# Controller PoC Development Log

This log tracks development progress, decisions, and context for the Controller PoC implementation.

---

## 2025-01-23 - Planning Phase Complete

### Documentation Created

Created comprehensive implementation plan with the following documents:

1. **QUESTIONS.md / ANSWERS.md** - Requirements clarification
2. **ARCHITECTURE.md** - System architecture and data flow
3. **CONFIG_SCHEMA.md** - Complete NVS configuration schema
4. **COMPONENT_RS485.md** - RS-485 driver specification
5. **COMPONENT_LUX_SENSOR.md** - DFrobot Modbus sensor implementation
6. **COMPONENT_PWM_SERVICE.md** - LEDC PWM control with deadband
7. **COMPONENT_SERVER.md** - HTTP API server specification
8. **UDP_DISCOVERY.md** - Auto-discovery protocol
9. **IMPLEMENTATION_PLAN.md** - 7-phase development plan
10. **API_REFERENCE.md** - Complete HTTP API documentation
11. **TESTING.md** - Comprehensive testing procedures

### Key Decisions

**Hardware:**
- Target: ESP32-S3 (Waveshare Pico)
- RS-485: UART1, TX=GPIO17, RX=GPIO18, DE/RE=GPIO19
- PWM: GPIO10, 5kHz, 10-bit resolution
- DFrobot sensor: Modbus-RTU, address 0x01, 9600 baud

**Configuration:**
- Namespace: "cfg"
- All pins/ports configurable via NVS
- Hardcoded defaults as fallback
- Invalid config: use defaults, log warnings, continue boot

**Control:**
- Hybrid mode: Manual PWM + Auto target-lux
- Proportional control with deadband (50 lux default)
- Kp gain: 1.0 (scaled 1000 in NVS)
- Update rate: 200ms
- Mode and target persist; manual duty does NOT persist

**Error Handling:**
- Sensor retry: Fixed 500ms interval, fault after 3 failures
- Watchdog: Sensor task=1000ms, Control loop=500ms, HTTP=not registered
- Auto-recovery on sensor reconnect

**Network:**
- HTTP API: Port 8080, JSON endpoints
- UDP discovery: Port 8888, 1 response/second rate limit
- WiFi check before discovery response
- CORS enabled for web clients

### Feedback Addressed

All feedback from FEEDBACK_IMPLEMENTATION_PLAN.md and FINAL_FEEDBACK.md addressed:
- ✅ Explicit defaults documented
- ✅ CRC/Modbus details with retry strategy
- ✅ LEDC hardware fade for smoothing
- ✅ Deadband logic in control loop
- ✅ Rate limiting in UDP discovery
- ✅ Validation ranges in API errors (simple format, no error codes)
- ✅ Config validation with fallback
- ✅ Watchdog timeouts specified
- ✅ Persistence behavior clarified
- ✅ Testing plan with unit test examples

### Minor Doc Cleanups Noted (from FINAL_FEEDBACK.md)

- [ ] Clean ASCII art in ARCHITECTURE.md (garbled box drawing characters)
- [x] Confirm "no numeric error codes" in API_REFERENCE.md
- [x] Confirm rate limiting in UDP_DISCOVERY.md
- [x] Confirm clamping after control/smoothing in COMPONENT_PWM_SERVICE.md

**Status:** These are minor and don't block implementation. Diagrams can be done later.

---

## Next Steps

### Immediate
1. Commit all planning docs to master
2. Create feature branch: `feature/phase1-rs485-sensor`
3. Begin Phase 1 implementation (RS-485 driver + sensor)

### Implementation Phases
1. **Phase 1:** RS-485 driver + DFrobot sensor (2-3 days)
2. **Phase 2:** PWM service with LEDC (1-2 days)
3. **Phase 3:** HTTP API server (2-3 days)
4. **Phase 4:** UDP discovery (1-2 days)
5. **Phase 5:** Config persistence (2-3 days)
6. **Phase 6:** Closed-loop control (2-3 days)
7. **Phase 7:** Polish and testing (2-3 days)

**Total Estimate:** 12-18 days

---

## Development Notes

### Context for Resuming
If context is lost, review:
1. **IMPLEMENTATION_PLAN.md** - Overall roadmap
2. **ANSWERS.md** - All requirements decisions
3. This log (DEVELOPMENT_LOG.md) - Progress tracking
4. Component docs (COMPONENT_*.md) - Detailed specs

### Current Branch Strategy
- **master:** Stable, planning docs only
- **feature/phaseN-description:** Development branches per phase
- Merge to master after phase completion and testing

### Build Environment
- ESP-IDF v5.x
- Target: ESP32-S3
- Build: `idf.py set-target esp32s3 && idf.py build`
- Flash: `idf.py flash monitor`

---

## Implementation Log

_Entries will be added as development progresses..._

### Phase 1: RS-485 Driver + Sensor

**Branch:** `feature/phase1-rs485-sensor`

**Start Date:** 2025-01-23
**Status:** Implementation complete, awaiting hardware testing

**Tasks:**
- [x] Implement rs485_drv.c (UART, DE/RE control)
- [x] Implement lux_sensor_dfrobot.c (Modbus protocol, CRC-16)
- [ ] Test with real DFrobot sensor
- [ ] Verify fault detection and recovery

**Implementation Details:**

#### rs485_drv.c (Complete)
- ✅ UART configuration with configurable port/pins/baud via config_store
- ✅ Default pins: UART1, TX=GPIO17, RX=GPIO18, DE/RE=GPIO19, 9600 baud
- ✅ Validation with fallback to defaults
- ✅ DE/RE control for half-duplex operation:
  - DE=1 during transmit
  - DE=0 during receive
  - 2ms settling delay after TX
- ✅ RX buffer flush before send to avoid echo
- ✅ Blocking send/receive with timeout
- ✅ RX buffer: 512 bytes, TX buffer: 0 (blocking)

**Key Functions:**
- `rs485_drv_init()`: Load config, init UART, configure DE/RE GPIO
- `rs485_drv_send()`: Set DE=1, flush RX, send, wait TX done, set DE=0
- `rs485_drv_recv()`: Ensure DE=0, read with timeout

#### lux_sensor_dfrobot.c (Complete)
- ✅ Modbus-RTU protocol implementation
- ✅ CRC-16 calculation (polynomial 0xA001)
- ✅ Read holding registers (function code 0x03)
- ✅ 32-bit lux value extraction from 2x16-bit registers
- ✅ Comprehensive response validation:
  - Length check (9 bytes expected)
  - Address match
  - Function code match
  - Byte count match (4 data bytes)
  - CRC verification
- ✅ Range validation (0-200,000 lux)
- ✅ Error handling with retry logic:
  - Consecutive failure counter
  - Fault flag after 3 failures
  - Auto-recovery on successful read
  - Last valid reading held during faults
- ✅ Helper functions:
  - `lux_sensor_dfrobot_is_faulted()`
  - `lux_sensor_dfrobot_get_last_lux()`
  - `lux_sensor_dfrobot_get_fault_count()`

**Key Functions:**
- `modbus_crc16()`: CRC-16 with Modbus polynomial
- `lux_sensor_dfrobot_init()`: Load config, init RS-485, test read
- `lux_sensor_dfrobot_read()`: Build request, send, recv, validate, parse
- `handle_error()`: Track failures, set fault flag

**Modbus Frame Format:**
- Request: [Addr][0x03][RegH][RegL][LenH][LenL][CRCH][CRCL] (8 bytes)
- Response: [Addr][0x03][0x04][LowH][LowL][HighH][HighL][CRCH][CRCL] (9 bytes)

**Dependencies Added:**
- rs485_drv: `REQUIRES driver config_store`
- lux_sensor_dfrobot: `REQUIRES rs485_drv config_store`

**Ready for Hardware Testing:**
The implementation follows the DFrobot Modbus-RTU specification and is ready for testing with real hardware. Next steps require physical sensor connection.

---

_This log will be updated throughout development to maintain context._
