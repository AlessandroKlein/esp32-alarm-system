# RTC Driver

Comunidad **7**: RTC Driver

Nodos: 45

## Nodos

### Funciones / símbolos llamables

- **bcd2dec()** — `components/rtc_driver/rtc_ds1305.c`L40
- **bcd2dec()** — `components/rtc_driver/rtc_ds3231.c`L94
- **dec2bcd()** — `components/rtc_driver/rtc_ds1305.c`L41
- **dec2bcd()** — `components/rtc_driver/rtc_ds3231.c`L100
- **ds1305_read_reg()** — `components/rtc_driver/rtc_ds1305.c`L43
- **ds1305_write_reg()** — `components/rtc_driver/rtc_ds1305.c`L60
- **ds3231_read_reg()** — `components/rtc_driver/rtc_ds3231.c`L47
- **ds3231_read_regs()** — `components/rtc_driver/rtc_ds3231.c`L75
- **ds3231_write_reg()** — `components/rtc_driver/rtc_ds3231.c`L62
- **rtc_check_drift()** — `components/rtc_driver/rtc_abstraction.c`L259
- **rtc_driver_init()** — `components/rtc_driver/rtc_abstraction.c`L58
- **rtc_ds1305_get_temp()** — `components/rtc_driver/rtc_ds1305.c`L157
- **rtc_ds1305_get_time()** — `components/rtc_driver/rtc_ds1305.c`L113
- **rtc_ds1305_init()** — `components/rtc_driver/rtc_ds1305.c`L73
- **rtc_ds1305_is_running()** — `components/rtc_driver/rtc_ds1305.c`L163
- **rtc_ds1305_lost_power()** — `components/rtc_driver/rtc_ds1305.c`L170
- **rtc_ds1305_set_time()** — `components/rtc_driver/rtc_ds1305.c`L138
- **rtc_ds3231_get_temp()** — `components/rtc_driver/rtc_ds3231.c`L221
- **rtc_ds3231_get_time()** — `components/rtc_driver/rtc_ds3231.c`L158
- **rtc_ds3231_init()** — `components/rtc_driver/rtc_ds3231.c`L105
- **rtc_ds3231_is_running()** — `components/rtc_driver/rtc_ds3231.c`L239
- **rtc_ds3231_lost_power()** — `components/rtc_driver/rtc_ds3231.c`L248
- **rtc_ds3231_set_time()** — `components/rtc_driver/rtc_ds3231.c`L190
- **rtc_enable_32khz_output()** — `components/rtc_driver/rtc_abstraction.c`L277
- **rtc_get_temp()** — `components/rtc_driver/rtc_abstraction.c`L164
- **rtc_get_time()** — `components/rtc_driver/rtc_abstraction.c`L141
- **rtc_get_unix_time()** — `components/rtc_driver/rtc_abstraction.c`L190
- **rtc_is_running()** — `components/rtc_driver/rtc_abstraction.c`L173
- **rtc_lost_power()** — `components/rtc_driver/rtc_abstraction.c`L181
- **rtc_set_time()** — `components/rtc_driver/rtc_abstraction.c`L153
- **rtc_set_unix_time()** — `components/rtc_driver/rtc_abstraction.c`L203
- **rtc_sync_ntp()** — `components/rtc_driver/rtc_abstraction.c`L211
- **sntp_sync_callback()** — `components/rtc_driver/rtc_abstraction.c`L253
- **test_rtc_timekeeping()** — `test/integration/integration_test.c`L337
- **tm** — `components/rtc_driver/rtc_abstraction.h`L27

### Otros símbolos

- **esp_err_t**
- **esp_err_t**
- **esp_err_t**
- **rtc_abstraction.c** — `components/rtc_driver/rtc_abstraction.c`L1
- **rtc_abstraction.h** — `components/rtc_driver/rtc_abstraction.h`L1
- **rtc_driver_t** — `components/rtc_driver/rtc_abstraction.h`L17
- **rtc_ds1305.c** — `components/rtc_driver/rtc_ds1305.c`L1
- **rtc_ds3231.c** — `components/rtc_driver/rtc_ds3231.c`L1
- **sntp**
- **time**

## Conexiones con otras comunidades

### → Comm Protocols Core (comunidad 2)

- **rtc_abstraction.h** imports **stdbool** `L10`
- **rtc_abstraction.h** imports **esp_err** `L8`

### → RF/Wiegand Protocols (comunidad 3)

- **rtc_abstraction.c** imports **esp_log** `L7`
- **rtc_ds1305.c** imports **esp_log** `L7`
- **rtc_ds3231.c** imports **esp_log** `L7`

### → Expansor 74HC595 (comunidad 5)

- **rtc_abstraction.c** imports **i2c** `L8`
- **rtc_abstraction.c** imports **freertos** `L10`
- **rtc_abstraction.c** imports **task** `L11`
- **rtc_ds3231.c** imports **i2c** `L8`

### → Expansor 74HC165 (comunidad 6)

- **rtc_abstraction.c** imports **spi_master** `L9`
- **rtc_ds1305.c** imports **gpio** `L9`
- **rtc_ds1305.c** imports **spi_master** `L8`

### → RS485 Modbus (comunidad 13)

- **rtc_abstraction.c** imports **config_master.h** `L15`

### → Zone Bypass Manager (comunidad 16)

- **rtc_abstraction.c** imports **string** `L12`

## Regresar al índice

[Volver al índice](./index.md)