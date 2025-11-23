#include "lux_sensor_dfrobot.h"
#include "rs485_drv.h"
#include "esp_log.h"

static const char *TAG = "lux_dfrobot";

esp_err_t lux_sensor_dfrobot_init(void)
{
    ESP_LOGW(TAG, "lux_sensor_dfrobot_init stub - configure sensor over RS-485");
    return ESP_OK;
}

esp_err_t lux_sensor_dfrobot_read(float* lux_out)
{
    if (!lux_out) {
        return ESP_ERR_INVALID_ARG;
    }
    // Placeholder: query sensor over RS-485 and decode response per DFrobot docs
    *lux_out = 0.0f;
    ESP_LOGW(TAG, "lux_sensor_dfrobot_read stub");
    return ESP_OK;
}
