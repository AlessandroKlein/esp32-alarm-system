# Expansor MCP23017

Comunidad **21**: Expansor MCP23017

Nodos: 14

## Nodos

### Funciones / símbolos llamables

- **expansor_mcp23017_deinit_all()** — `components/expansor_spi/expansor_mcp23017.c`L271
- **expansor_mcp23017_get_info()** — `components/expansor_spi/expansor_mcp23017.c`L247
- **expansor_mcp23017_init()** — `components/expansor_spi/expansor_mcp23017.c`L96
- **expansor_mcp23017_read_gpio()** — `components/expansor_spi/expansor_mcp23017.c`L165
- **expansor_mcp23017_set_direction()** — `components/expansor_spi/expansor_mcp23017.c`L209
- **expansor_mcp23017_set_enabled()** — `components/expansor_spi/expansor_mcp23017.c`L260
- **expansor_mcp23017_set_pullup()** — `components/expansor_spi/expansor_mcp23017.c`L230
- **expansor_mcp23017_write_gpio()** — `components/expansor_spi/expansor_mcp23017.c`L188
- **mcp23017_read_reg()** — `components/expansor_spi/expansor_mcp23017.c`L50
- **mcp23017_read_reg16()** — `components/expansor_spi/expansor_mcp23017.c`L85
- **mcp23017_write_reg()** — `components/expansor_spi/expansor_mcp23017.c`L25
- **mcp23017_write_reg16()** — `components/expansor_spi/expansor_mcp23017.c`L77

### Otros símbolos

- **esp_err_t**
- **expansor_mcp23017.c** — `components/expansor_spi/expansor_mcp23017.c`L1

## Conexiones con otras comunidades

### → Comm Protocols Core (comunidad 2)

- **expansor_mcp23017_get_info()** references **mcp23017_info_t** `L247`
- **expansor_mcp23017.c** imports **expansor_mcp23017.h** `L6`

### → RF/Wiegand Protocols (comunidad 3)

- **expansor_mcp23017.c** imports **esp_log** `L7`

### → Expansor 74HC595 (comunidad 5)

- **expansor_mcp23017.c** imports **i2c** `L8`
- **expansor_mcp23017.c** imports **freertos** `L9`
- **expansor_mcp23017.c** imports **task** `L10`

### → Zone Bypass Manager (comunidad 16)

- **expansor_mcp23017.c** imports **string** `L11`

## Regresar al índice

[Volver al índice](./index.md)