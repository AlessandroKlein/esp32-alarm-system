# Expansor MCP23S17

Comunidad **9**: Expansor MCP23S17

Nodos: 42

## Nodos

### Funciones / símbolos llamables

- **core1_sensor_poll_task()** — `main/app_main.c`L417
- **eol_adc_raw_to_voltage_pct()** — `components/sensor_interface/eol_adc.c`L96
- **expansor_add()** — `components/expansor_spi/expansor_spi.c`L161
- **expansor_max31855_read_temp()** — `components/expansor_spi/expansor_spi.c`L315
- **expansor_mcp23s17_init_spi()** — `components/expansor_spi/expansor_mcp23s17.c`L47
- **expansor_mcp23s17_read_gpio()** — `components/expansor_spi/expansor_spi.c`L217
- **expansor_mcp23s17_read_gpio_spi()** — `components/expansor_spi/expansor_mcp23s17.c`L119
- **expansor_mcp23s17_read_interrupt()** — `components/expansor_spi/expansor_mcp23s17.c`L175
- **expansor_mcp23s17_read_olat()** — `components/expansor_spi/expansor_mcp23s17.c`L193
- **expansor_mcp23s17_read_reg_spi()** — `components/expansor_spi/expansor_mcp23s17.c`L98
- **expansor_mcp23s17_set_direction()** — `components/expansor_spi/expansor_spi.c`L234
- **expansor_mcp23s17_set_direction_spi()** — `components/expansor_spi/expansor_mcp23s17.c`L141
- **expansor_mcp23s17_set_pullup()** — `components/expansor_spi/expansor_mcp23s17.c`L149
- **expansor_mcp23s17_setup_interrupts()** — `components/expansor_spi/expansor_mcp23s17.c`L156
- **expansor_mcp23s17_write_gpio()** — `components/expansor_spi/expansor_spi.c`L226
- **expansor_mcp23s17_write_gpio_spi()** — `components/expansor_spi/expansor_mcp23s17.c`L130
- **expansor_mcp23s17_write_reg_spi()** — `components/expansor_spi/expansor_mcp23s17.c`L79
- **expansor_mcp3008_read_channel()** — `components/expansor_spi/expansor_spi.c`L243
- **expansor_mcp3208_read_channel()** — `components/expansor_spi/expansor_spi.c`L281
- **expansor_poll_74hc165()** — `components/expansor_spi/expansor_spi.c`L498
- **expansor_poll_adc_channels()** — `components/expansor_spi/expansor_spi.c`L395
- **expansor_poll_ads1115()** — `components/expansor_spi/expansor_spi.c`L440
- **expansor_poll_gpio()** — `components/expansor_spi/expansor_spi.c`L421
- **expansor_poll_mcp23017()** — `components/expansor_spi/expansor_spi.c`L461
- **expansor_poll_pcf8575()** — `components/expansor_spi/expansor_spi.c`L480
- **expansor_poll_temperature()** — `components/expansor_spi/expansor_spi.c`L430
- **expansor_spi_auto_detect()** — `components/expansor_spi/expansor_spi.c`L134
- **expansor_spi_get_count()** — `components/expansor_spi/expansor_spi.c`L523
- **expansor_spi_get_info()** — `components/expansor_spi/expansor_spi.c`L528
- **expansor_spi_init()** — `components/expansor_spi/expansor_spi.c`L90
- **expansor_spi_poll_all()** — `components/expansor_spi/expansor_spi.c`L354
- **power_monitor_poll()** — `components/power_monitor/power_monitor.c`L83
- **setUp()** — `test/integration/integration_test.c`L36
- **siren_control_init()** — `components/power_monitor/siren_control.c`L60
- **zone_manager_find_by_expansor_channel()** — `components/sensor_interface/zone_manager.c`L330

### Otros símbolos

