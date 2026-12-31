# Alarm State Machine

Comunidad **0**: Alarm State Machine

Nodos: 75

## Nodos

### Funciones / símbolos llamables

- **alarm_get_timer()** — `components/alarm_core/alarm_timers.c`L28
- **alarm_get_timer_remaining()** — `components/alarm_core/alarm_timers.c`L52
- **alarm_is_timer_active()** — `components/alarm_core/alarm_timers.c`L46
- **alarm_reset_timer()** — `components/alarm_core/alarm_timers.c`L86
- **alarm_set_timer_period()** — `components/alarm_core/alarm_timers.c`L62
- **alarm_start_timer()** — `components/alarm_core/alarm_timers.c`L70
- **alarm_state_machine_handle_config_change()** — `components/alarm_stubs/stubs.c`L25
- **alarm_state_machine_handle_event()** — `components/alarm_core/alarm_state_machine.c`L161
- **alarm_state_machine_handle_event()** — `components/alarm_stubs/stubs.c`L24
- **alarm_state_machine_init()** — `components/alarm_stubs/stubs.c`L22
- **alarm_state_machine_tick()** — `components/alarm_stubs/stubs.c`L23
- **alarm_state_to_string()** — `components/alarm_core/zone_response.c`L191
- **alarm_stop_timer()** — `components/alarm_core/alarm_timers.c`L78
- **alarm_timers_init()** — `components/alarm_core/alarm_timers.c`L16
- **api_wiegand_enroll()** — `components/alarm_stubs/stubs.c`L58
- **can_bus_init()** — `components/alarm_stubs/stubs.c`L52
- **can_bus_poll()** — `components/alarm_stubs/stubs.c`L53
- **eol_check_hysteresis()** — `components/sensor_interface/eol_adc.c`L192
- **eol_mode_to_string()** — `components/alarm_core/zone_response.c`L214
- **ha_direct_call_service()** — `components/web_interface/ha_direct.c`L242
- **ha_direct_fire_event()** — `components/web_interface/ha_direct.c`L206
- **ha_direct_init()** — `components/web_interface/ha_direct.c`L20
- **ha_direct_is_configured()** — `components/web_interface/ha_direct.c`L303
- **ha_direct_register_entity()** — `components/web_interface/ha_direct.c`L32
- **ha_direct_update_state()** — `components/web_interface/ha_direct.c`L87
- **ha_direct_update_zone()** — `components/web_interface/ha_direct.c`L144
- **ha_direct_ws_connect()** — `components/web_interface/ha_direct.c`L286
- **ha_direct_ws_disconnect()** — `components/web_interface/ha_direct.c`L294
- **handle_zone_event_in_state()** — `components/alarm_core/alarm_state_machine.c`L637
- **log_buffer_write_entry()** — `components/alarm_stubs/stubs.c`L49
- **nvs_load_alarm_state()** — `components/alarm_stubs/stubs.c`L31
- **nvs_load_alarm_state_persist()** — `components/alarm_stubs/stubs.c`L29
- **nvs_save_alarm_state_persist()** — `components/alarm_stubs/stubs.c`L28
- **nvs_save_alarm_state_simple()** — `components/alarm_stubs/stubs.c`L30
- **power_monitor_init()** — `components/alarm_stubs/stubs.c`L46
- **rf_433_init()** — `components/alarm_stubs/stubs.c`L56
- **rs485_modbus_init()** — `components/alarm_stubs/stubs.c`L54
- **rs485_modbus_poll()** — `components/alarm_stubs/stubs.c`L55
- **rtc_driver_init()** — `components/alarm_stubs/stubs.c`L41
- **rtc_get_unix_time()** — `components/alarm_stubs/stubs.c`L42
- **rtc_sync_ntp()** — `components/alarm_stubs/stubs.c`L43
- **wiegand_init()** — `components/alarm_stubs/stubs.c`L57
- **zone_get_effective_response()** — `components/alarm_core/zone_response.c`L110
- **zone_manager_get_all_configs()** — `components/alarm_stubs/stubs.c`L36
- **zone_manager_get_all_states()** — `components/alarm_stubs/stubs.c`L37
- **zone_manager_get_config()** — `components/alarm_stubs/stubs.c`L38
- **zone_manager_get_enabled_count()** — `components/alarm_stubs/stubs.c`L35
- **zone_manager_init()** — `components/alarm_stubs/stubs.c`L34
- **zone_response_to_string()** — `components/alarm_core/zone_response.c`L170
- **zone_should_trigger()** — `components/alarm_core/zone_response.c`L130
- **zone_state_to_string()** — `components/alarm_core/zone_response.c`L181
- **zone_type_to_string()** — `components/alarm_core/zone_response.c`L202

