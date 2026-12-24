idf_component_register(SRCS "zone_manager.c"
                               "eol_adc.c"
                               "zone_config.c"
                       INCLUDE_DIRS "." "../alarm_core"
                       REQUIRES expansor_spi storage alarm_core nvs_flash esp_adc
                       PRIV_REQUIRES driver freertos)