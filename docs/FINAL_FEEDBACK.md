# Feedback on Controller Docs (ARCHITECTURE, CONFIG_SCHEMA, COMPONENT_*, UDP_DISCOVERY, IMPLEMENTATION_PLAN, API_REFERENCE, TESTING)

Overall: The documentation set is thorough and consistent with the answers. Key strengths: clear defaults/config keys, phased plan, and API/discovery specs. A few minor cleanups and confirmations:

- ASCII diagrams: ARCHITECTURE has garbled characters in the block diagram; consider cleaning to pure ASCII or bullet hierarchy. Content is clear otherwise.
- Defaults/config keys: Good alignment with answers; ensure CONFIG_SCHEMA.md matches the listed defaults (RS-485 pins/baud, PWM params, ports, deadband, mode/target persistence). Calibration keys marked optional?OK.
- Control loop: ARCHITECTURE/IMPLEMENTATION_PLAN note proportional control at 200 ms with deadband and Kp from config?consistent. Make sure COMPONENT_PWM_SERVICE mentions clamping after control/smoothing.
- Discovery: UDP_DISCOVERY specifies JSON fields and ports per plan?good. Mention rate limiting (1 resp/sec) and Wi-Fi-ready check when implementing.
- API: If error responses will be simple (no numeric codes), ensure API_REFERENCE.md reflects that. Include validation ranges (duty 0?1, lux >= 0) in the doc.
- Watchdog: IMPLEMENTATION_PLAN and FEEDBACK cover registering sensor/control tasks; keep HTTP server unregistered unless it blocks.
- Testing: TESTING.md lists unit/integration/system tests?good. CRC, clamping, JSON parsing tests are called out?ensure they?re added if time allows.
- Persistence: Mode/target persist; manual duty does not?documented. Good.

No blockers; proceed with implementation following the docs. Suggested minor doc tweaks: clean ASCII art in ARCHITECTURE, add the ?no numeric error codes? note to API_REFERENCE, and note rate limiting in UDP discovery spec.

## Test Harness Integration (for Claude)
- Use the esp_ng test harness pattern:
  - Enable `CONFIG_RUN_UNIT_TESTS` in sdkconfig/menuconfig (Application Configuration -> Enable Unity Test Menu).
  - Add `test_harness` to `PRIV_REQUIRES` in `main/CMakeLists.txt` when the flag is set.
  - In `main.c`, guard with `#ifdef CONFIG_RUN_UNIT_TESTS` and call `app_startup_run_generic()` (for NVS/netif/event loop) then `test_harness_run()`; after the harness exits, reboot via `esp_restart()` (as in esp_ng main).
- Build/run tests in a separate dir (e.g., `-B build_tests`) with `-DCONFIG_RUN_UNIT_TESTS=y` and optional `-DTEST_COMPONENTS=<component>`, then `flash monitor` to get the menu.
- Tag Unity tests with `[controller]` (or similar) so the harness can run them by tag; untagged tests run via “Run ALL”.
