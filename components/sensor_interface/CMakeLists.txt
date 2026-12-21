idf_component_register(SRCS "zone_manager.c"
                               "eol_adc.c"
                               "zone_config.c"
                       INCLUDE_DIRS "."
                       REQUIRES expansor_spi storage
                       PRIV_REQUIRES driver freertos)