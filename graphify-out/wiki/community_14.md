# Power Monitor

Comunidad **14**: Power Monitor

Nodos: 26

## Nodos

### Funciones / símbolos llamables

- **eol_adc_init()** — `components/sensor_interface/eol_adc.c`L21
- **eol_adc_raw_to_mv()** — `components/sensor_interface/eol_adc.c`L103
- **eol_adc_read_ads1115()** — `components/sensor_interface/eol_adc.c`L70
- **eol_adc_read_averaged()** — `components/sensor_interface/eol_adc.c`L115
- **eol_adc_read_deol()** — `components/sensor_interface/eol_adc.c`L139
- **eol_adc_read_expansor_mcp3008()** — `components/sensor_interface/eol_adc.c`L51
- **eol_adc_read_expansor_mcp3208()** — `components/sensor_interface/eol_adc.c`L61
- **eol_calculate_deol_voltages()** — `components/sensor_interface/eol_adc.c`L155
- **eol_calculate_expected_voltage()** — `components/sensor_interface/eol_adc.c`L147
- **eol_calibrate_zone()** — `components/sensor_interface/eol_adc.c`L177
- **power_mains_isr()** — `components/power_monitor/power_monitor.c`L77
- **power_monitor_estimate_runtime_hours()** — `components/power_monitor/power_monitor.c`L197
- **power_monitor_get_battery_voltage()** — `components/power_monitor/power_monitor.c`L187
- **power_monitor_get_mains_voltage()** — `components/power_monitor/power_monitor.c`L192
- **power_monitor_init()** — `components/power_monitor/power_monitor.c`L41
- **power_monitor_is_mains_present()** — `components/power_monitor/power_monitor.c`L182
- **power_monitor_set_thresholds()** — `components/power_monitor/power_monitor.c`L212
- **test_power_monitor_events()** — `test/integration/integration_test.c`L291

### Otros símbolos

- **adc**
- **eol_adc.c** — `components/sensor_interface/eol_adc.c`L1
- **esp_adc_cal**
- **esp_err_t**
- **esp_err_t**
- **math**
- **power_monitor.c** — `components/power_monitor/power_monitor.c`L1
- **power_monitor.h** — `components/power_monitor/power_monitor.h`L1

## Conexiones con otras comunidades

### → Alarm State Machine (comunidad 0)

- **power_monitor.c** imports **alarm_state_machine.h** `L8`
- **power_monitor.c** imports **alarm_types.h** `L10`
- **eol_adc.c** imports **zone_manager.h** `L8`
- **eol_adc.c** contains **eol_check_hysteresis()** `L192`

### → Alarm Arm/Disarm (comunidad 1)

- **eol_calibrate_zone()** calls **zone_manager_get_config()** `L180`

### → Comm Protocols Core (comunidad 2)

- **power_monitor.h** imports **stdbool** `L8`
- **power_monitor.h** imports **esp_err** `L7`
- **power_monitor.c** imports **log_buffer.h** `L9`

### → RF/Wiegand Protocols (comunidad 3)

- **power_monitor.c** imports **esp_log** `L11`
- **eol_adc.c** imports **esp_log** `L9`

### → Expansor 74HC165 (comunidad 6)

- **power_monitor.c** imports **gpio** `L15`
- **power_monitor.c** imports **expansor_spi.h** `L7`
- **eol_adc.c** imports **expansor_spi.h** `L7`

### → RTC Driver (comunidad 7)

- **power_monitor.c** imports **rtc_abstraction.h** `L14`

### → Expansor MCP23S17 (comunidad 9)

- **eol_adc_read_expansor_mcp3008()** calls **expansor_mcp3008_read_channel()** `L57`
- **eol_adc_read_expansor_mcp3208()** calls **expansor_mcp3208_read_channel()** `L66`
- **power_monitor.c** contains **power_monitor_poll()** `L83`
- **eol_adc.c** imports **eol_adc.h** `L6`
- **eol_adc.c** contains **eol_adc_raw_to_voltage_pct()** `L96`

### → RS485 Modbus (comunidad 13)

- **power_monitor.c** imports **config_master.h** `L13`
- **eol_adc.c** imports **config_master.h** `L12`

## Regresar al índice

[Volver al índice](./index.md)