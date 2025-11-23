#pragma once
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

// Initialize PWM service and configure LEDC timer/channel for LED driver
esp_err_t pwm_service_init(void);

// Set PWM duty (0.0 - 1.0)
esp_err_t pwm_service_set_duty(float duty_norm);

// Optional: run closed-loop update with provided target/output (placeholder)
esp_err_t pwm_service_update_from_target(float target_lux, float measured_lux);

#ifdef __cplusplus
}
#endif
