# RTC PCF2129

Comunidad **23**: RTC PCF2129

Nodos: 12

## Nodos

### Funciones / símbolos llamables

- **bcd2dec()** — `components/rtc_driver/rtc_pcf2129.c`L34
- **dec2bcd()** — `components/rtc_driver/rtc_pcf2129.c`L35
- **pcf2129_read_reg()** — `components/rtc_driver/rtc_pcf2129.c`L37
- **pcf2129_write_reg()** — `components/rtc_driver/rtc_pcf2129.c`L54
- **rtc_pcf2129_get_temp()** — `components/rtc_driver/rtc_pcf2129.c`L155
- **rtc_pcf2129_get_time()** — `components/rtc_driver/rtc_pcf2129.c`L111
- **rtc_pcf2129_init()** — `components/rtc_driver/rtc_pcf2129.c`L67
- **rtc_pcf2129_is_running()** — `components/rtc_driver/rtc_pcf2129.c`L168
- **rtc_pcf2129_lost_power()** — `components/rtc_driver/rtc_pcf2129.c`L175
- **rtc_pcf2129_set_time()** — `components/rtc_driver/rtc_pcf2129.c`L136

### Otros símbolos

- **esp_err_t**
- **rtc_pcf2129.c** — `components/rtc_driver/rtc_pcf2129.c`L1

## Conexiones con otras comunidades

### → RF/Wiegand Protocols (comunidad 3)

- **rtc_pcf2129.c** imports **esp_log** `L7`

### → Expansor 74HC165 (comunidad 6)

- **rtc_pcf2129.c** imports **gpio** `L9`
- **rtc_pcf2129.c** imports **spi_master** `L8`

### → RTC Driver (comunidad 7)

- **rtc_pcf2129.c** imports **rtc_abstraction.h** `L6`
- **rtc_pcf2129.c** imports **time** `L10`

## Regresar al índice

[Volver al índice](./index.md)