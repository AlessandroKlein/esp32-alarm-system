idf_component_register(SRCS "alarm_state_machine.c"
                               "alarm_timers.c"
                               "zone_response.c"
                               "bypass_manager.c"
                               "health_monitor.c"
                       INCLUDE_DIRS "." "../../include"
                       REQUIRES sensor_interface storage rtc_driver power_monitor json
                       PRIV_REQUIRES freertos esp_timer nvs_flash driver)