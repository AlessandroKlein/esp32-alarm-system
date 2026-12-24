# main/CMakeLists.txt - Component registration with conditional dependencies
# Components are only required when their corresponding CONFIG_ALARM_HAS_* flag is enabled.
# Source code is NOT modified - all files use #ifdef for conditional compilation.

# Build the list of private required components based on Kconfig flags
set(MAIN_PRIV_REQUIRES nvs_flash esp_timer driver freertos alarm_stubs)

if(CONFIG_ALARM_HAS_ALARM_CORE)
    list(APPEND MAIN_PRIV_REQUIRES alarm_core)
endif()

if(CONFIG_ALARM_HAS_SENSOR_INTERFACE)
    list(APPEND MAIN_PRIV_REQUIRES sensor_interface)
endif()

if(CONFIG_ALARM_HAS_COMM_PROTOCOLS)
    list(APPEND MAIN_PRIV_REQUIRES comm_protocols)
endif()

if(CONFIG_ALARM_HAS_WEB)
    list(APPEND MAIN_PRIV_REQUIRES web_interface)
endif()

if(CONFIG_ALARM_HAS_STORAGE)
    list(APPEND MAIN_PRIV_REQUIRES storage)
endif()

if(CONFIG_ALARM_HAS_EXPANSOR_SPI)
    list(APPEND MAIN_PRIV_REQUIRES expansor_spi)
endif()

if(CONFIG_ALARM_HAS_ETHERNET)
    list(APPEND MAIN_PRIV_REQUIRES ethernet)
endif()

if(CONFIG_ALARM_HAS_SPIFFS)
    list(APPEND MAIN_PRIV_REQUIRES spiffs)
endif()

idf_component_register(SRCS "app_main.c"
                       INCLUDE_DIRS "." "../include"
                       PRIV_REQUIRES ${MAIN_PRIV_REQUIRES})
