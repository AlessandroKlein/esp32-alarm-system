idf_component_register(SRCS "web_server.c"
                               "api_handlers.c"
                               "mqtt_ha.c"
                               "auth_jwt.c"
                               "credential_security.c"
                               "web_config.c"
                       INCLUDE_DIRS "."
                       REQUIRES alarm_core sensor_interface comm_protocols storage rtc_driver
                       PRIV_REQUIRES esp_http_server esp_https_server mqtt json freertos mbedtls esp_wifi)