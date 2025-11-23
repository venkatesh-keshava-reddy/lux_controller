idf_component_register(SRCS "lux_sensor_dfrobot.c"
                      INCLUDE_DIRS "include"
                      REQUIRES rs485_drv config_store)
