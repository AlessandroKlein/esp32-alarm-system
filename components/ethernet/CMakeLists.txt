idf_component_register(SRCS "ethernet.c"
                       INCLUDE_DIRS "."
                       REQUIRES driver freertos esp_eth esp_timer
                       PRIV_REQUIRES esp_eth esp_wifi lwip)
