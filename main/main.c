#include "esp_log.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "nvs_flash.h"

#include "app_startup.h"

// Internal services
#include "controller_server.h"
#include "pwm_service.h"
#include "lux_sensor_dfrobot.h"
#include "rs485_drv.h"

static const char *TAG = "controller_main";

void app_main(void)
{
    ESP_LOGI(TAG, "Controller PoC starting");

    // Initialize NVS flash (required for config_store)
    ESP_ERROR_CHECK(nvs_flash_init());

    // Run framework startup (WiFi, event bus, config, etc.)
    // Note: app_startup_run_generic() returns void, not esp_err_t
    app_startup_run_generic();

    ESP_LOGI(TAG, "Framework initialized, starting controller services");

    // Initialize RS-485 driver
    ESP_ERROR_CHECK(rs485_drv_init());

    // Initialize DFrobot lux sensor (uses rs485_drv)
    ESP_ERROR_CHECK(lux_sensor_dfrobot_init());

    // Initialize PWM service (stubs for now)
    ESP_ERROR_CHECK(pwm_service_init());

    // Start controller HTTP server (stubs for now)
    ESP_ERROR_CHECK(controller_server_start());

    ESP_LOGI(TAG, "Controller PoC initialized successfully");
}
