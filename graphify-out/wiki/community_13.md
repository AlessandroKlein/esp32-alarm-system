# RS485 Modbus

Comunidad **13**: RS485 Modbus

Nodos: 28

## Nodos

### Funciones / símbolos llamables

- **handle_read_device_id()** — `components/comm_protocols/rs485_modbus.c`L358
- **handle_read_registers()** — `components/comm_protocols/rs485_modbus.c`L255
- **handle_write_multiple_registers()** — `components/comm_protocols/rs485_modbus.c`L314
- **handle_write_single_register()** — `components/comm_protocols/rs485_modbus.c`L291
- **modbus_crc16()** — `components/comm_protocols/rs485_modbus.c`L71
- **process_control_register()** — `components/comm_protocols/rs485_modbus.c`L393
- **process_modbus_frame()** — `components/comm_protocols/rs485_modbus.c`L218
- **rs485_deinit()** — `components/comm_protocols/rs485_modbus.c`L474
- **rs485_modbus_init()** — `components/comm_protocols/rs485_modbus.c`L83
- **rs485_modbus_poll()** — `components/comm_protocols/rs485_modbus.c`L157
- **rs485_send_custom_frame()** — `components/comm_protocols/rs485_modbus.c`L450
- **send_exception_response()** — `components/comm_protocols/rs485_modbus.c`L422
- **send_rs485_response()** — `components/comm_protocols/rs485_modbus.c`L436
- **siren_control_check_tamper()** — `components/power_monitor/siren_control.c`L210
- **siren_control_is_active()** — `components/power_monitor/siren_control.c`L205
- **siren_control_poll_tamper()** — `components/power_monitor/siren_control.c`L219
- **siren_control_set_timeout()** — `components/power_monitor/siren_control.c`L199
- **siren_control_start()** — `components/power_monitor/siren_control.c`L99
- **siren_control_stop()** — `components/power_monitor/siren_control.c`L133
- **siren_task()** — `components/power_monitor/siren_control.c`L152
- **test_siren_patterns()** — `test/integration/integration_test.c`L307

### Otros símbolos

- **config_master.h** — `include/config_master.h`L1
- **esp_err_t**
- **esp_err_t**
- **ledc**
- **rs485_modbus.c** — `components/comm_protocols/rs485_modbus.c`L1
- **siren_control.c** — `components/power_monitor/siren_control.c`L1
- **uart**

## Conexiones con otras comunidades

### → Alarm State Machine (comunidad 0)

- **rs485_modbus.c** imports **alarm_types.h** `L7`
- **rs485_modbus.c** imports **zone_manager.h** `L8`

### → Alarm Arm/Disarm (comunidad 1)

- **process_control_register()** calls **alarm_arm()** `L396`
- **rs485_modbus.c** contains **rs485_task()** `L162`

### → Comm Protocols Core (comunidad 2)

- **siren_control_start()** references **siren_pattern_t** `L99`
- **rs485_modbus.c** imports **siren_control.h** `L19`
- **rs485_modbus.c** imports **rs485_modbus.h** `L6`
- **rs485_modbus.c** imports **stdint** `L21`
- **rs485_modbus.c** imports **log_buffer.h** `L9`
- **siren_control.c** imports **siren_control.h** `L6`

### → RF/Wiegand Protocols (comunidad 3)

- **rs485_modbus.c** imports **esp_log** `L10`
- **siren_control.c** imports **esp_log** `L7`

### → Expansor 74HC595 (comunidad 5)

- **rs485_modbus.c** imports **freertos** `L13`
- **rs485_modbus.c** imports **task** `L14`
- **siren_control.c** imports **freertos** `L11`
- **siren_control.c** imports **task** `L12`

### → Expansor 74HC165 (comunidad 6)

- **rs485_modbus.c** imports **gpio** `L12`
- **siren_control.c** imports **gpio** `L9`
- **siren_control.c** imports **expansor_spi.h** `L10`

### → RTC Driver (comunidad 7)

- **rs485_modbus.c** imports **rtc_abstraction.h** `L17`

### → Expansor MCP23S17 (comunidad 9)

- **siren_control.c** contains **siren_control_init()** `L60`

### → Health Monitor (comunidad 10)

- **rs485_modbus.c** imports **esp_task_wdt** `L18`
- **rs485_modbus.c** imports **queue** `L15`

### → Zone Bypass Manager (comunidad 16)

- **rs485_modbus.c** imports **string** `L20`

## Regresar al índice

[Volver al índice](./index.md)