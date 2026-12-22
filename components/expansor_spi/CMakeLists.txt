idf_component_register(SRCS "expansor_spi.c"
                               "expansor_mcp23s17.c"
                               "expansor_mcp3008.c"
                               "expansor_max31855.c"
                               "expansor_ads1115.c"
                               "expansor_mcp23017.c"
                               "expansor_pcf8575.c"
                               "expansor_74hc165.c"
                               "expansor_74hc595.c"
                               "expansor_74lvc138a.c"
                               "expansor_sc16is750.c"
                       INCLUDE_DIRS "." "../alarm_core"
                       REQUIRES alarm_core
                       PRIV_REQUIRES driver freertos)