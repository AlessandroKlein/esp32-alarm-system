idf_component_register(SRCS "power_monitor.c"
                               "siren_control.c"
                       INCLUDE_DIRS "."
                       REQUIRES alarm_core expansor_spi
                       PRIV_REQUIRES driver freertos esp_adc_cal esp_timer)