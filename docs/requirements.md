# Controller PoC Requirements (DFrobot RS-485 Lux + PWM)

## Goals
- Closed-loop light control with DFrobot RS-485 lux sensor as feedback.
- Expose a simple API (HTTP/TCP) for Calibrator to set PWM or target and fetch telemetry.
- Respond to UDP discovery from Calibrator (no manual IP entry).
- Persist controller name, PWM limits, sensor settings via config_store/config_mgr.
- Reuse esp_ng components where possible (net_mgr, app_startup, config_store, udp_broadcast).

## Architecture (Controller)
- Startup: call `app_startup_run_generic()` (esp_ng) to bring up Wi-Fi/events/NVS.
- Discovery: add a UDP listener (reuse esp_ng udp_broadcast or custom socket) that replies with JSON `{role:"controller", name, ip, port}`.
- RS-485 layer (`rs485_drv`): UART with DE/RE control, blocking send/recv with timeouts.
- Sensor wrapper (`lux_sensor_dfrobot`): implement DFrobot protocol (from `D:\Devel\LVGL\LUX_Controller\docs`), return lux.
- PWM service (`pwm_service`): configure LEDC timer/channel; apply duty; enforce limits; optional smoothing.
- Server (`controller_server`): HTTP (preferred) or TCP with endpoints:
  - `POST /pwm {"duty":0.0-1.0}` or `SET_PWM <0..1>`
  - `POST /target {"lux":X}` (if controller applies local map)
  - `GET /telemetry` ? `{lux, duty, status, name}`
- Config persistence: use config_store (or config_mgr) keys for `device_name`, `controller_name`, `api_port`, `udp_port`, `pwm_min/max`, `sensor params`.
- WDT/logging: optional wdt_mgr if desired.

## Implementation tasks for Claude
1) Integrate esp_ng: add `framework/` (already subtree) and esp_ng deps to `main/CMakeLists.txt` REQUIRES: `app_startup`, `config_store`, `net_mgr`, `udp_broadcast`.
2) Implement `rs485_drv` (UART config, DE/RE pins, send/recv with timeout).
3) Implement `lux_sensor_dfrobot` protocol per docs; provide init/read; handle errors/timeouts.
4) Implement `pwm_service` with LEDC; set/apply duty; clamp to min/max; expose API for closed-loop update (optional).
5) Implement `controller_server` HTTP/TCP endpoints per schema; include CORS or simple JSON; thread-safe access to sensor/PWM state.
6) Add UDP discovery responder; listen for broadcast and reply with controller info (name/ip/port).
7) Persist/load config via config_store; define key names; provide defaults; document them.
8) Update `main.c` to call `app_startup_run_generic()`, then init services; ensure NVS is ready before config access.
9) Add minimal tests (if time): config_store defaults, PWM clamp logic, sensor decode unit test.

## DFrobot RS-485 specifics (from docs path)
- Use `D:\Devel\LVGL\LUX_Controller\docs` for protocol frames, baud, addressing.
- Validate responses; retry on CRC/timeout; provide status flags for telemetry.

## API/Data
- Telemetry should include: `lux`, `duty`, `status` (OK/ERROR/NO_SENSOR), `name`.
- Controller name: stored and included in discovery/telemetry.

## Build
- Standard ESP-IDF CMake (see top-level CMakeLists.txt).
- Depends on esp-idf components: nvs_flash, esp_event, esp_netif, esp_http_server, LEDC driver.
- Uses esp_ng components: app_startup, config_store, net_mgr, udp_broadcast.

## Notes
- Keep stubs minimal but ready for implementation; no UI on controller.
- Align API schema with Calibrator requirements doc.
