idf_component_register(SRCS "main.c"
                      INCLUDE_DIRS "."
                      REQUIRES
                        nvs_flash
                        esp_event
                        esp_netif
                        app_startup
                        config_store
                        net_mgr
                        udp_broadcast
                        pwm_service
                        controller_server
                        lux_sensor_dfrobot
                        rs485_drv)
