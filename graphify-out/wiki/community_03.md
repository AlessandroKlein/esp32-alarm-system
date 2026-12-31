# RF/Wiegand Protocols

Comunidad **3**: RF/Wiegand Protocols

Nodos: 60

## Nodos

### Funciones / símbolos llamables

- **config_manager_backup_now()** — `components/storage/config_manager.c`L42
- **config_manager_cleanup_old_backups()** — `components/storage/config_manager.c`L157
- **config_manager_init()** — `components/storage/config_manager.c`L30
- **config_manager_list_backups()** — `components/storage/config_manager.c`L384
- **config_manager_restore_from_file()** — `components/storage/config_manager.c`L229
- **config_manager_restore_latest()** — `components/storage/config_manager.c`L200
- **crc16_calculate()** — `components/alarm_core/alarm_state_machine.c`L664
- **nvs_config_init()** — `components/storage/nvs_config.c`L28
- **nvs_delete_rf_remote()** — `components/storage/nvs_config.c`L323
- **nvs_delete_user()** — `components/storage/nvs_config.c`L259
- **nvs_delete_wiegand_card()** — `components/storage/nvs_config.c`L387
- **nvs_factory_reset()** — `components/storage/nvs_config.c`L442
- **nvs_load_alarm_state()** — `components/storage/nvs_config.c`L107
- **nvs_load_alarm_state_persist()** — `components/storage/nvs_config.c`L53
- **nvs_load_bypass_bitmap()** — `components/storage/nvs_config.c`L201
- **nvs_load_event_counter()** — `components/storage/nvs_config.c`L136
- **nvs_load_failed_attempts()** — `components/storage/nvs_config.c`L166
- **nvs_load_rf_remote()** — `components/storage/nvs_config.c`L304
- **nvs_load_system_config()** — `components/storage/nvs_config.c`L427
- **nvs_load_user()** — `components/storage/nvs_config.c`L240
- **nvs_load_wiegand_card()** — `components/storage/nvs_config.c`L368
- **nvs_save_alarm_state_persist()** — `components/storage/nvs_config.c`L35
- **nvs_save_alarm_state_simple()** — `components/storage/nvs_config.c`L89
- **nvs_save_bypass_bitmap()** — `components/storage/nvs_config.c`L180
- **nvs_save_event_counter()** — `components/storage/nvs_config.c`L120
- **nvs_save_rf_remote()** — `components/storage/nvs_config.c`L282
- **nvs_save_system_config()** — `components/storage/nvs_config.c`L410
- **nvs_save_user()** — `components/storage/nvs_config.c`L218
- **nvs_save_wiegand_card()** — `components/storage/nvs_config.c`L346
- **rf_learn_remote()** — `components/comm_protocols/rf_433.c`L664
- **test_nvs_persistence()** — `test/integration/integration_test.c`L369
- **test_wiegand_card_access()** — `test/integration/integration_test.c`L272
- **wiegand_d0_isr()** — `components/comm_protocols/wiegand.c`L97
- **wiegand_d1_isr()** — `components/comm_protocols/wiegand.c`L116
- **wiegand_deinit()** — `components/comm_protocols/wiegand.c`L488
- **wiegand_enroll_card()** — `components/comm_protocols/wiegand.c`L455
- **wiegand_get_card_data()** — `components/comm_protocols/wiegand.c`L478
- **wiegand_init()** — `components/comm_protocols/wiegand.c`L135
- **wiegand_parse_bits()** — `components/comm_protocols/wiegand.c`L506
- **wiegand_process_card()** — `components/comm_protocols/wiegand.c`L190
- **wiegand_process_keypad()** — `components/comm_protocols/wiegand.c`L418
- **wiegand_task()** — `components/comm_protocols/wiegand.c`L171
- **wiegand_verify_parity()** — `components/comm_protocols/wiegand.c`L385

### Otros símbolos

