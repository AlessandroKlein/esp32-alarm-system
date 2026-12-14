idf_component_register(SRCS "can_bus.c"
                               "rs485_modbus.c"
                               "rf_433.c"
                               "wiegand.c"
                       INCLUDE_DIRS "."
                       REQUIRES alarm_core storage
                       PRIV_REQUIRES driver freertos esp_timer mbedtls
                       EMBED_TXTFILES "rf_protocols.json")