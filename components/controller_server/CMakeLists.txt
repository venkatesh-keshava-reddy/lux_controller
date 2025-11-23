idf_component_register(SRCS "controller_server.c"
                      INCLUDE_DIRS "include"
                      REQUIRES esp_http_server pwm_service lux_sensor_dfrobot)
