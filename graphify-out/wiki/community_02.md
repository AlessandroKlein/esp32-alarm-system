# Comm Protocols Core

Comunidad **2**: Comm Protocols Core

Nodos: 61

## Nodos

### Funciones / símbolos llamables

- **core0_rtc_sync_task()** — `main/app_main.c`L688
- **core0_task_init()** — `main/app_main.c`L313
- **core0_web_server_task()** — `main/app_main.c`L643
- **core1_alarm_task()** — `main/app_main.c`L382
- **core1_task_init()** — `main/app_main.c`L260
- **core1_watchdog_task()** — `main/app_main.c`L446
- **main()** — `test/integration/integration_test.c`L442
- **web_server_broadcast()** — `components/web_interface/web_server.c`L96
- **web_server_broadcast_json()** — `components/web_interface/web_server.c`L102
- **web_server_get_handle()** — `components/web_interface/web_server.c`L90
- **web_server_start()** — `components/web_interface/web_server.c`L51
- **web_server_stop()** — `components/web_interface/web_server.c`L81
- **wifi_sta_connect_from_nvs()** — `main/app_main.c`L473

### Otros símbolos

- **api_handlers.h** — `components/web_interface/api_handlers.h`L1
- **app_main.c** — `main/app_main.c`L1
- **auth_jwt.h** — `components/web_interface/auth_jwt.h`L1
- **cJSON**
- **can_bus.h** — `components/comm_protocols/can_bus.h`L1
- **cjson**
- **config_manager.h** — `components/storage/config_manager.h`L1
- **esp_err**
- **esp_err_t**
- **esp_err_t**
- **esp_http_server**
- **esp_https_server**
- **esp_wifi**
- **ethernet.h** — `components/ethernet/ethernet.h`L1
- **expansor_74hc165.h** — `components/expansor_spi/expansor_74hc165.h`L1
- **expansor_74hc595.h** — `components/expansor_spi/expansor_74hc595.h`L1
- **expansor_74lvc138a.h** — `components/expansor_spi/expansor_74lvc138a.h`L1
- **expansor_mcp23017.h** — `components/expansor_spi/expansor_mcp23017.h`L1
- **expansor_sc16is750.h** — `components/expansor_spi/expansor_sc16is750.h`L1
- **hc165_info_t** — `components/expansor_spi/expansor_74hc165.h`L17
- **hc595_info_t** — `components/expansor_spi/expansor_74hc595.h`L17
- **httpd_handle_t**
- **integration_test.c** — `test/integration/integration_test.c`L1
- **level_shifter_t** — `components/comm_protocols/wiegand.h`L94
- **log_buffer.h** — `components/storage/log_buffer.h`L1
- **log_stats_t** — `components/storage/log_buffer.h`L28
- **lvc138a_info_t** — `components/expansor_spi/expansor_74lvc138a.h`L17
- **mcp23017_info_t** — `components/expansor_spi/expansor_mcp23017.h`L43
- **mqtt_ha.h** — `components/web_interface/mqtt_ha.h`L1
- **nvs_flash**
- **rf_433.h** — `components/comm_protocols/rf_433.h`L1
- **rs485_modbus.h** — `components/comm_protocols/rs485_modbus.h`L1
- **sc16is750_info_t** — `components/expansor_spi/expansor_sc16is750.h`L20
- **security.h** — `components/security/security.h`L1
- **siren_control.h** — `components/power_monitor/siren_control.h`L1
- **siren_pattern_t** — `components/power_monitor/siren_control.h`L14
- **stdbool**
- **stdint**
- **stdio**
- **tamper_event_t** — `components/security/security.h`L20
- **web_config.h** — `components/web_interface/web_config.h`L1
- **web_server.c** — `components/web_interface/web_server.c`L1
- **web_server.h** — `components/web_interface/web_server.h`L1
- **wiegand.h** — `components/comm_protocols/wiegand.h`L1
- **wiegand_keypad_event_t** — `components/comm_protocols/wiegand.h`L53
- **wiegand_keypad_info_t** — `components/comm_protocols/wiegand.h`L43
- **wiegand_keypad_type_t** — `components/comm_protocols/wiegand.h`L27
- **zone_config.h** — `components/sensor_interface/zone_config.h`L1

## Conexiones con otras comunidades

### → Alarm State Machine (comunidad 0)

