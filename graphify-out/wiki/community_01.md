# Alarm Arm/Disarm

Comunidad **1**: Alarm Arm/Disarm

Nodos: 70

## Nodos

### Funciones / símbolos llamables

- **alarm_arm()** — `components/alarm_core/alarm_state_machine.c`L241
- **alarm_cancel_all_timers()** — `components/alarm_core/alarm_state_machine.c`L574
- **alarm_disarm()** — `components/alarm_core/alarm_state_machine.c`L286
- **alarm_force_arm()** — `components/alarm_core/bypass_manager.c`L89
- **alarm_get_state()** — `components/alarm_core/alarm_state_machine.c`L236
- **alarm_siren_stop()** — `components/alarm_core/alarm_state_machine.c`L406
- **alarm_start_auto_rearm()** — `components/alarm_core/alarm_state_machine.c`L568
- **alarm_start_entry_delay()** — `components/alarm_core/alarm_state_machine.c`L532
- **alarm_start_exit_delay()** — `components/alarm_core/alarm_state_machine.c`L525
- **alarm_start_lockout()** — `components/alarm_core/alarm_state_machine.c`L546
- **alarm_start_siren_timeout()** — `components/alarm_core/alarm_state_machine.c`L539
- **alarm_state_machine_handle_config_change()** — `components/alarm_core/alarm_state_machine.c`L210
- **alarm_state_machine_init()** — `components/alarm_core/alarm_state_machine.c`L58
- **alarm_state_machine_tick()** — `components/alarm_core/alarm_state_machine.c`L124
- **alarm_trigger()** — `components/alarm_core/alarm_state_machine.c`L344
- **auto_rearm_callback()** — `components/alarm_core/alarm_state_machine.c`L501
- **can_bus_deinit()** — `components/comm_protocols/can_bus.c`L398
- **can_bus_init()** — `components/comm_protocols/can_bus.c`L45
- **can_bus_poll()** — `components/comm_protocols/can_bus.c`L138
- **can_bus_send_alarm_state()** — `components/comm_protocols/can_bus.c`L172
- **can_bus_send_heartbeat()** — `components/comm_protocols/can_bus.c`L192
- **can_bus_send_zone_config()** — `components/comm_protocols/can_bus.c`L212
- **can_bus_send_zone_state()** — `components/comm_protocols/can_bus.c`L154
- **can_rx_task()** — `components/comm_protocols/can_bus.c`L245
- **can_tx_task()** — `components/comm_protocols/can_bus.c`L369
- **check_all_zones_ready()** — `components/alarm_core/alarm_state_machine.c`L619
- **entry_delay_callback()** — `components/alarm_core/alarm_state_machine.c`L448
- **exit_delay_callback()** — `components/alarm_core/alarm_state_machine.c`L427
- **expansor_spi_deinit()** — `components/expansor_spi/expansor_spi.c`L541
- **handle_can_command()** — `components/comm_protocols/can_bus.c`L284
- **handle_can_firmware()** — `components/comm_protocols/can_bus.c`L362
- **handle_can_zone_config()** — `components/comm_protocols/can_bus.c`L336
- **handle_mqtt_command()** — `components/web_interface/mqtt_ha.c`L148
- **lockout_callback()** — `components/alarm_core/alarm_state_machine.c`L479
- **log_buffer_get_event_counter()** — `components/storage/log_buffer.c`L528
- **log_state_change()** — `components/alarm_core/alarm_state_machine.c`L607
- **nvs_save_failed_attempts()** — `components/storage/nvs_config.c`L150
- **process_can_message()** — `components/comm_protocols/can_bus.c`L262
- **rs485_task()** — `components/comm_protocols/rs485_modbus.c`L162
- **siren_timeout_callback()** — `components/alarm_core/alarm_state_machine.c`L456
- **tearDown()** — `test/integration/integration_test.c`L65
- **test_basic_arm_disarm_cycle()** — `test/integration/integration_test.c`L92
- **test_deol_5_states()** — `test/integration/integration_test.c`L212
- **test_eol_tamper_detection()** — `test/integration/integration_test.c`L155
- **test_eol_wire_cut_detection()** — `test/integration/integration_test.c`L189
- **transition_to_state()** — `components/alarm_core/alarm_state_machine.c`L584
- **zone_decode_eol_voltage()** — `components/sensor_interface/zone_manager.c`L208
- **zone_manager_get_all_states()** — `components/sensor_interface/zone_manager.c`L292
- **zone_manager_get_bypass_bitmap()** — `components/sensor_interface/zone_manager.c`L417
- **zone_manager_get_config()** — `components/sensor_interface/zone_manager.c`L68
- **zone_manager_get_enabled_count()** — `components/sensor_interface/zone_manager.c`L350
- **zone_manager_get_state()** — `components/sensor_interface/zone_manager.c`L143
- **zone_manager_process_adc_reading()** — `components/sensor_interface/zone_manager.c`L269
- **zone_manager_restore_bypass_bitmap()** — `components/sensor_interface/zone_manager.c`L396
- **zone_manager_set_enabled()** — `components/sensor_interface/zone_manager.c`L115
- **zone_manager_set_state()** — `components/sensor_interface/zone_manager.c`L157

### Otros símbolos

