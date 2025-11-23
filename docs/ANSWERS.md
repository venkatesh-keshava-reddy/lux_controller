# Answers to Implementation Questions

## Hardware Configuration
- RS-485 GPIO pins: Make configurable via config_store (Option B). Defaults can be provided in code but must be overridable.
- PWM output GPIO: Make configurable via config_store (Option B). Defaults can be provided in code but must be overridable.
- Target chip: ESP32-S3 (Option A).

## Control Logic
- Control mode: Hybrid (Option C) – support both direct PWM commands and target-lux mode with a simple local loop (start with a basic proportional/linear mapping, not full PID unless needed).

## Network Configuration
- HTTP API port: 8080
- UDP discovery port: 8888
- Default device name: Use MAC-based (e.g., “Controller-<last3bytes>”), overridable via config_store.
- DFrobot sensor defaults:
  - Address: 0x01
  - Baud: 9600
  - Read interval: 200 ms

## PWM Configuration
- PWM frequency: 5000 Hz
- PWM resolution: 10 bits
- Default min duty: 0%
- Default max duty: 100% (clamp in code; actual usable range can be adjusted via config_store if needed).

## Optional Features
- Control algorithm: Simple proportional/linear mapping for target-lux mode to start.
- Update rate for control loop: 200 ms
- Persist target lux setpoint: Yes
- Include:
  - Smoothing/ramping for PWM changes: Yes
  - Sensor health monitoring with retry: Yes
  - Telemetry history buffer: Optional; keep minimal (not required for PoC)
  - Web UI via http_ui: Optional; not required for initial PoC
  - Watchdog via wdt_mgr: Yes

## Implementation Priority
- Follow suggested phases; emphasize config_store wiring early so pins/ports/names are configurable. Basic order:
  1) RS-485 driver + sensor wrapper (with defaults)
  2) PWM service with manual duty
  3) HTTP API with telemetry/PWM endpoints
  4) UDP discovery responder
  5) Config persistence via config_store (pins, ports, names, limits, sensor cfg)
  6) Simple closed-loop mode (target → duty via linear/proportional map)
  7) Polish: smoothing, health monitoring, watchdog

## Notes on configurability
- Pins/ports/names/limits should be driven by config_store keys; code can provide sane defaults but must read from config_store at startup and allow updates (future API or manual write).

---

# Follow-up Answers

**11. Sensor storage and retries:** Enable health monitoring: retry on CRC/timeout with a small counter; if consecutive failures exceed a threshold, mark sensor as fault and report in telemetry. Persist a simple “last status” or fault flag if you like, but no need for long-term history in NVS.

**12. UDP discovery contents:** Include `role`, `name`, `ip`, `api_port`, and `udp_port` in the reply. Keep it JSON for ease of parsing.

**13. Config keys:** Use config_store with a common namespace (e.g., `cfg`) and module prefixes. Suggested keys:
- Controller identity: `ctrl/name`, `ctrl/api_port`, `ctrl/udp_port`
- RS-485: `rs485/uart`, `rs485/tx`, `rs485/rx`, `rs485/de`, `rs485/baud`, `rs485/address`
- PWM: `pwm/gpio`, `pwm/freq`, `pwm/res_bits`, `pwm/min_duty`, `pwm/max_duty`
- Sensor: `sensor/read_interval_ms`
- Closed-loop: `loop/enabled`, `loop/kp` (if used), `loop/update_ms`

**14. Calibration storage:** On controller, store only PWM limits and sensor config. Calibration coefficients (mapping target→PWM) live on the Calibrator unless you implement local closed-loop mapping; in that case, store `cal/a`, `cal/b`, `cal/rms`, `cal/max`, `cal/points`, `cal/ts`, and `cal/controller_name` for provenance.

**15. API auth:** Not required for PoC; keep it open. If you add auth later, use a simple token in headers for both PWM and telemetry endpoints.

**16. Telemetry fields:** Return `{lux, duty, status, name}`; add `fault` (bool/string) if sensor is unhealthy; include `timestamp` (ms since boot) if easy.

**17. PWM smoothing:** Yes; apply simple rate limiting/ramping when duty changes (configurable step per update).

**18. Watchdog:** Yes; register critical tasks (sensor read, server loop) with wdt_mgr if practical; otherwise ensure they don’t block.

**19. Defaults vs overrides:** Provide sane defaults in code matching answers above, but always load from config_store at startup and allow overrides via config or future API.
