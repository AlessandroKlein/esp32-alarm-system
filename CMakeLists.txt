cmake_minimum_required(VERSION 3.16)

# ESP32 Alarm System - Multi-target support
# Targets: esp32, esp32s2, esp32s3, esp32c6, esp32h2, esp32h4, esp32p4

set(EXTRA_COMPONENT_DIRS
    components/alarm_core
    components/sensor_interface
    components/comm_protocols
    components/web_interface
    components/storage
    components/rtc_driver
    components/expansor_spi
    components/power_monitor
)

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(esp32-alarm-system)