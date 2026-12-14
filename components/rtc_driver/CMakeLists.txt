idf_component_register(SRCS "rtc_abstraction.c"
                               "rtc_ds3234.c"
                               "rtc_pcf2129.c"
                               "rtc_ds1305.c"
                               "rtc_ds1302.c"
                               "rtc_ds3231.c"
                       INCLUDE_DIRS "."
                       PRIV_REQUIRES driver freertos esp_timer
                       REQUIRES storage)