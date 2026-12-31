# Zone Config

Comunidad **4**: Zone Config

Nodos: 51

## Nodos

### Funciones / símbolos llamables

- **api_arm()** — `components/web_interface/api_handlers.c`L95
- **api_auth_login()** — `components/web_interface/api_handlers.c`L820
- **api_auth_refresh()** — `components/web_interface/api_handlers.c`L884
- **api_delete_user()** — `components/web_interface/api_handlers.c`L814
- **api_delete_zone()** — `components/web_interface/api_handlers.c`L490
- **api_disarm()** — `components/web_interface/api_handlers.c`L147
- **api_factory_reset()** — `components/web_interface/api_handlers.c`L914
- **api_get_config()** — `components/web_interface/api_handlers.c`L617
- **api_get_events()** — `components/web_interface/api_handlers.c`L557
- **api_get_expansors()** — `components/web_interface/api_handlers.c`L670
- **api_get_logs()** — `components/web_interface/api_handlers.c`L890
- **api_get_state()** — `components/web_interface/api_handlers.c`L81
- **api_get_users()** — `components/web_interface/api_handlers.c`L773
- **api_get_zones()** — `components/web_interface/api_handlers.c`L198
- **api_ota_update()** — `components/web_interface/api_handlers.c`L943
- **api_post_config()** — `components/web_interface/api_handlers.c`L655
- **api_post_expansor()** — `components/web_interface/api_handlers.c`L700
- **api_post_user()** — `components/web_interface/api_handlers.c`L808
- **api_post_zone()** — `components/web_interface/api_handlers.c`L249
- **api_put_zone()** — `components/web_interface/api_handlers.c`L363
- **api_reboot()** — `components/web_interface/api_handlers.c`L896
- **api_rf_enroll()** — `components/web_interface/api_handlers.c`L715
- **api_serve_static()** — `components/web_interface/api_handlers.c`L949
- **api_set_boot_time()** — `components/web_interface/api_handlers.c`L968
- **api_websocket_handler()** — `components/web_interface/api_handlers.c`L933
- **api_wiegand_enroll()** — `components/web_interface/api_handlers.c`L762
- **check_auth()** — `components/web_interface/api_handlers.c`L63
- **send_error()** — `components/web_interface/api_handlers.c`L47
- **send_json_response()** — `components/web_interface/api_handlers.c`L30
- **send_success()** — `components/web_interface/api_handlers.c`L54
- **zone_config_delete()** — `components/sensor_interface/zone_config.c`L107
- **zone_config_export_json()** — `components/sensor_interface/zone_config.c`L161
- **zone_config_import_json()** — `components/sensor_interface/zone_config.c`L199
- **zone_config_init()** — `components/sensor_interface/zone_config.c`L21
- **zone_config_load()** — `components/sensor_interface/zone_config.c`L61
- **zone_config_load_all()** — `components/sensor_interface/zone_config.c`L129
- **zone_config_save()** — `components/sensor_interface/zone_config.c`L27
- **zone_config_save_all()** — `components/sensor_interface/zone_config.c`L144
- **zone_manager_get_all_configs()** — `components/sensor_interface/zone_manager.c`L311
- **zone_manager_init()** — `components/sensor_interface/zone_manager.c`L32
- **zone_manager_update_config()** — `components/sensor_interface/zone_manager.c`L83
- **zone_manager_validate_config()** — `components/sensor_interface/zone_manager.c`L363

### Otros símbolos

- **api_handlers.c** — `components/web_interface/api_handlers.c`L1
- **cJSON**
- **cJSON**
- **esp_err_t**
- **esp_err_t**
- **httpd_req_t**
- **nvs**
- **zone_config.c** — `components/sensor_interface/zone_config.c`L1
- **zone_config_t** — `components/alarm_core/alarm_types.h`L141

## Conexiones con otras comunidades

### → Alarm State Machine (comunidad 0)

- **api_get_state()** calls **alarm_state_to_string()** `L85`
- **api_get_zones()** calls **zone_state_to_string()** `L235`
- **zone_config.c** imports **zone_manager.h** `L7`
- **api_handlers.c** imports **alarm_state_machine.h** `L7`
- **api_handlers.c** imports **zone_manager.h** `L8`

### → Alarm Arm/Disarm (comunidad 1)

- **zone_manager_get_all_configs()** references **esp_err_t** `L311`
- **zone_manager_init()** references **esp_err_t** `L32`
- **zone_manager_update_config()** references **esp_err_t** `L83`
- **zone_manager_validate_config()** references **esp_err_t** `L363`
- **api_arm()** calls **alarm_arm()** `L138`
- **api_disarm()** calls **alarm_disarm()** `L187`
- **api_get_events()** calls **log_buffer_get_event_counter()** `L609`
- **api_get_state()** calls **alarm_get_state()** `L84`

### → Comm Protocols Core (comunidad 2)

- **zone_config.c** imports **zone_config.h** `L6`
- **api_handlers.c** imports **auth_jwt.h** `L15`
- **api_handlers.c** imports **web_server.h** `L16`
- **api_handlers.c** imports **api_handlers.h** `L6`
- **api_handlers.c** imports **esp_http_server** `L19`
- **api_handlers.c** imports **log_buffer.h** `L11`
- **api_handlers.c** imports **rf_433.h** `L13`
- **api_handlers.c** imports **wiegand.h** `L14`

### → RF/Wiegand Protocols (comunidad 3)

- **api_auth_login()** calls **nvs_load_user()** `L853`
- **api_factory_reset()** calls **nvs_factory_reset()** `L925`
- **api_get_config()** calls **nvs_load_system_config()** `L632`
- **api_get_users()** calls **nvs_load_user()** `L789`
- **zone_config.c** imports **esp_log** `L9`
- **zone_config.c** imports **nvs_config.h** `L8`
- **api_handlers.c** imports **esp_log** `L18`
- **api_handlers.c** imports **nvs_config.h** `L10`

### → Expansor 74HC165 (comunidad 6)

- **api_handlers.c** imports **expansor_spi.h** `L12`

### → RTC Driver (comunidad 7)

- **api_handlers.c** imports **rtc_abstraction.h** `L17`

### → Expansor MCP23S17 (comunidad 9)

- **api_get_expansors()** calls **expansor_spi_get_count()** `L680`
- **api_get_expansors()** calls **expansor_spi_get_info()** `L682`

### → Health Monitor (comunidad 10)

- **api_rf_enroll()** calls **rf_start_learn_mode()** `L749`

### → JWT Auth (comunidad 12)

- **api_auth_login()** calls **auth_jwt_generate()** `L869`
- **check_auth()** calls **auth_jwt_verify()** `L77`

### → RS485 Modbus (comunidad 13)

- **zone_config.c** imports **config_master.h** `L10`
- **api_handlers.c** imports **config_master.h** `L21`

### → Zone Bypass Manager (comunidad 16)

- **api_get_state()** calls **zone_get_bypassed_count()** `L88`
- **zone_config.c** imports **string** `L11`
- **api_handlers.c** imports **string** `L22`

### → Config Backup/Log (comunidad 17)

- **api_get_events()** calls **log_buffer_query()** `L590`

## Regresar al índice

[Volver al índice](./index.md)