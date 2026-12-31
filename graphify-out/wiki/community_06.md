# Expansor 74HC165

Comunidad **6**: Expansor 74HC165

Nodos: 48

## Nodos

### Funciones / símbolos llamables

- **bcd2dec()** — `components/rtc_driver/rtc_ds3234.c`L35
- **dec2bcd()** — `components/rtc_driver/rtc_ds3234.c`L36
- **ds3234_read_reg()** — `components/rtc_driver/rtc_ds3234.c`L38
- **ds3234_read_regs()** — `components/rtc_driver/rtc_ds3234.c`L68
- **ds3234_write_reg()** — `components/rtc_driver/rtc_ds3234.c`L55
- **expansor_74hc165_deinit_all()** — `components/expansor_spi/expansor_74hc165.c`L158
- **expansor_74hc165_get_info()** — `components/expansor_spi/expansor_74hc165.c`L126
- **expansor_74hc165_init()** — `components/expansor_spi/expansor_74hc165.c`L50
- **expansor_74hc165_read()** — `components/expansor_spi/expansor_74hc165.c`L95
- **expansor_74hc165_set_enabled()** — `components/expansor_spi/expansor_74hc165.c`L139
- **expansor_74hc165_set_spi_handle()** — `components/expansor_spi/expansor_74hc165.c`L151
- **expansor_max31855_init_spi()** — `components/expansor_spi/expansor_max31855.c`L18
- **expansor_max31855_read_temp_spi()** — `components/expansor_spi/expansor_max31855.c`L43
- **expansor_max31865_init_spi()** — `components/expansor_spi/expansor_max31855.c`L85
- **expansor_max31865_read_temp_spi()** — `components/expansor_spi/expansor_max31855.c`L142
- **expansor_mcp3008_init_spi()** — `components/expansor_spi/expansor_mcp3008.c`L26
- **expansor_mcp3008_raw_to_voltage()** — `components/expansor_spi/expansor_mcp3008.c`L163
- **expansor_mcp3008_raw_to_voltage_pct()** — `components/expansor_spi/expansor_mcp3008.c`L173
- **expansor_mcp3008_read_all_channels_spi()** — `components/expansor_spi/expansor_mcp3008.c`L141
- **expansor_mcp3008_read_channel_spi()** — `components/expansor_spi/expansor_mcp3008.c`L76
- **expansor_mcp3208_init_spi()** — `components/expansor_spi/expansor_mcp3008.c`L51
- **expansor_mcp3208_raw_to_voltage()** — `components/expansor_spi/expansor_mcp3008.c`L168
- **expansor_mcp3208_raw_to_voltage_pct()** — `components/expansor_spi/expansor_mcp3008.c`L178
- **expansor_mcp3208_read_all_channels_spi()** — `components/expansor_spi/expansor_mcp3008.c`L152
- **expansor_mcp3208_read_channel_spi()** — `components/expansor_spi/expansor_mcp3008.c`L108
- **hc165_spi_read()** — `components/expansor_spi/expansor_74hc165.c`L27
- **max31865_read_reg()** — `components/expansor_spi/expansor_max31855.c`L125
- **max31865_write_reg()** — `components/expansor_spi/expansor_max31855.c`L111
- **rtc_ds3234_get_temp()** — `components/rtc_driver/rtc_ds3234.c`L208
- **rtc_ds3234_get_time()** — `components/rtc_driver/rtc_ds3234.c`L152
- **rtc_ds3234_init()** — `components/rtc_driver/rtc_ds3234.c`L99
- **rtc_ds3234_is_running()** — `components/rtc_driver/rtc_ds3234.c`L225
- **rtc_ds3234_lost_power()** — `components/rtc_driver/rtc_ds3234.c`L234
- **rtc_ds3234_set_time()** — `components/rtc_driver/rtc_ds3234.c`L172

### Otros símbolos

- **esp_err_t**
- **esp_err_t**
- **esp_err_t**
- **esp_err_t**
- **expansor_74hc165.c** — `components/expansor_spi/expansor_74hc165.c`L1
- **expansor_max31855.c** — `components/expansor_spi/expansor_max31855.c`L1
- **expansor_mcp3008.c** — `components/expansor_spi/expansor_mcp3008.c`L1
- **expansor_spi.h** — `components/expansor_spi/expansor_spi.h`L1
- **gpio**
- **rtc_ds3234.c** — `components/rtc_driver/rtc_ds3234.c`L1
- **spi_device_handle_t**
- **spi_device_handle_t**
- **spi_device_handle_t**
- **spi_master**

## Conexiones con otras comunidades

### → Comm Protocols Core (comunidad 2)

- **expansor_74hc165_get_info()** references **hc165_info_t** `L126`
- **expansor_spi.h** imports **stdbool** `L15`
- **expansor_spi.h** imports **esp_err** `L12`
- **expansor_74hc165.c** imports **expansor_74hc165.h** `L6`

### → RF/Wiegand Protocols (comunidad 3)

- **expansor_74hc165.c** imports **esp_log** `L7`
- **expansor_max31855.c** imports **esp_log** `L7`
- **expansor_mcp3008.c** imports **esp_log** `L7`
- **rtc_ds3234.c** imports **esp_log** `L7`

### → Expansor 74HC595 (comunidad 5)

- **expansor_74hc165.c** imports **freertos** `L10`
- **expansor_74hc165.c** imports **task** `L11`

### → RTC Driver (comunidad 7)

- **rtc_ds3234.c** imports **rtc_abstraction.h** `L6`
- **rtc_ds3234.c** imports **time** `L10`

### → Expansor MCP23S17 (comunidad 9)

- **expansor_spi.h** contains **expansor_info_t** `L21`

### → Zone Bypass Manager (comunidad 16)

- **expansor_74hc165.c** imports **string** `L12`
- **expansor_max31855.c** imports **string** `L10`
- **expansor_mcp3008.c** imports **string** `L10`

## Regresar al índice

[Volver al índice](./index.md)