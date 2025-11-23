# PWM Service Implementation Plan

## Component: `pwm_service`

**Location:** `components/pwm_service/`

**Purpose:** PWM output control using ESP32 LEDC peripheral with configurable limits and smoothing.

## API (Already Defined)

```c
esp_err_t pwm_service_init(void);
esp_err_t pwm_service_set_duty(float duty_norm);
esp_err_t pwm_service_update_from_target(float target_lux, float measured_lux);
```

## Additional API (For Status/Configuration)

```c
float pwm_service_get_duty(void);  // Get current duty (0.0-1.0)
esp_err_t pwm_service_set_limits(float min, float max);  // Set duty limits
```

## Configuration

### Default Values (Overridable via config_store)
- **GPIO:** 10
- **LEDC Timer:** LEDC_TIMER_0
- **LEDC Channel:** LEDC_CHANNEL_0
- **Frequency:** 5000 Hz
- **Resolution:** 10 bits (0-1023)
- **Min duty:** 0% (0.0)
- **Max duty:** 100% (1.0)

### Config Store Keys (Namespace: "cfg")
- `pwm/gpio`: PWM output GPIO pin
- `pwm/freq`: PWM frequency in Hz
- `pwm/res_bits`: Resolution in bits (8, 10, 12, 13)
- `pwm/min_duty`: Minimum duty % (0-100)
- `pwm/max_duty`: Maximum duty % (0-100)

## Implementation Details

### Internal State
```c
typedef struct {
    ledc_timer_t timer;
    ledc_channel_t channel;
    gpio_num_t gpio;
    uint32_t freq_hz;
    ledc_timer_bit_t resolution;
    uint32_t max_duty_value;  // 2^resolution - 1
    float min_duty;           // 0.0 - 1.0
    float max_duty;           // 0.0 - 1.0
    float current_duty;       // Current normalized duty
    float target_duty;        // Target for smoothing
    bool smoothing_enabled;
    uint32_t ramp_step_ms;    // Smoothing step interval
} pwm_service_state_t;

static pwm_service_state_t s_pwm_state;
```

### Initialization (`pwm_service_init`)

1. **Load configuration from config_store:**
   ```c
   uint32_t gpio = 10;
   config_store_get_u32("cfg", "pwm/gpio", &gpio);

   uint32_t freq = 5000;
   config_store_get_u32("cfg", "pwm/freq", &freq);

   uint32_t res_bits = 10;
   config_store_get_u32("cfg", "pwm/res_bits", &res_bits);

   uint32_t min_pct = 0;
   config_store_get_u32("cfg", "pwm/min_duty", &min_pct);

   uint32_t max_pct = 100;
   config_store_get_u32("cfg", "pwm/max_duty", &max_pct);
   ```

2. **Initialize state:**
   ```c
   s_pwm_state.timer = LEDC_TIMER_0;
   s_pwm_state.channel = LEDC_CHANNEL_0;
   s_pwm_state.gpio = (gpio_num_t)gpio;
   s_pwm_state.freq_hz = freq;
   s_pwm_state.resolution = (ledc_timer_bit_t)res_bits;
   s_pwm_state.max_duty_value = (1 << res_bits) - 1;
   s_pwm_state.min_duty = min_pct / 100.0f;
   s_pwm_state.max_duty = max_pct / 100.0f;
   s_pwm_state.current_duty = 0.0f;
   s_pwm_state.target_duty = 0.0f;
   s_pwm_state.smoothing_enabled = true;
   s_pwm_state.ramp_step_ms = 50; // 50ms steps
   ```

3. **Configure LEDC timer:**
   ```c
   ledc_timer_config_t timer_conf = {
       .speed_mode = LEDC_LOW_SPEED_MODE,
       .timer_num = s_pwm_state.timer,
       .duty_resolution = s_pwm_state.resolution,
       .freq_hz = s_pwm_state.freq_hz,
       .clk_cfg = LEDC_AUTO_CLK
   };
   esp_err_t err = ledc_timer_config(&timer_conf);
   if (err != ESP_OK) {
       ESP_LOGE(TAG, "LEDC timer config failed: %d", err);
       return err;
   }
   ```