### Otros símbolos

- **TimerHandle_t**
- **alarm_event_t** — `components/alarm_core/alarm_types.h`L159
- **alarm_state_machine.h** — `components/alarm_core/alarm_state_machine.h`L1
- **alarm_state_persist_t** — `components/alarm_core/alarm_types.h`L215
- **alarm_state_t** — `components/alarm_core/alarm_types.h`L19
- **alarm_timer_id_t** — `components/alarm_core/alarm_types.h`L234
- **alarm_timers.c** — `components/alarm_core/alarm_timers.c`L1
- **alarm_timers_t** — `components/alarm_core/alarm_types.h`L246
- **alarm_types.h** — `components/alarm_core/alarm_types.h`L1
- **cJSON**
- **config_change_type_t** — `components/alarm_core/alarm_types.h`L185
- **eol_mode_t** — `components/alarm_core/alarm_types.h`L69
- **esp_err_t**
- **esp_err_t**
- **esp_err_t**
- **ha_direct.c** — `components/web_interface/ha_direct.c`L1
- **stubs.c** — `components/alarm_stubs/stubs.c`L1
- **timers**
- **zone_manager.h** — `components/sensor_interface/zone_manager.h`L1
- **zone_response.c** — `components/alarm_core/zone_response.c`L1
- **zone_response_t** — `components/alarm_core/alarm_types.h`L53
- **zone_state_t** — `components/alarm_core/alarm_types.h`L78
- **zone_type_t** — `components/alarm_core/alarm_types.h`L32

## Conexiones con otras comunidades

### → Alarm Arm/Disarm (comunidad 1)

- **alarm_state_machine_handle_event()** calls **alarm_trigger()** `L200`
- **handle_zone_event_in_state()** calls **alarm_trigger()** `L656`
- **alarm_types.h** contains **config_change_t** `L198`
- **alarm_types.h** contains **arm_mode_t** `L89`

### → Comm Protocols Core (comunidad 2)

- **alarm_types.h** imports **stdbool** `L8`
- **alarm_types.h** imports **stdint** `L7`
- **zone_manager.h** imports **esp_err** `L8`
- **alarm_state_machine.h** imports **esp_err** `L8`
- **stubs.c** imports **esp_err** `L19`

### → RF/Wiegand Protocols (comunidad 3)

- **alarm_timers.c** imports **esp_log** `L7`
- **zone_response.c** imports **esp_log** `L8`
- **stubs.c** imports **nvs_config.h** `L15`
- **ha_direct.c** imports **esp_log** `L9`

### → Zone Config (comunidad 4)

- **zone_manager_get_all_configs()** references **zone_config_t** `L36`
- **zone_manager_get_config()** references **zone_config_t** `L38`
- **alarm_types.h** contains **zone_config_t** `L141`

### → Expansor 74HC595 (comunidad 5)

- **alarm_types.h** imports **freertos** `L9`
- **alarm_timers.c** imports **freertos** `L8`

### → RTC Driver (comunidad 7)

- **stubs.c** imports **rtc_abstraction.h** `L17`

### → Log Buffer/Forwarder (comunidad 11)

- **alarm_types.h** contains **log_entry_t** `L172`
- **alarm_types.h** contains **event_type_t** `L98`
- **ha_direct.c** imports **esp_http_client** `L10`

### → Power Monitor (comunidad 14)

- **stubs.c** imports **power_monitor.h** `L18`

### → Zone Bypass Manager (comunidad 16)

- **ha_direct.c** imports **string** `L12`

## Regresar al índice

[Volver al índice](./index.md)