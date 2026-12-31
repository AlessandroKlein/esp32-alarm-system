idf_component_register(SRCS "web_server.c"
                               "api_handlers.c"
                               "mqtt_ha.c"
                               "auth_jwt.c"
                               "credential_security.c"
                       INCLUDE_DIRS "."
                       REQUIRES alarm_core sensor_interface comm_protocols storage rtc_driver driver esp_http_server esp_wifi vfs efuse expansor_spi
                       PRIV_REQUIRES esp_https_server mqtt json freertos mbedtls esp_http_client)
