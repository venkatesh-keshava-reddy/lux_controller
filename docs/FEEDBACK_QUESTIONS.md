# Questions on Implementation Plan Feedback

## Question 1: Control Loop Deadband
Feedback item #4 mentions adding "a small deadband to reduce chatter."

**Question:** What deadband value should be used?
- **Option A:** Fixed deadband (e.g., ±50 lux around target)
- **Option B:** Percentage-based deadband (e.g., ±2% of target)
- **Option C:** Configurable via config_store (`loop/deadband_lux`)

**Suggested approach:** Option C with default 50 lux?

**Answer:** Option C. Make `loop/deadband_lux` configurable via config_store with a default of 50 lux.

---

## Question 2: Mode/Target Persistence on Boot
Feedback item #9 mentions mode and target_lux should persist.

**Question:** What should the behavior be on first boot (no prior state)?
- Default mode: Manual (0) or Auto (1)?
- Default target_lux: 0 or some reasonable value like 10000 lux?

**Suggested defaults:**
- `loop/enabled`: 0 (manual mode)
- `loop/target_lux`: 0 (no target set)
- On reboot, restore previous mode/target

Is this correct?

**Answer:** Yes. Defaults on first boot: `loop/enabled = 0` (manual), `loop/target_lux = 0`. On reboot, restore previous mode/target if present.

---

## Question 3: Watchdog Timeouts
Feedback item #8 asks for specific timeouts for watchdog registration.

**Question:** What timeout values should be used for each task?
- Sensor read task: `___ ms` (suggest: 1000ms - sensor timeout 500ms + margin)
- Control loop task: `___ ms` (suggest: 500ms - runs every 200ms + margin)
- HTTP server: Register? If yes, timeout = `___ ms`

**Note:** If watchdog timeout is too short, false positives may occur. If too long, hung task won't be detected quickly.

**Answer:** Sensor read task: 1000 ms; Control loop task: 500 ms; HTTP server: do not register with watchdog for PoC unless it becomes blocking.

---

## Question 4: PWM Value Persistence
Feedback item #9 says "manual PWM value need not persist beyond min/max defaults."

**Clarification needed:** Does this mean:
- **Option A:** When in manual mode, current duty is NOT saved to NVS (reboot resets to 0% or some default)
- **Option B:** When in manual mode, current duty IS saved to NVS on every change (reboot restores last duty)

**Interpretation:** Option A (don't persist manual duty, only min/max limits persist)

Is this correct?

**Answer:** Correct. Option A—do not persist manual duty; reboot resets to default within min/max limits.

---

## Question 5: Sensor Retry Backoff Strategy
Feedback item #2 mentions "Add retries/backoff per the answers."

**Question:** What backoff strategy?
- **Fixed interval:** Always retry after 500ms (simple)
- **Exponential backoff:** 500ms, 1000ms, 2000ms, then give up (more sophisticated)
- **Linear backoff:** 500ms, 1000ms, 1500ms, then give up

**Suggested approach:** Fixed interval (simpler for PoC)?

**Answer:** Fixed interval retries (e.g., 500 ms) for PoC; after N consecutive failures, mark fault and optionally back off further.

---

## Question 6: Config Validation on Load
Feedback item #7 mentions "validation rules (ranges) to avoid bad NVS state."

**Question:** What should happen when invalid config is detected?
- **Option A:** Use default value and log warning (permissive)
- **Option B:** Abort boot and require factory reset (strict)
- **Option C:** Use default value, log error, and mark NVS as corrupted (needs attention)

**Suggested approach:** Option A (use defaults, log warnings, continue boot)

**Answer:** Option A—use defaults, log warnings, continue boot.

---

## Question 7: API Error Response Format
Feedback item #6 mentions including "error codes and validation ranges."

**Question:** Should error responses include numeric error codes in addition to messages?

**Example with error codes:**
```json
{
  "ok": false,
  "error": "Invalid duty value",
  "error_code": 1001,
  "details": "duty must be between 0.0 and 1.0"
}
```

**Or simpler (current plan):**
```json
{
  "ok": false,
  "error": "Invalid duty value (must be 0.0-1.0)"
}
```

**Preference?** Simpler format for PoC, or include error codes?

**Answer:** Keep it simple for PoC: no numeric error codes; return clear messages with valid ranges.

---

## Notes
Please answer these questions or confirm suggested defaults. If all suggestions are acceptable, I'll proceed with updating the documents accordingly.
