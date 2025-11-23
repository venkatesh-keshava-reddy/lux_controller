#include "esp_log.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "nvs_flash.h"

// Internal services
#include "controller_server.h"
#include "pwm_service.h"
#include "lux_sensor_dfrobot.h"
#include "rs485_drv.h"

static const char *TAG = "controller_main";

void app_main(void)
{
    ESP_LOGI(TAG, "Controller PoC starting");

    ESP_ERROR_CHECK(nvs_flash_init());
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    // TODO: load config (device name, PWM limits, sensor params) via config_store/config_mgr

    // TODO: init RS-485 driver (UART, DE/RE pins)
    rs485_drv_init();

    // TODO: init DFrobot lux sensor wrapper (uses rs485_drv)
    lux_sensor_dfrobot_init();

    // TODO: init PWM service for closed-loop control
    pwm_service_init();

    // TODO: start controller server (HTTP/TCP) to accept setpoint/PWM commands and expose telemetry
    controller_server_start();

    ESP_LOGI(TAG, "Controller PoC initialized (stubs)");
}
