idf_component_register(SRCS "nvs_config.c"
                               "log_buffer.c"
                               "config_manager.c"
                               "log_forwarder.c"
                       INCLUDE_DIRS "."
                       REQUIRES json alarm_core web_interface spiffs esp_http_client vfs driver
                       PRIV_REQUIRES nvs_flash freertos mbedtls)