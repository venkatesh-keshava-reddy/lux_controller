#include "rs485_drv.h"
#include "esp_log.h"

static const char *TAG = "rs485_drv";

esp_err_t rs485_drv_init(void)
{
    ESP_LOGW(TAG, "rs485_drv_init stub - configure UART/DE-RE pins");
    return ESP_OK;
}

esp_err_t rs485_drv_send(const uint8_t* data, size_t len)
{
    (void)data; (void)len;
    ESP_LOGW(TAG, "rs485_drv_send stub");
    return ESP_OK;
}

esp_err_t rs485_drv_recv(uint8_t* buf, size_t buf_len, size_t* out_len, uint32_t timeout_ms)
{
    (void)buf; (void)buf_len; (void)out_len; (void)timeout_ms;
    ESP_LOGW(TAG, "rs485_drv_recv stub");
    return ESP_ERR_TIMEOUT;
}
