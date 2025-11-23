#pragma once
#include "esp_err.h"
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// Initialize the DFrobot RS-485 lux sensor wrapper
esp_err_t lux_sensor_dfrobot_init(void);

// Read latest lux value (blocking)
esp_err_t lux_sensor_dfrobot_read(float* lux_out);

// Check if sensor is faulted
bool lux_sensor_dfrobot_is_faulted(void);

// Get last valid lux reading
float lux_sensor_dfrobot_get_last_lux(void);

// Get consecutive fault count
uint8_t lux_sensor_dfrobot_get_fault_count(void);

#ifdef __cplusplus
}
#endif