4. **Configure LEDC channel:**
   ```c
   ledc_channel_config_t channel_conf = {
       .gpio_num = s_pwm_state.gpio,
       .speed_mode = LEDC_LOW_SPEED_MODE,
       .channel = s_pwm_state.channel,
       .timer_sel = s_pwm_state.timer,
       .duty = 0,  // Start at 0%
       .hpoint = 0
   };
   err = ledc_channel_config(&channel_conf);
   if (err != ESP_OK) {
       ESP_LOGE(TAG, "LEDC channel config failed: %d", err);
       return err;
   }
   ```

5. **Optional: Install LEDC fade service (for hardware smoothing):**
   ```c
   // ledc_fade_func_install(0); // Uncomment if using hardware fade
   ```

6. **Return ESP_OK**

### Set Duty (`pwm_service_set_duty`)

**Purpose:** Set PWM duty cycle with clamping and optional smoothing.

**Parameters:**
- `duty_norm`: Desired duty cycle (0.0 = 0%, 1.0 = 100%)

**Steps:**

1. **Validate input:**
   ```c
   if (duty_norm < 0.0f) duty_norm = 0.0f;
   if (duty_norm > 1.0f) duty_norm = 1.0f;
   ```

2. **Clamp to configured limits:**
   ```c
   if (duty_norm < s_pwm_state.min_duty) duty_norm = s_pwm_state.min_duty;
   if (duty_norm > s_pwm_state.max_duty) duty_norm = s_pwm_state.max_duty;
   ```

3. **Apply smoothing (if enabled):**
   ```c
   if (s_pwm_state.smoothing_enabled) {
       s_pwm_state.target_duty = duty_norm;
       // Actual duty will ramp in background task
       // For now, apply directly (smoothing task in Phase 7)
   } else {
       s_pwm_state.current_duty = duty_norm;
       s_pwm_state.target_duty = duty_norm;
   }
   ```

4. **Convert to LEDC duty value:**
   ```c
   uint32_t duty_value = (uint32_t)(s_pwm_state.current_duty * s_pwm_state.max_duty_value);
   ```

5. **Set LEDC duty:**
   ```c
   esp_err_t err = ledc_set_duty(LEDC_LOW_SPEED_MODE, s_pwm_state.channel, duty_value);
   if (err != ESP_OK) return err;

   err = ledc_update_duty(LEDC_LOW_SPEED_MODE, s_pwm_state.channel);
   if (err != ESP_OK) return err;
   ```

6. **Log (debug):**
   ```c
   ESP_LOGD(TAG, "Set duty: %.2f%% (raw: %lu)", duty_norm * 100.0f, duty_value);
   ```

7. **Return ESP_OK**

### Update from Target (`pwm_service_update_from_target`)

**Purpose:** Adjust PWM based on target lux and measured lux (simple proportional control with deadband).

**Parameters:**
- `target_lux`: Desired lux value
- `measured_lux`: Current measured lux value

**Steps:**

1. **Calculate error:**
   ```c
   float error = target_lux - measured_lux;
   ```

2. **Load deadband from config:**
   ```c
   uint32_t deadband = 50; // Default: 50 lux
   config_store_get_u32("cfg", "loop/deadband_lux", &deadband);
   ```

3. **Check deadband (reduce chatter):**
   ```c
   if (fabsf(error) < deadband) {
       // Within deadband, no adjustment needed
       ESP_LOGD(TAG, "Within deadband (error=%.1f < %lu), no PWM change", error, deadband);
       return ESP_OK;
   }
   ```

4. **Load proportional gain from config:**
   ```c
   uint32_t kp_scaled = 1000; // Default: 1.0 (scaled by 1000)
   config_store_get_u32("cfg", "loop/kp", &kp_scaled);
   float kp = kp_scaled / 1000.0f;
   ```

5. **Calculate duty adjustment:**
   ```c
   // Simple proportional control: adjust duty based on error
   // Normalize error to duty change (assume max lux ~200,000)
   float error_norm = error / 200000.0f;
   float duty_change = kp * error_norm;
   ```

6. **Update duty:**
   ```c
   float new_duty = s_pwm_state.current_duty + duty_change;
   return pwm_service_set_duty(new_duty);  // Clamping applied in set_duty
   ```

