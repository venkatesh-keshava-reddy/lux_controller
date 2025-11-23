#include "controller_server.h"
#include "esp_log.h"

static const char *TAG = "controller_server";

esp_err_t controller_server_start(void)
{
    ESP_LOGW(TAG, "controller_server_start stub - implement HTTP/TCP endpoints for PWM/setpoint/raw data");
    return ESP_OK;
}
