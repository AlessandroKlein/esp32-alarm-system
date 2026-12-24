# main/CMakeLists.txt - Component registration
# Source code uses #ifdef CONFIG_ALARM_HAS_* for conditional compilation

idf_component_register(SRCS "app_main.c"
                       INCLUDE_DIRS "." "../include"
                       REQUIRES alarm_core sensor_interface comm_protocols web_interface storage expansor_spi ethernet spiffs
                       PRIV_REQUIRES nvs_flash esp_timer driver freertos)
