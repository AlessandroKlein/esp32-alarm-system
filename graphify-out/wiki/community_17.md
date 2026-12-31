# Config Backup/Log

Comunidad **17**: Config Backup/Log

Nodos: 23

## Nodos

### Funciones / símbolos llamables

- **config_manager_periodic_backup()** — `components/storage/config_manager.c`L413
- **core0_storage_task()** — `main/app_main.c`L662
- **log_buffer_create_new_block()** — `components/storage/log_buffer.c`L224
- **log_buffer_export_json()** — `components/storage/log_buffer.c`L533
- **log_buffer_finalize_current_block()** — `components/storage/log_buffer.c`L420
- **log_buffer_find_current_block()** — `components/storage/log_buffer.c`L175
- **log_buffer_get_stats()** — `components/storage/log_buffer.c`L568
- **log_buffer_init()** — `components/storage/log_buffer.c`L73
- **log_buffer_load_index()** — `components/storage/log_buffer.c`L122
- **log_buffer_maintain()** — `components/storage/log_buffer.c`L449
- **log_buffer_query()** — `components/storage/log_buffer.c`L475
- **log_buffer_remove_block_from_index()** — `components/storage/log_buffer.c`L310
- **log_buffer_rotate_if_needed()** — `components/storage/log_buffer.c`L258
- **log_buffer_save_index()** — `components/storage/log_buffer.c`L154
- **log_buffer_write()** — `components/storage/log_buffer.c`L326
- **log_buffer_write_entry()** — `components/storage/log_buffer.c`L403
- **test_log_buffer_circular()** — `test/integration/integration_test.c`L388

### Otros símbolos

- **cJSON**
- **esp_err_t**
- **esp_spiffs**
- **log_buffer.c** — `components/storage/log_buffer.c`L1
- **log_query_t** — `components/storage/log_buffer.h`L18
- **stat**

## Conexiones con otras comunidades

### → Alarm State Machine (comunidad 0)

- **log_buffer_write_entry()** references **alarm_event_t** `L403`

### → Alarm Arm/Disarm (comunidad 1)

- **log_buffer.c** imports **semphr** `L10`
- **log_buffer.c** contains **log_buffer_get_event_counter()** `L528`

### → Comm Protocols Core (comunidad 2)

- **log_buffer_get_stats()** references **log_stats_t** `L568`
- **log_buffer.c** imports **log_buffer.h** `L6`

### → RF/Wiegand Protocols (comunidad 3)

- **log_buffer.c** imports **dirent** `L15`
- **log_buffer.c** imports **esp_log** `L7`

### → Expansor 74HC595 (comunidad 5)

- **log_buffer.c** imports **freertos** `L9`
- **log_buffer.c** imports **task** `L11`

### → Log Buffer/Forwarder (comunidad 11)

- **log_buffer_query()** references **log_entry_t** `L475`
- **log_buffer_write()** references **log_entry_t** `L326`

### → RS485 Modbus (comunidad 13)

- **log_buffer.c** imports **config_master.h** `L14`

### → Zone Bypass Manager (comunidad 16)

- **log_buffer.c** imports **string** `L12`

## Regresar al índice

[Volver al índice](./index.md)