- **TimerHandle_t**
- **alarm_state_machine.c** — `components/alarm_core/alarm_state_machine.c`L1
- **arm_mode_t** — `components/alarm_core/alarm_types.h`L89
- **can_bus.c** — `components/comm_protocols/can_bus.c`L1
- **config_change_t** — `components/alarm_core/alarm_types.h`L198
- **esp_err_t**
- **esp_err_t**
- **esp_err_t**
- **esp_err_t**
- **semphr**
- **stdlib**
- **twai**
- **twai_message_t**
- **zone_manager.c** — `components/sensor_interface/zone_manager.c`L1

## Conexiones con otras comunidades

### → Alarm State Machine (comunidad 0)

- **alarm_get_state()** references **alarm_state_t** `L236`
- **log_state_change()** references **alarm_state_t** `L607`
- **transition_to_state()** references **alarm_state_t** `L584`
- **can_bus_send_alarm_state()** references **alarm_state_t** `L172`
- **can_bus_send_zone_state()** references **zone_state_t** `L154`
- **zone_decode_eol_voltage()** references **zone_state_t** `L208`
- **zone_manager_get_all_states()** references **zone_state_t** `L292`
- **zone_manager_get_state()** references **zone_state_t** `L143`

### → Comm Protocols Core (comunidad 2)

- **alarm_state_machine.c** imports **log_buffer.h** `L15`
- **alarm_state_machine.c** imports **siren_control.h** `L17`
- **can_bus.c** imports **can_bus.h** `L6`
- **can_bus.c** imports **log_buffer.h** `L9`
- **zone_manager.c** imports **zone_config.h** `L10`
- **zone_manager.c** imports **log_buffer.h** `L11`

### → RF/Wiegand Protocols (comunidad 3)

- **alarm_state_machine_tick()** calls **crc16_calculate()** `L156`
- **nvs_save_failed_attempts()** references **esp_err_t** `L150`
- **tearDown()** calls **wiegand_deinit()** `L76`
- **alarm_state_machine.c** imports **esp_log** `L19`
- **alarm_state_machine.c** imports **esp_timer** `L20`
- **alarm_state_machine.c** imports **nvs_config.h** `L14`
- **alarm_state_machine.c** contains **crc16_calculate()** `L664`
- **can_bus.c** imports **esp_log** `L10`

### → Zone Config (comunidad 4)

- **alarm_state_machine_handle_config_change()** calls **zone_manager_update_config()** `L222`
- **can_bus_send_zone_config()** references **zone_config_t** `L212`
- **handle_can_zone_config()** calls **zone_manager_update_config()** `L358`
- **zone_manager_get_config()** references **zone_config_t** `L68`
- **zone_manager_set_enabled()** calls **zone_config_save()** `L130`
- **test_basic_arm_disarm_cycle()** calls **zone_manager_update_config()** `L105`
- **test_deol_5_states()** calls **zone_manager_update_config()** `L223`
- **test_eol_tamper_detection()** calls **zone_manager_update_config()** `L167`

### → Expansor 74HC595 (comunidad 5)

- **alarm_state_machine.c** imports **freertos** `L21`
- **alarm_state_machine.c** imports **task** `L22`
- **can_bus.c** imports **freertos** `L12`
- **can_bus.c** imports **task** `L13`
- **zone_manager.c** imports **freertos** `L16`

### → Expansor 74HC165 (comunidad 6)

- **zone_manager.c** imports **expansor_spi.h** `L8`

### → RTC Driver (comunidad 7)

- **alarm_state_machine.c** imports **rtc_abstraction.h** `L18`
- **zone_manager.c** imports **rtc_abstraction.h** `L15`

### → Expansor MCP23S17 (comunidad 9)

- **expansor_spi_deinit()** references **esp_err_t** `L541`
- **zone_manager.c** contains **zone_manager_find_by_expansor_channel()** `L330`

### → Health Monitor (comunidad 10)

- **tearDown()** calls **rf_433_deinit()** `L80`
- **can_bus.c** imports **esp_task_wdt** `L16`
- **can_bus.c** imports **queue** `L14`

### → Log Buffer/Forwarder (comunidad 11)

- **alarm_trigger()** references **event_type_t** `L344`

### → RS485 Modbus (comunidad 13)

- **alarm_siren_stop()** calls **siren_control_stop()** `L409`
- **alarm_trigger()** calls **siren_control_start()** `L384`
- **rs485_task()** calls **process_modbus_frame()** `L209`
- **alarm_state_machine.c** imports **config_master.h** `L25`
- **can_bus.c** imports **config_master.h** `L15`
- **zone_manager.c** imports **config_master.h** `L14`

### → Power Monitor (comunidad 14)

- **alarm_state_machine.c** imports **power_monitor.h** `L16`
- **zone_manager.c** imports **esp_adc_cal** `L13`

### → Zone Bypass Manager (comunidad 16)

- **alarm_disarm()** calls **zone_unbypass_all()** `L323`
- **alarm_state_machine_handle_config_change()** calls **zone_bypass()** `L216`
- **handle_can_command()** calls **zone_bypass()** `L315`
- **alarm_state_machine.c** imports **string** `L26`
- **can_bus.c** imports **string** `L17`
- **zone_manager.c** imports **string** `L18`

### → Board Config/CAN (comunidad 18)

- **alarm_state_machine.c** imports **board_config.h** `L8`

## Regresar al índice

[Volver al índice](./index.md)