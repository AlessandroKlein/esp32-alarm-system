# RTC DS1302

Comunidad **22**: RTC DS1302

Nodos: 14

## Nodos

### Funciones / símbolos llamables

- **bcd2dec()** — `components/rtc_driver/rtc_ds1302.c`L82
- **dec2bcd()** — `components/rtc_driver/rtc_ds1302.c`L83
- **ds1302_read_byte()** — `components/rtc_driver/rtc_ds1302.c`L41
- **ds1302_read_reg()** — `components/rtc_driver/rtc_ds1302.c`L70
- **ds1302_write_byte()** — `components/rtc_driver/rtc_ds1302.c`L30
- **ds1302_write_reg()** — `components/rtc_driver/rtc_ds1302.c`L58
- **rtc_ds1302_get_temp()** — `components/rtc_driver/rtc_ds1302.c`L178
- **rtc_ds1302_get_time()** — `components/rtc_driver/rtc_ds1302.c`L120
- **rtc_ds1302_init()** — `components/rtc_driver/rtc_ds1302.c`L85
- **rtc_ds1302_is_running()** — `components/rtc_driver/rtc_ds1302.c`L184
- **rtc_ds1302_lost_power()** — `components/rtc_driver/rtc_ds1302.c`L190
- **rtc_ds1302_set_time()** — `components/rtc_driver/rtc_ds1302.c`L152

### Otros símbolos

- **esp_err_t**
- **rtc_ds1302.c** — `components/rtc_driver/rtc_ds1302.c`L1

## Conexiones con otras comunidades

### → RF/Wiegand Protocols (comunidad 3)

- **rtc_ds1302.c** imports **esp_log** `L7`

### → Expansor 74HC165 (comunidad 6)

- **rtc_ds1302.c** imports **gpio** `L8`

### → RTC Driver (comunidad 7)

- **rtc_ds1302.c** imports **rtc_abstraction.h** `L6`
- **rtc_ds1302.c** imports **time** `L9`

## Regresar al índice

[Volver al índice](./index.md)