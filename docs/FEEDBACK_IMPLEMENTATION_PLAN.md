# Feedback on IMPLEMENTATION_PLAN.md

Overall: The plan is solid and aligns with the answers, with clear phases and deliverables. A few clarifications/adjustments to keep it consistent and actionable:

1) Config defaults vs. code defaults
- Specify explicit code defaults (matching Answers): RS-485 TX=17, RX=18, DE=19, UART=1; PWM GPIO=10, 5 kHz, 10-bit, min/max 0–100%; HTTP 8080; UDP 8888; sensor addr 0x01, baud 9600, interval 200 ms; MAC-based controller name. Load all from config_store at startup, overrideable via future API.

2) CRC/Modbus details
- Ensure COMPONENT_LUX_SENSOR.md includes the exact frame formats, CRC-16 polynomial, and byte order for DFrobot. Confirm register addresses/lengths (32-bit lux as two registers). Add retries/backoff per the answers.

3) Smoothing choice
- Prefer LEDC hardware fade if feasible; if not, implement a simple ramp with configurable step/interval (config keys). Reflect that in COMPONENT_PWM_SERVICE.md.

4) Control loop tuning
- Start with proportional-only; add a small deadband to reduce chatter. Make Kp, update_ms config-driven (loop/* keys). Clamp duty after applying control and smoothing.

5) Discovery rate limiting
- Document rate limiting in UDP_DISCOVERY.md (e.g., 1 response/sec) and ensure Wi-Fi ready check before responding.

6) API schema consistency
- Ensure COMPONENT_SERVER.md/API_REFERENCE.md reflect the chosen JSON fields (`lux`, `duty`, `status`, `name`, `target_lux`, `mode`, optional `fault`, `timestamp`). Include error codes and validation ranges.

7) Config schema
- CONFIG_SCHEMA.md should list the exact keys and defaults per Answers (ctrl/*, rs485/*, pwm/*, sensor/*, loop/*). Add validation rules (ranges) to avoid bad NVS state.

8) Watchdog usage
- Decide which tasks register with wdt_mgr (sensor read, control loop; server only if blocking). Include timeouts/check-ins in the relevant component docs.

9) Auto/manual mode persistence
- Clarify that `mode` and `target_lux` persist (stored in config_store) so reboot resumes prior state; manual PWM value need not persist beyond min/max defaults.

10) Testing notes
- Add a small unit test for CRC-16, duty clamping, and JSON parsing if time allows (even as minimal sanity tests).

No blockers; just ensure the component docs (ARCHITECTURE, CONFIG_SCHEMA, COMPONENT_* files) reflect the above defaults and behaviors so Claude has unambiguous guidance. Pending items: API_REFERENCE.md and TESTING.md still need to be written per the plan.***
