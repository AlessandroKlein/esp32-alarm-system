# Ethernet Driver

Comunidad **8**: Ethernet Driver

Nodos: 44

## Nodos

### Funciones / símbolos llamables

- **api_config_get_access()** — `components/web_interface/web_config.c`L193
- **api_config_get_wifi()** — `components/web_interface/web_config.c`L112
- **api_config_get_zones()** — `components/web_interface/web_config.c`L71
- **api_config_post_wifi_ap()** — `components/web_interface/web_config.c`L134
- **api_config_post_wifi_sta()** — `components/web_interface/web_config.c`L186
- **api_serve_index()** — `components/web_interface/web_config.c`L214
- **api_serve_wifi_config()** — `components/web_interface/web_config.c`L222
- **core0_network_task()** — `main/app_main.c`L622
- **eth_config_gpio()** — `components/ethernet/ethernet.c`L42
- **eth_deinit()** — `components/ethernet/ethernet.c`L317
- **eth_get_chip_name()** — `components/ethernet/ethernet.c`L357
- **eth_init()** — `components/ethernet/ethernet.c`L258
- **eth_init_mac_native()** — `components/ethernet/ethernet.c`L63
- **eth_init_spi()** — `components/ethernet/ethernet.c`L179
- **eth_is_connected()** — `components/ethernet/ethernet.c`L345
- **eth_is_initialized()** — `components/ethernet/ethernet.c`L340
- **network_priority_loop()** — `main/app_main.c`L533
- **web_config_deinit()** — `components/web_interface/web_config.c`L261
- **web_config_get_access_mode()** — `components/web_interface/web_config.c`L270
- **web_config_get_ap_password()** — `components/web_interface/web_config.c`L328
- **web_config_get_ap_ssid()** — `components/web_interface/web_config.c`L323
- **web_config_get_wifi_mode()** — `components/web_interface/web_config.c`L281
- **web_config_init()** — `components/web_interface/web_config.c`L229
- **web_config_is_access_allowed()** — `components/web_interface/web_config.c`L292
- **web_config_start_ap()** — `components/web_interface/web_config.c`L301
- **web_config_stop_ap()** — `components/web_interface/web_config.c`L318

### Otros símbolos

- **esp_err_t**
- **esp_err_t**
- **esp_eth**
- **esp_eth_driver**
- **esp_eth_mac**
- **esp_eth_mac_esp**
- **esp_eth_mac_spi**
- **esp_eth_phy**
- **esp_event**
- **esp_netif**
- **ethernet.c** — `components/ethernet/ethernet.c`L1
- **gpio_int_type_t**
- **gpio_mode_t**
- **gpio_pullup_t**
- **httpd_req_t**
- **web_access_mode_t** — `components/web_interface/web_config.h`L16
- **web_config.c** — `components/web_interface/web_config.c`L1
- **wifi_mode_t**

## Conexiones con otras comunidades

### → Alarm State Machine (comunidad 0)

- **web_config.c** imports **alarm_state_machine.h** `L12`
- **web_config.c** imports **zone_manager.h** `L9`

### → Comm Protocols Core (comunidad 2)

- **network_priority_loop()** calls **wifi_sta_connect_from_nvs()** `L594`
- **ethernet.c** imports **ethernet.h** `L12`
- **web_config.c** imports **web_config.h** `L6`
- **web_config.c** imports **web_server.h** `L7`
- **web_config.c** imports **auth_jwt.h** `L8`
- **web_config.c** imports **cjson** `L17`
- **web_config.c** imports **esp_http_server** `L14`
- **web_config.c** imports **esp_wifi** `L15`

### → RF/Wiegand Protocols (comunidad 3)

- **api_config_post_wifi_ap()** calls **nvs_load_system_config()** `L160`
- **api_config_post_wifi_ap()** calls **crc16_calculate()** `L172`
- **api_config_post_wifi_ap()** calls **nvs_save_system_config()** `L173`
- **ethernet.c** imports **esp_log** `L14`
- **web_config.c** imports **esp_log** `L13`
- **web_config.c** imports **nvs_config.h** `L11`

### → Expansor 74HC595 (comunidad 5)

- **ethernet.c** imports **freertos** `L23`
- **ethernet.c** imports **task** `L24`

### → Expansor 74HC165 (comunidad 6)

- **ethernet.c** imports **gpio** `L21`
- **ethernet.c** imports **spi_master** `L22`

### → Log Buffer/Forwarder (comunidad 11)

- **core0_network_task()** calls **mqtt_ha_init()** `L637`
- **network_priority_loop()** calls **mqtt_ha_process()** `L614`

### → JWT Auth (comunidad 12)

- **web_config.c** imports **credential_security.h** `L10`

### → RS485 Modbus (comunidad 13)

- **ethernet.c** imports **config_master.h** `L13`
- **web_config.c** imports **config_master.h** `L18`

### → Zone Bypass Manager (comunidad 16)

- **web_config.c** imports **string** `L19`

## Regresar al índice

[Volver al índice](./index.md)