**Note:**
- Deadband prevents unnecessary PWM adjustments when close to target
- Clamping to min/max limits is handled in `pwm_service_set_duty()`
- This is a simplified proportional controller; more sophisticated control (PID, calibration curves) can be added later

### Get Duty (`pwm_service_get_duty`)

```c
float pwm_service_get_duty(void) {
    return s_pwm_state.current_duty;
}
```

### Set Limits (`pwm_service_set_limits`)

```c
esp_err_t pwm_service_set_limits(float min, float max) {
    if (min < 0.0f || min > 1.0f) return ESP_ERR_INVALID_ARG;
    if (max < 0.0f || max > 1.0f) return ESP_ERR_INVALID_ARG;
    if (min > max) return ESP_ERR_INVALID_ARG;

    s_pwm_state.min_duty = min;
    s_pwm_state.max_duty = max;

    // Clamp current duty if out of new range
    if (s_pwm_state.current_duty < min) {
        pwm_service_set_duty(min);
    } else if (s_pwm_state.current_duty > max) {
        pwm_service_set_duty(max);
    }

    return ESP_OK;
}
```

## Smoothing Implementation (Phase 7)

### Option A: Software Ramping (Background Task)

Create a FreeRTOS task that gradually adjusts duty:

```c
static void pwm_ramp_task(void* arg) {
    while (1) {
        if (s_pwm_state.current_duty != s_pwm_state.target_duty) {
            float diff = s_pwm_state.target_duty - s_pwm_state.current_duty;
            float step = 0.01f; // 1% per step

            if (fabs(diff) < step) {
                s_pwm_state.current_duty = s_pwm_state.target_duty;
            } else {
                s_pwm_state.current_duty += (diff > 0) ? step : -step;
            }

            // Apply duty
            uint32_t duty_value = (uint32_t)(s_pwm_state.current_duty * s_pwm_state.max_duty_value);
            ledc_set_duty(LEDC_LOW_SPEED_MODE, s_pwm_state.channel, duty_value);
            ledc_update_duty(LEDC_LOW_SPEED_MODE, s_pwm_state.channel);
        }

        vTaskDelay(pdMS_TO_TICKS(s_pwm_state.ramp_step_ms));
    }
}
```

Start task in `pwm_service_init()`:
```c
xTaskCreate(pwm_ramp_task, "pwm_ramp", 2048, NULL, 5, NULL);
```

### Option B: LEDC Hardware Fade (Preferred)

Use ESP32's built-in LEDC fade functionality:

```c
// In init:
ledc_fade_func_install(0);

// In set_duty:
ledc_set_fade_time_and_start(LEDC_LOW_SPEED_MODE,
                              s_pwm_state.channel,
                              duty_value,
                              1000, // 1000ms fade time
                              LEDC_FADE_NO_WAIT);
```

**Benefit:** Hardware-accelerated, no CPU overhead.

## Error Handling

- **Invalid parameters:** Return `ESP_ERR_INVALID_ARG`
- **LEDC init failure:** Log error and abort (critical)
- **Out-of-range duty:** Clamp to valid range (no error)

## Testing

### Unit Tests
- Test duty clamping (min/max limits)
- Test normalized to raw conversion (0.0 → 0, 1.0 → max_duty_value)

### Integration Tests
- Verify PWM output with oscilloscope
- Test frequency and duty accuracy
- Verify smoothing behavior

## Dependencies

- ESP-IDF components: `driver` (LEDC)
- Framework components: `config_store`

## Notes

- **Resolution tradeoff:** Higher resolution (13-bit) requires lower max frequency
- **Frequency limits:**
  - 10-bit @ 80 MHz APB: Max ~78 kHz
  - 13-bit @ 80 MHz APB: Max ~10 kHz
  - 5 kHz @ 10-bit is well within limits
- **Thread safety:** Add mutex if accessed from multiple tasks

## Future Enhancements

- Support multiple PWM channels (RGB LEDs, etc.)
- Add configurable gamma correction for LED linearity
- Implement PID control for `update_from_target`
- Add telemetry for PWM waveform analysis
