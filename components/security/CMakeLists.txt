idf_component_register(SRCS "security.c"
                       INCLUDE_DIRS "."
                       REQUIRES driver freertos esp_timer
                       PRIV_REQUIRES nvs_flash esp_wifi driver)
