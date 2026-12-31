# Zone Bypass Manager

Comunidad **16**: Zone Bypass Manager

Nodos: 25

## Nodos

### Funciones / símbolos llamables

- **main()** — `test/unit/alarm_state_machine_test.c`L151
- **setUp()** — `test/unit/alarm_state_machine_test.c`L12
- **tearDown()** — `test/unit/alarm_state_machine_test.c`L18
- **test_alarm_state_transitions()** — `test/unit/alarm_state_machine_test.c`L110
- **test_bypass_manager_basic()** — `test/unit/alarm_state_machine_test.c`L83
- **test_bypass_manager_unbypass_all()** — `test/unit/alarm_state_machine_test.c`L97
- **test_eol_mode_enums()** — `test/unit/alarm_state_machine_test.c`L135
- **test_zone_response_24h_always_triggers()** — `test/unit/alarm_state_machine_test.c`L51
- **test_zone_response_delayed_in_entry_delay()** — `test/unit/alarm_state_machine_test.c`L44
- **test_zone_response_fire_special()** — `test/unit/alarm_state_machine_test.c`L74
- **test_zone_response_instant_in_armed_away()** — `test/unit/alarm_state_machine_test.c`L23
- **test_zone_response_interior_ignored_in_stay()** — `test/unit/alarm_state_machine_test.c`L67
- **test_zone_response_perimeter_in_stay()** — `test/unit/alarm_state_machine_test.c`L60
- **test_zone_state_enums()** — `test/unit/alarm_state_machine_test.c`L142
- **test_zone_type_enums()** — `test/unit/alarm_state_machine_test.c`L124
- **zone_bypass()** — `components/alarm_core/bypass_manager.c`L20
- **zone_get_bypass_bitmap()** — `components/alarm_core/bypass_manager.c`L79
- **zone_get_bypassed_count()** — `components/alarm_core/bypass_manager.c`L109
- **zone_get_bypassed_list()** — `components/alarm_core/bypass_manager.c`L123
- **zone_is_bypassed()** — `components/alarm_core/bypass_manager.c`L55
- **zone_unbypass_all()** — `components/alarm_core/bypass_manager.c`L67

### Otros símbolos

- **alarm_state_machine_test.c** — `test/unit/alarm_state_machine_test.c`L1
- **bypass_manager.c** — `components/alarm_core/bypass_manager.c`L1
- **string**
- **unity**

## Conexiones con otras comunidades

### → Alarm State Machine (comunidad 0)

- **bypass_manager.c** imports **alarm_types.h** `L6`
- **bypass_manager.c** imports **zone_manager.h** `L7`
- **alarm_state_machine_test.c** imports **alarm_timers.c** `L10`
- **alarm_state_machine_test.c** imports **alarm_types.h** `L7`
- **alarm_state_machine_test.c** imports **zone_response.c** `L8`

### → Alarm Arm/Disarm (comunidad 1)

- **zone_bypass()** references **esp_err_t** `L20`
- **zone_bypass()** calls **log_buffer_get_event_counter()** `L40`
- **bypass_manager.c** contains **alarm_force_arm()** `L89`

### → Comm Protocols Core (comunidad 2)

- **bypass_manager.c** imports **log_buffer.h** `L9`

### → RF/Wiegand Protocols (comunidad 3)

- **zone_bypass()** calls **nvs_save_bypass_bitmap()** `L50`
- **zone_unbypass_all()** calls **nvs_save_bypass_bitmap()** `L73`
- **bypass_manager.c** imports **esp_log** `L11`
- **bypass_manager.c** imports **nvs_config.h** `L8`

### → RTC Driver (comunidad 7)

- **bypass_manager.c** imports **rtc_abstraction.h** `L10`

### → RS485 Modbus (comunidad 13)

- **bypass_manager.c** imports **config_master.h** `L12`

## Regresar al índice

[Volver al índice](./index.md)