# Health Monitor

Comunidad **10**: Health Monitor

Nodos: 41

## Nodos

### Funciones / símbolos llamables

- **health_monitor_check_all()** — `components/alarm_core/health_monitor.c`L157
- **health_monitor_feed_watchdog()** — `components/alarm_core/health_monitor.c`L152
- **health_monitor_get_current_free_heap()** — `components/alarm_core/health_monitor.c`L210
- **health_monitor_get_min_free_heap()** — `components/alarm_core/health_monitor.c`L205
- **health_monitor_init()** — `components/alarm_core/health_monitor.c`L41
- **health_monitor_is_healthy()** — `components/alarm_core/health_monitor.c`L190
- **health_monitor_print_task_list()** — `components/alarm_core/health_monitor.c`L163
- **health_monitor_register_task()** — `components/alarm_core/health_monitor.c`L65
- **health_monitor_task()** — `components/alarm_core/health_monitor.c`L81
- **keeloq_decrypt()** — `components/comm_protocols/rf_433.c`L575
- **rf_433_deinit()** — `components/comm_protocols/rf_433.c`L742
- **rf_433_init()** — `components/comm_protocols/rf_433.c`L168
- **rf_configure_registers()** — `components/comm_protocols/rf_433.c`L350
- **rf_gdo0_isr()** — `components/comm_protocols/rf_433.c`L439
- **rf_process_packet()** — `components/comm_protocols/rf_433.c`L500
- **rf_read_fifo()** — `components/comm_protocols/rf_433.c`L428
- **rf_read_reg()** — `components/comm_protocols/rf_433.c`L404
- **rf_rx_task()** — `components/comm_protocols/rf_433.c`L451
- **rf_send_strobe()** — `components/comm_protocols/rf_433.c`L418
- **rf_simple_decode_pulse()** — `components/comm_protocols/rf_433.c`L307
- **rf_simple_gpio_isr()** — `components/comm_protocols/rf_433.c`L294
- **rf_simple_init()** — `components/comm_protocols/rf_433.c`L267
- **rf_simple_rx_task()** — `components/comm_protocols/rf_433.c`L337
- **rf_start_learn_mode()** — `components/comm_protocols/rf_433.c`L646
- **rf_stop_learn_mode()** — `components/comm_protocols/rf_433.c`L657
- **rf_transmit()** — `components/comm_protocols/rf_433.c`L719
- **rf_verify_aes()** — `components/comm_protocols/rf_433.c`L616
- **rf_verify_hcs301()** — `components/comm_protocols/rf_433.c`L609
- **rf_verify_keeloq()** — `components/comm_protocols/rf_433.c`L586
- **rf_write_reg()** — `components/comm_protocols/rf_433.c`L394
- **test_rf_remote_enroll_rolling_code()** — `test/integration/integration_test.c`L254

### Otros símbolos

- **TaskHandle_t**
- **aes**
- **esp_err_t**
- **esp_err_t**
- **esp_system**
- **esp_task_wdt**
- **health_monitor.c** — `components/alarm_core/health_monitor.c`L1
- **queue**
- **rf_433.c** — `components/comm_protocols/rf_433.c`L1
- **rf_remote_config_t** — `components/storage/nvs_config.h`L38

## Conexiones con otras comunidades

### → Alarm State Machine (comunidad 0)

- **health_monitor.c** imports **alarm_types.h** `L7`
- **rf_433.c** imports **alarm_types.h** `L7`

### → Alarm Arm/Disarm (comunidad 1)

- **health_monitor_task()** calls **log_buffer_get_event_counter()** `L100`
- **rf_process_packet()** calls **log_buffer_get_event_counter()** `L555`
- **rf_433.c** imports **stdlib** `L24`

### → Comm Protocols Core (comunidad 2)

- **health_monitor.c** imports **log_buffer.h** `L8`
- **rf_433.c** imports **rf_433.h** `L6`
- **rf_433.c** imports **log_buffer.h** `L9`

### → RF/Wiegand Protocols (comunidad 3)

- **rf_process_packet()** calls **rf_learn_remote()** `L510`
- **rf_process_packet()** calls **nvs_load_rf_remote()** `L517`
- **rf_process_packet()** calls **nvs_save_rf_remote()** `L545`
- **health_monitor.c** imports **esp_log** `L10`
- **rf_433.c** imports **esp_log** `L11`
- **rf_433.c** imports **esp_timer** `L14`
- **rf_433.c** imports **nvs_config.h** `L8`
- **rf_433.c** contains **rf_learn_remote()** `L664`

### → Zone Config (comunidad 4)

- **rf_433.c** imports **nvs** `L22`

### → Expansor 74HC595 (comunidad 5)

- **health_monitor.c** imports **health_monitor.h** `L6`
- **health_monitor.c** imports **freertos** `L13`
- **health_monitor.c** imports **task** `L14`
- **rf_433.c** imports **freertos** `L17`
- **rf_433.c** imports **task** `L18`

### → Expansor 74HC165 (comunidad 6)

- **rf_433.c** imports **gpio** `L16`
- **rf_433.c** imports **spi_master** `L15`

### → RTC Driver (comunidad 7)

- **health_monitor.c** imports **rtc_abstraction.h** `L9`
- **rf_433.c** imports **rtc_abstraction.h** `L10`

### → JWT Auth (comunidad 12)

- **rf_433.c** imports **esp_random** `L13`

### → RS485 Modbus (comunidad 13)

- **rf_433.c** imports **config_master.h** `L21`

### → Zone Bypass Manager (comunidad 16)

- **health_monitor.c** imports **string** `L16`
- **rf_433.c** imports **string** `L23`

## Regresar al índice

[Volver al índice](./index.md)