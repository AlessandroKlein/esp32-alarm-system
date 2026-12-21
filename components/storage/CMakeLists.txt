idf_component_register(SRCS "nvs_config.c"
                               "log_buffer.c"
                               "config_manager.c"
                               "log_forwarder.c"
                       INCLUDE_DIRS "."
                       REQUIRES json
                       PRIV_REQUIRES nvs_flash freertos mbedtls)