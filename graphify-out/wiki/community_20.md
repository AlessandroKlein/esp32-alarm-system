# ADC Config

Comunidad **20**: ADC Config

Nodos: 15

## Nodos

### Funciones / símbolos llamables

- **ads1115_read_conversion()** — `components/expansor_spi/expansor_ads1115.c`L65
- **ads1115_write_config()** — `components/expansor_spi/expansor_ads1115.c`L36
- **expansor_ads1115_deinit_all()** — `components/expansor_spi/expansor_ads1115.c`L262
- **expansor_ads1115_get_info()** — `components/expansor_spi/expansor_ads1115.c`L238
- **expansor_ads1115_init()** — `components/expansor_spi/expansor_ads1115.c`L94
- **expansor_ads1115_raw_to_mv()** — `components/expansor_spi/expansor_ads1115.c`L229
- **expansor_ads1115_read_channel()** — `components/expansor_spi/expansor_ads1115.c`L162
- **expansor_ads1115_read_voltage_mv()** — `components/expansor_spi/expansor_ads1115.c`L206
- **expansor_ads1115_set_enabled()** — `components/expansor_spi/expansor_ads1115.c`L251

### Otros símbolos

- **ads1115_channel_t** — `components/expansor_spi/expansor_ads1115.h`L74
- **ads1115_gain_t** — `components/expansor_spi/expansor_ads1115.h`L64
- **ads1115_info_t** — `components/expansor_spi/expansor_ads1115.h`L82
- **esp_err_t**
- **expansor_ads1115.c** — `components/expansor_spi/expansor_ads1115.c`L1
- **expansor_ads1115.h** — `components/expansor_spi/expansor_ads1115.h`L1

## Conexiones con otras comunidades

### → Comm Protocols Core (comunidad 2)

- **expansor_ads1115.h** imports **stdbool** `L10`
- **expansor_ads1115.h** imports **stdint** `L9`
- **expansor_ads1115.h** imports **esp_err** `L8`

### → RF/Wiegand Protocols (comunidad 3)

- **expansor_ads1115.c** imports **esp_log** `L7`

### → Expansor 74HC595 (comunidad 5)

- **expansor_ads1115.c** imports **i2c** `L8`
- **expansor_ads1115.c** imports **freertos** `L9`
- **expansor_ads1115.c** imports **task** `L10`

### → Zone Bypass Manager (comunidad 16)

- **expansor_ads1115.c** imports **string** `L11`

## Regresar al índice

[Volver al índice](./index.md)