# Log Buffer/Forwarder

Comunidad **11**: Log Buffer/Forwarder

Nodos: 38

## Nodos

### Funciones / símbolos llamables

- **event_type_to_string()** — `components/storage/log_forwarder.c`L285
- **forward_to_mqtt()** — `components/storage/log_forwarder.c`L173
- **forward_to_syslog()** — `components/storage/log_forwarder.c`L198
- **get_device_id()** — `components/storage/log_forwarder.c`L327
- **get_device_id()** — `components/web_interface/mqtt_ha.c`L333
- **get_hostname()** — `components/storage/log_forwarder.c`L339
- **ha_publish_discovery()** — `components/web_interface/mqtt_ha.c`L270
- **log_forwarder_enqueue()** — `components/storage/log_forwarder.c`L100
- **log_forwarder_init()** — `components/storage/log_forwarder.c`L54
- **log_forwarder_set_syslog()** — `components/storage/log_forwarder.c`L79
- **log_forwarder_set_webhook()** — `components/storage/log_forwarder.c`L89
- **log_forwarder_task()** — `components/storage/log_forwarder.c`L119
- **mqtt_event_handler()** — `components/web_interface/mqtt_ha.c`L90
- **mqtt_ha_deinit()** — `components/web_interface/mqtt_ha.c`L346
- **mqtt_ha_init()** — `components/web_interface/mqtt_ha.c`L32
- **mqtt_ha_process()** — `components/web_interface/mqtt_ha.c`L182
- **mqtt_is_connected()** — `components/web_interface/mqtt_ha.c`L385
- **mqtt_publish_availability_impl()** — `components/web_interface/mqtt_ha.c`L192
- **mqtt_publish_event()** — `components/web_interface/mqtt_ha.c`L244
- **mqtt_publish_log_entry()** — `components/web_interface/mqtt_ha.c`L360
- **mqtt_publish_state_impl()** — `components/web_interface/mqtt_ha.c`L201
- **mqtt_publish_zone_state()** — `components/web_interface/mqtt_ha.c`L224
- **send_webhook_batch()** — `components/storage/log_forwarder.c`L239

### Otros símbolos

- **esp_err_t**
- **esp_err_t**
- **esp_event_base_t**
- **esp_http_client**
- **esp_mac**
- **event_type_t** — `components/alarm_core/alarm_types.h`L98
- **forward_item_t**
- **inttypes**
- **log_entry_t** — `components/alarm_core/alarm_types.h`L172
- **log_forwarder.c** — `components/storage/log_forwarder.c`L1
- **log_forwarder.h** — `components/storage/log_forwarder.h`L1
- **mqtt_client**
- **mqtt_ha.c** — `components/web_interface/mqtt_ha.c`L1
- **netdb**
- **sockets**

## Conexiones con otras comunidades

### → Alarm State Machine (comunidad 0)

- **mqtt_publish_event()** references **alarm_event_t** `L244`
- **mqtt_publish_zone_state()** references **zone_state_t** `L224`
- **log_forwarder.h** imports **alarm_types.h** `L8`
- **mqtt_ha.c** imports **alarm_state_machine.h** `L7`
- **mqtt_ha.c** imports **zone_manager.h** `L8`

### → Alarm Arm/Disarm (comunidad 1)

- **mqtt_event_handler()** calls **handle_mqtt_command()** `L136`
- **mqtt_publish_state_impl()** calls **alarm_get_state()** `L209`
- **mqtt_ha.c** contains **handle_mqtt_command()** `L148`

### → Comm Protocols Core (comunidad 2)

- **log_forwarder.h** imports **esp_err** `L7`
- **log_forwarder.c** imports **log_buffer.h** `L7`
- **log_forwarder.c** imports **cjson** `L14`
- **log_forwarder.c** imports **mqtt_ha.h** `L8`
- **mqtt_ha.c** imports **mqtt_ha.h** `L6`
- **mqtt_ha.c** imports **cjson** `L15`
- **mqtt_ha.c** imports **log_buffer.h** `L9`

### → RF/Wiegand Protocols (comunidad 3)

- **mqtt_ha_init()** calls **nvs_load_system_config()** `L39`
- **log_forwarder.c** imports **esp_log** `L9`
- **mqtt_ha.c** imports **esp_log** `L11`
- **mqtt_ha.c** imports **nvs_config.h** `L10`

### → Expansor 74HC595 (comunidad 5)

- **log_forwarder.c** imports **freertos** `L16`
- **log_forwarder.c** imports **task** `L17`

### → Ethernet Driver (comunidad 8)

- **mqtt_ha.c** imports **esp_event** `L12`

### → Health Monitor (comunidad 10)

- **log_forwarder.c** imports **queue** `L18`

### → RS485 Modbus (comunidad 13)

- **log_forwarder.c** imports **config_master.h** `L15`
- **mqtt_ha.c** imports **config_master.h** `L16`

### → Zone Bypass Manager (comunidad 16)

- **log_forwarder.c** imports **string** `L19`
- **mqtt_ha.c** imports **string** `L17`

## Regresar al índice

[Volver al índice](./index.md)