- **eol_adc.h** — `components/sensor_interface/eol_adc.h`L1
- **esp_err_t**
- **esp_err_t**
- **expansor_info_t** — `components/expansor_spi/expansor_spi.h`L21
- **expansor_mcp23s17.c** — `components/expansor_spi/expansor_mcp23s17.c`L1
- **expansor_spi.c** — `components/expansor_spi/expansor_spi.c`L1
- **spi_device_handle_t**

## Conexiones con otras comunidades

### → Alarm State Machine (comunidad 0)

- **eol_adc.h** imports **alarm_types.h** `L8`
- **expansor_spi.c** imports **zone_manager.h** `L8`

### → Alarm Arm/Disarm (comunidad 1)

- **expansor_poll_74hc165()** calls **zone_manager_process_adc_reading()** `L508`
- **expansor_poll_adc_channels()** calls **zone_manager_process_adc_reading()** `L415`
- **expansor_poll_ads1115()** calls **zone_manager_process_adc_reading()** `L454`
- **expansor_poll_mcp23017()** calls **zone_manager_process_adc_reading()** `L473`
- **expansor_poll_pcf8575()** calls **zone_manager_process_adc_reading()** `L491`
- **power_monitor_poll()** calls **log_buffer_get_event_counter()** `L112`
- **expansor_spi.c** contains **expansor_spi_deinit()** `L541`

### → Comm Protocols Core (comunidad 2)

- **eol_adc.h** imports **esp_err** `L7`
- **expansor_spi.c** imports **expansor_mcp23017.h** `L18`
- **expansor_spi.c** imports **expansor_74hc165.h** `L20`
- **expansor_spi.c** imports **expansor_74hc595.h** `L21`
- **expansor_spi.c** imports **expansor_74lvc138a.h** `L22`

### → RF/Wiegand Protocols (comunidad 3)

- **setUp()** calls **nvs_config_init()** `L39`
- **expansor_mcp23s17.c** imports **esp_log** `L7`
- **expansor_spi.c** imports **esp_log** `L9`

### → Expansor 74HC595 (comunidad 5)

- **expansor_poll_pcf8575()** calls **expansor_pcf8575_read_gpio()** `L483`
- **expansor_spi.c** imports **expansor_pcf8575.h** `L19`
- **expansor_spi.c** imports **i2c** `L12`
- **expansor_spi.c** imports **freertos** `L13`
- **expansor_spi.c** imports **task** `L14`

### → Expansor 74HC165 (comunidad 6)

- **expansor_poll_74hc165()** calls **expansor_74hc165_read()** `L501`
- **expansor_mcp23s17.c** imports **expansor_spi.h** `L6`
- **expansor_mcp23s17.c** imports **gpio** `L9`
- **expansor_mcp23s17.c** imports **spi_master** `L8`
- **expansor_spi.c** imports **expansor_spi.h** `L6`
- **expansor_spi.c** imports **gpio** `L11`
- **expansor_spi.c** imports **spi_master** `L10`

### → Health Monitor (comunidad 10)

- **expansor_spi.c** imports **queue** `L15`

### → RS485 Modbus (comunidad 13)

- **siren_control_init()** references **esp_err_t** `L60`
- **expansor_spi.c** imports **config_master.h** `L16`

### → Zone Bypass Manager (comunidad 16)

- **expansor_mcp23s17.c** imports **string** `L10`
- **expansor_spi.c** imports **string** `L23`

### → Config Backup/Log (comunidad 17)

- **setUp()** calls **log_buffer_init()** `L40`

### → ADC Config (comunidad 20)

- **expansor_poll_ads1115()** calls **expansor_ads1115_read_channel()** `L444`
- **expansor_spi.c** imports **expansor_ads1115.h** `L17`

### → Expansor MCP23017 (comunidad 21)

- **expansor_poll_mcp23017()** calls **expansor_mcp23017_read_gpio()** `L464`

## Regresar al índice

[Volver al índice](./index.md)