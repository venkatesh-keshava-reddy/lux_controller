#pragma once
#include "esp_err.h"
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// Initialize the DFrobot RS-485 lux sensor wrapper
esp_err_t lux_sensor_dfrobot_init(void);

// Read latest lux value (blocking placeholder)
esp_err_t lux_sensor_dfrobot_read(float* lux_out);

#ifdef __cplusplus
}
#endif