- **log_buffer.h** imports **alarm_types.h** `L7`
- **zone_config.h** imports **alarm_types.h** `L7`
- **can_bus.h** imports **alarm_types.h** `L8`
- **mqtt_ha.h** imports **alarm_types.h** `L8`
- **app_main.c** imports **alarm_state_machine.h** `L19`
- **app_main.c** imports **zone_manager.h** `L20`
- **integration_test.c** imports **alarm_state_machine.h** `L11`
- **integration_test.c** imports **zone_manager.h** `L12`

### → Alarm Arm/Disarm (comunidad 1)

- **integration_test.c** contains **test_eol_tamper_detection()** `L155`
- **integration_test.c** contains **test_eol_wire_cut_detection()** `L189`
- **integration_test.c** contains **test_deol_5_states()** `L212`
- **integration_test.c** contains **tearDown()** `L65`
- **integration_test.c** contains **test_basic_arm_disarm_cycle()** `L92`

### → RF/Wiegand Protocols (comunidad 3)

- **wifi_sta_connect_from_nvs()** calls **nvs_load_system_config()** `L477`
- **wiegand.h** contains **wiegand_card_data_t** `L15`
- **web_server.c** imports **esp_log** `L9`
- **app_main.c** imports **nvs_config.h** `L41`
- **app_main.c** imports **esp_log** `L12`
- **app_main.c** imports **esp_timer** `L15`
- **integration_test.c** imports **esp_log** `L7`
- **integration_test.c** imports **nvs_config.h** `L22`

### → Expansor 74HC595 (comunidad 5)

- **app_main.c** imports **freertos** `L8`
- **app_main.c** imports **task** `L9`
- **integration_test.c** imports **freertos** `L9`
- **integration_test.c** imports **task** `L10`

### → Expansor 74HC165 (comunidad 6)

- **app_main.c** imports **gpio** `L16`
- **app_main.c** imports **expansor_spi.h** `L27`
- **integration_test.c** imports **gpio** `L8`
- **integration_test.c** imports **expansor_spi.h** `L13`

### → RTC Driver (comunidad 7)

- **app_main.c** imports **rtc_abstraction.h** `L23`
- **integration_test.c** imports **rtc_abstraction.h** `L20`
- **integration_test.c** contains **test_rtc_timekeeping()** `L337`

### → Ethernet Driver (comunidad 8)

- **web_config.h** contains **web_access_mode_t** `L16`
- **app_main.c** imports **esp_event** `L39`
- **app_main.c** imports **esp_netif** `L40`
- **app_main.c** contains **network_priority_loop()** `L533`
- **app_main.c** contains **core0_network_task()** `L622`

### → Expansor MCP23S17 (comunidad 9)

- **app_main.c** contains **core1_sensor_poll_task()** `L417`
- **integration_test.c** contains **setUp()** `L36`

### → Health Monitor (comunidad 10)

- **app_main.c** imports **esp_system** `L11`
- **app_main.c** imports **esp_task_wdt** `L17`
- **app_main.c** imports **queue** `L10`
- **integration_test.c** contains **test_rf_remote_enroll_rolling_code()** `L254`

### → RS485 Modbus (comunidad 13)

- **web_server.c** imports **config_master.h** `L13`
- **app_main.c** imports **config_master.h** `L37`
- **integration_test.c** contains **test_siren_patterns()** `L307`

### → Power Monitor (comunidad 14)

- **app_main.c** imports **power_monitor.h** `L24`
- **integration_test.c** imports **power_monitor.h** `L18`
- **integration_test.c** contains **test_power_monitor_events()** `L291`

### → State Persistence (comunidad 15)

- **security.h** contains **cellular_state_t** `L44`
- **app_main.c** contains **app_main()** `L81`

### → Zone Bypass Manager (comunidad 16)

- **web_server.c** imports **string** `L14`
- **app_main.c** imports **string** `L7`
- **integration_test.c** imports **unity** `L6`

### → Config Backup/Log (comunidad 17)

- **log_buffer.h** contains **log_query_t** `L18`
- **app_main.c** contains **core0_storage_task()** `L662`
- **integration_test.c** contains **test_log_buffer_circular()** `L388`

### → Board Config/CAN (comunidad 18)

- **app_main.c** imports **board_config.h** `L34`
- **integration_test.c** contains **test_multi_target_build()** `L415`

## Regresar al índice

[Volver al índice](./index.md)