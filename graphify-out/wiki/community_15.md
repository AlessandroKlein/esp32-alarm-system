# State Persistence

Comunidad **15**: State Persistence

Nodos: 26

## Nodos

### Funciones / símbolos llamables

- **alarm_state_persist_is_valid()** — `components/security/security.c`L565
- **alarm_state_persist_load()** — `components/security/security.c`L537
- **alarm_state_persist_save()** — `components/security/security.c`L513
- **app_main()** — `main/app_main.c`L81
- **bcd_to_dec()** — `components/security/security.c`L372
- **cellular_call_alert()** — `components/security/security.c`L298
- **cellular_deinit()** — `components/security/security.c`L257
- **cellular_get_state()** — `components/security/security.c`L267
- **cellular_init()** — `components/security/security.c`L187
- **cellular_process_incoming()** — `components/security/security.c`L323
- **cellular_send_sms()** — `components/security/security.c`L272
- **dec_to_bcd()** — `components/security/security.c`L377
- **hw_watchdog_deinit()** — `components/security/security.c`L154
- **hw_watchdog_feed()** — `components/security/security.c`L161
- **hw_watchdog_init()** — `components/security/security.c`L117
- **rtc_battery_backup_deinit()** — `components/security/security.c`L414
- **rtc_battery_backup_get_time()** — `components/security/security.c`L423
- **rtc_battery_backup_init()** — `components/security/security.c`L382
- **rtc_battery_backup_set_time()** — `components/security/security.c`L467
- **tamper_switch_deinit()** — `components/security/security.c`L75
- **tamper_switch_get_event()** — `components/security/security.c`L106
- **tamper_switch_init()** — `components/security/security.c`L29
- **tamper_switch_is_triggered()** — `components/security/security.c`L82

### Otros símbolos

- **cellular_state_t** — `components/security/security.h`L44
- **esp_err_t**
- **security.c** — `components/security/security.c`L1

## Conexiones con otras comunidades

### → Alarm Arm/Disarm (comunidad 1)

- **app_main()** calls **log_buffer_get_event_counter()** `L230`

### → Comm Protocols Core (comunidad 2)

- **tamper_switch_get_event()** references **tamper_event_t** `L106`
- **app_main()** calls **core1_task_init()** `L200`
- **app_main()** calls **core0_task_init()** `L203`
- **security.c** imports **security.h** `L6`
- **security.c** imports **nvs_flash** `L15`

### → RF/Wiegand Protocols (comunidad 3)

- **app_main()** calls **nvs_config_init()** `L115`
- **security.c** imports **esp_log** `L8`
- **security.c** imports **esp_timer** `L14`

### → Zone Config (comunidad 4)

- **security.c** imports **nvs** `L16`

### → Expansor 74HC595 (comunidad 5)

- **security.c** imports **i2c** `L11`
- **security.c** imports **freertos** `L12`
- **security.c** imports **task** `L13`

### → Expansor 74HC165 (comunidad 6)

- **security.c** imports **gpio** `L9`

### → RTC Driver (comunidad 7)

- **security.c** imports **time** `L18`

### → Ethernet Driver (comunidad 8)

- **app_main()** calls **web_config_start_ap()** `L209`

### → Expansor MCP23S17 (comunidad 9)

- **app_main()** calls **expansor_spi_init()** `L135`

### → RS485 Modbus (comunidad 13)

- **security.c** imports **config_master.h** `L7`
- **security.c** imports **uart** `L10`

### → Zone Bypass Manager (comunidad 16)

- **security.c** imports **string** `L17`

### → Config Backup/Log (comunidad 17)

- **app_main()** calls **log_buffer_init()** `L116`

## Regresar al índice

[Volver al índice](./index.md)