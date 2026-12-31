# Expansor 74HC595

Comunidad **5**: Expansor 74HC595

Nodos: 49

## Nodos

### Funciones / símbolos llamables

- **expansor_74hc595_deinit_all()** — `components/expansor_spi/expansor_74hc595.c`L147
- **expansor_74hc595_get_info()** — `components/expansor_spi/expansor_74hc595.c`L116
- **expansor_74hc595_init()** — `components/expansor_spi/expansor_74hc595.c`L44
- **expansor_74hc595_set_enabled()** — `components/expansor_spi/expansor_74hc595.c`L129
- **expansor_74hc595_set_spi_handle()** — `components/expansor_spi/expansor_74hc595.c`L141
- **expansor_74hc595_write()** — `components/expansor_spi/expansor_74hc595.c`L87
- **expansor_74lvc138a_deinit_all()** — `components/expansor_spi/expansor_74lvc138a.c`L161
- **expansor_74lvc138a_get_info()** — `components/expansor_spi/expansor_74lvc138a.c`L130
- **expansor_74lvc138a_init()** — `components/expansor_spi/expansor_74lvc138a.c`L44
- **expansor_74lvc138a_select_output()** — `components/expansor_spi/expansor_74lvc138a.c`L97
- **expansor_74lvc138a_set_enabled()** — `components/expansor_spi/expansor_74lvc138a.c`L143
- **expansor_74lvc138a_set_spi_handle()** — `components/expansor_spi/expansor_74lvc138a.c`L155
- **expansor_pcf8575_deinit_all()** — `components/expansor_spi/expansor_pcf8575.c`L228
- **expansor_pcf8575_get_info()** — `components/expansor_spi/expansor_pcf8575.c`L204
- **expansor_pcf8575_init()** — `components/expansor_spi/expansor_pcf8575.c`L76
- **expansor_pcf8575_read_gpio()** — `components/expansor_spi/expansor_pcf8575.c`L140
- **expansor_pcf8575_set_direction()** — `components/expansor_spi/expansor_pcf8575.c`L184
- **expansor_pcf8575_set_enabled()** — `components/expansor_spi/expansor_pcf8575.c`L217
- **expansor_pcf8575_write_gpio()** — `components/expansor_spi/expansor_pcf8575.c`L163
- **expansor_sc16is750_deinit_all()** — `components/expansor_spi/expansor_sc16is750.c`L211
- **expansor_sc16is750_get_info()** — `components/expansor_spi/expansor_sc16is750.c`L188
- **expansor_sc16is750_init()** — `components/expansor_spi/expansor_sc16is750.c`L83
- **expansor_sc16is750_read_reg()** — `components/expansor_spi/expansor_sc16is750.c`L148
- **expansor_sc16is750_set_enabled()** — `components/expansor_spi/expansor_sc16is750.c`L200
- **expansor_sc16is750_uart_read()** — `components/expansor_spi/expansor_sc16is750.c`L171
- **expansor_sc16is750_uart_write()** — `components/expansor_spi/expansor_sc16is750.c`L161
- **expansor_sc16is750_write_reg()** — `components/expansor_spi/expansor_sc16is750.c`L135
- **hc595_spi_write()** — `components/expansor_spi/expansor_74hc595.c`L26
- **lvc138a_spi_write()** — `components/expansor_spi/expansor_74lvc138a.c`L26
- **pcf8575_read16()** — `components/expansor_spi/expansor_pcf8575.c`L50
- **pcf8575_write16()** — `components/expansor_spi/expansor_pcf8575.c`L25
- **sc16is750_read_reg_i2c()** — `components/expansor_spi/expansor_sc16is750.c`L64
- **sc16is750_write_reg_i2c()** — `components/expansor_spi/expansor_sc16is750.c`L48

### Otros símbolos

- **esp_err_t**
- **esp_err_t**
- **esp_err_t**
- **esp_err_t**
- **expansor_74hc595.c** — `components/expansor_spi/expansor_74hc595.c`L1
- **expansor_74lvc138a.c** — `components/expansor_spi/expansor_74lvc138a.c`L1
- **expansor_pcf8575.c** — `components/expansor_spi/expansor_pcf8575.c`L1
- **expansor_pcf8575.h** — `components/expansor_spi/expansor_pcf8575.h`L1
- **expansor_sc16is750.c** — `components/expansor_spi/expansor_sc16is750.c`L1
- **freertos**
- **health_monitor.h** — `components/alarm_core/health_monitor.h`L1
- **i2c**
- **pcf8575_info_t** — `components/expansor_spi/expansor_pcf8575.h`L20
- **spi_device_handle_t**
- **spi_device_handle_t**
- **task**

## Conexiones con otras comunidades

### → Comm Protocols Core (comunidad 2)

- **expansor_74hc595_get_info()** references **hc595_info_t** `L116`
- **expansor_74lvc138a_get_info()** references **lvc138a_info_t** `L130`
- **expansor_sc16is750_get_info()** references **sc16is750_info_t** `L188`
- **health_monitor.h** imports **stdbool** `L10`
- **health_monitor.h** imports **esp_err** `L7`
- **expansor_pcf8575.h** imports **stdbool** `L10`
- **expansor_pcf8575.h** imports **stdint** `L9`
- **expansor_pcf8575.h** imports **esp_err** `L8`

### → RF/Wiegand Protocols (comunidad 3)

- **expansor_74hc595.c** imports **esp_log** `L7`
- **expansor_74lvc138a.c** imports **esp_log** `L7`
- **expansor_pcf8575.c** imports **esp_log** `L7`
- **expansor_sc16is750.c** imports **esp_log** `L7`

### → Expansor 74HC165 (comunidad 6)

- **expansor_74hc595.c** imports **gpio** `L9`
- **expansor_74hc595.c** imports **spi_master** `L8`
- **expansor_74lvc138a.c** imports **gpio** `L9`
- **expansor_74lvc138a.c** imports **spi_master** `L8`
- **expansor_sc16is750.c** imports **gpio** `L10`
- **expansor_sc16is750.c** imports **spi_master** `L9`

### → Zone Bypass Manager (comunidad 16)

- **expansor_74hc595.c** imports **string** `L12`
- **expansor_74lvc138a.c** imports **string** `L12`
- **expansor_pcf8575.c** imports **string** `L11`
- **expansor_sc16is750.c** imports **string** `L13`

## Regresar al índice

[Volver al índice](./index.md)