- **cJSON**
- **config_manager.c** — `components/storage/config_manager.c`L1
- **dirent**
- **esp_err_t**
- **esp_err_t**
- **esp_err_t**
- **esp_log**
- **esp_timer**
- **nvs_config.c** — `components/storage/nvs_config.c`L1
- **nvs_config.h** — `components/storage/nvs_config.h`L1
- **system_config_t** — `components/storage/nvs_config.h`L69
- **types**
- **user_config_t** — `components/storage/nvs_config.h`L21
- **wiegand.c** — `components/comm_protocols/wiegand.c`L1
- **wiegand_card_config_t** — `components/storage/nvs_config.h`L54
- **wiegand_card_data_t** — `components/comm_protocols/wiegand.h`L15
- **wiegand_format_t**

## Conexiones con otras comunidades

### → Alarm State Machine (comunidad 0)

- **nvs_load_alarm_state()** references **alarm_state_t** `L107`
- **nvs_load_alarm_state_persist()** references **alarm_state_persist_t** `L53`
- **nvs_save_alarm_state_persist()** references **alarm_state_persist_t** `L35`
- **nvs_save_alarm_state_simple()** references **alarm_state_t** `L89`
- **nvs_config.h** imports **alarm_types.h** `L7`
- **wiegand.c** imports **alarm_types.h** `L7`
- **config_manager.c** imports **alarm_state_machine.h** `L10`
- **nvs_config.c** imports **alarm_state_machine.h** `L8`

### → Alarm Arm/Disarm (comunidad 1)

- **rf_learn_remote()** calls **log_buffer_get_event_counter()** `L702`
- **wiegand_process_card()** calls **log_buffer_get_event_counter()** `L329`
- **wiegand_process_card()** calls **alarm_disarm()** `L344`
- **wiegand_process_keypad()** calls **log_buffer_get_event_counter()** `L445`
- **nvs_config.c** contains **nvs_save_failed_attempts()** `L150`

### → Comm Protocols Core (comunidad 2)

- **nvs_config.h** imports **stdbool** `L10`
- **nvs_config.h** imports **stdint** `L9`
- **nvs_config.h** imports **esp_err** `L8`
- **wiegand.c** imports **wiegand.h** `L6`
- **wiegand.c** imports **log_buffer.h** `L9`
- **config_manager.c** imports **config_manager.h** `L6`
- **config_manager.c** imports **log_buffer.h** `L9`
- **config_manager.c** imports **zone_config.h** `L8`

### → Zone Config (comunidad 4)

- **config_manager_backup_now()** calls **zone_config_export_json()** `L73`
- **config_manager_restore_from_file()** calls **zone_config_import_json()** `L292`
- **nvs_config.c** imports **nvs** `L11`

### → Expansor 74HC595 (comunidad 5)

- **wiegand.c** imports **freertos** `L12`
- **wiegand.c** imports **task** `L13`

### → Expansor 74HC165 (comunidad 6)

- **wiegand.c** imports **gpio** `L11`

### → RTC Driver (comunidad 7)

- **wiegand.c** imports **rtc_abstraction.h** `L18`
- **config_manager.c** imports **time** `L19`
- **config_manager.c** imports **rtc_abstraction.h** `L20`

### → Health Monitor (comunidad 10)

- **nvs_load_rf_remote()** references **rf_remote_config_t** `L304`
- **nvs_save_rf_remote()** references **rf_remote_config_t** `L282`
- **nvs_config.h** contains **rf_remote_config_t** `L38`
- **wiegand.c** imports **esp_task_wdt** `L17`
- **wiegand.c** imports **queue** `L14`

### → RS485 Modbus (comunidad 13)

- **wiegand.c** imports **config_master.h** `L15`
- **config_manager.c** imports **config_master.h** `L13`
- **nvs_config.c** imports **config_master.h** `L12`

### → Zone Bypass Manager (comunidad 16)

- **wiegand.c** imports **string** `L19`
- **config_manager.c** imports **string** `L15`
- **nvs_config.c** imports **string** `L13`

### → Config Backup/Log (comunidad 17)

- **config_manager.c** imports **stat** `L16`
- **config_manager.c** contains **config_manager_periodic_backup()** `L413`

### → Board Config/CAN (comunidad 18)

- **config_manager.c** imports **board_config.h** `L14`

## Regresar al índice

[Volver al índice](./index.md)