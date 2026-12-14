idf_component_register(SRCS "app_main.c"
                       INCLUDE_DIRS "."
                       REQUIRES alarm_core sensor_interface comm_protocols web_interface storage rtc_driver expansor_spi power_monitor
                       PRIV_REQUIRES nvs_flash esp_timer driver freertos esp_wifi esp_eth mqtt cjson mbedtls)