#pragma once
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

// Initialize RS-485 UART (configure port, baud, DE/RE pins)
esp_err_t rs485_drv_init(void);

// Send a request frame (blocking placeholder)
esp_err_t rs485_drv_send(const uint8_t* data, size_t len);

// Receive a response frame with timeout (blocking placeholder)
esp_err_t rs485_drv_recv(uint8_t* buf, size_t buf_len, size_t* out_len, uint32_t timeout_ms);

#ifdef __cplusplus
}
#endif
