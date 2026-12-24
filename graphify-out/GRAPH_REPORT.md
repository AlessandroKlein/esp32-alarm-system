# Graph Report - esp32-alarm-system  (2026-12-24)

## Corpus Check
- 117 files · ~81,347 words
- Verdict: corpus is large enough that graph structure adds value.
- Unclassified: 23 file(s) not represented in the graph (top: (none) 9, .example 1, .projbuild 1)

## Summary
- 880 nodes · 2295 edges · 25 communities (24 shown, 1 thin omitted)
- Extraction: 90% EXTRACTED · 10% INFERRED · 0% AMBIGUOUS · INFERRED: 225 edges (avg confidence: 0.85)
- Token cost: 0 input · 0 output

## Community Hubs (Navigation)
- Alarm State Machine
- Alarm Arm/Disarm
- Comm Protocols Core
- RF/Wiegand Protocols
- Zone Config
- Expansor 74HC595
- Expansor 74HC165
- RTC Driver
- Ethernet Driver
- Expansor MCP23S17
- Health Monitor
- Log Buffer/Forwarder
- JWT Auth
- RS485 Modbus
- Power Monitor
- State Persistence
- Zone Bypass Manager
- Config Backup/Log
- Board Config/CAN
- Build Scripts
- ADC Config
- Expansor MCP23017
- RTC DS1302
- RTC PCF2129
- Repo Entry

## God Nodes (most connected - your core abstractions)
1. `log_buffer_get_event_counter()` - 27 edges
2. `send_error()` - 26 edges
3. `check_auth()` - 19 edges
4. `app_main()` - 18 edges
5. `alarm_arm()` - 17 edges
6. `send_json_response()` - 17 edges
7. `zone_manager_update_config()` - 15 edges
8. `alarm_disarm()` - 14 edges
9. `alarm_trigger()` - 13 edges
10. `alarm_state_t` - 13 edges

## Surprising Connections (you probably didn't know these)
- `setUp()` --calls--> `zone_unbypass_all()`  [INFERRED]
  test/unit/alarm_state_machine_test.c → components/alarm_core/bypass_manager.c
- `tearDown()` --calls--> `rf_433_deinit()`  [INFERRED]
  test/integration/integration_test.c → components/comm_protocols/rf_433.c
- `tearDown()` --calls--> `wiegand_deinit()`  [INFERRED]
  test/integration/integration_test.c → components/comm_protocols/wiegand.c
- `network_priority_loop()` --calls--> `eth_is_connected()`  [INFERRED]
  main/app_main.c → components/ethernet/ethernet.c
- `core0_network_task()` --calls--> `eth_get_chip_name()`  [INFERRED]
  main/app_main.c → components/ethernet/ethernet.c

## Import Cycles
- None detected.

## Communities (25 total, 1 thin omitted)

### Community 0 - "Alarm State Machine"
Cohesion: 0.05
Nodes (56): alarm_state_machine_handle_event(), handle_zone_event_in_state(), alarm_get_timer(), alarm_get_timer_remaining(), alarm_is_timer_active(), alarm_reset_timer(), alarm_set_timer_period(), alarm_start_timer() (+48 more)

### Community 1 - "Alarm Arm/Disarm"
Cohesion: 0.07
Nodes (55): alarm_arm(), alarm_cancel_all_timers(), alarm_disarm(), alarm_get_state(), alarm_siren_stop(), alarm_start_auto_rearm(), alarm_start_exit_delay(), alarm_start_lockout() (+47 more)

### Community 2 - "Comm Protocols Core"
Cohesion: 0.06
Nodes (21): level_shifter_t, wiegand_keypad_event_t, wiegand_keypad_info_t, wiegand_keypad_type_t, hc165_info_t, hc595_info_t, lvc138a_info_t, mcp23017_info_t (+13 more)

### Community 3 - "RF/Wiegand Protocols"
Cohesion: 0.07
Nodes (45): crc16_calculate(), rf_learn_remote(), wiegand_card_data_t, wiegand_deinit(), wiegand_enroll_card(), wiegand_get_card_data(), wiegand_init(), wiegand_parse_bits() (+37 more)

### Community 4 - "Zone Config"
Cohesion: 0.15
Nodes (42): zone_config_t, zone_config_delete(), zone_config_export_json(), zone_config_import_json(), zone_config_init(), zone_config_load(), zone_config_load_all(), zone_config_save() (+34 more)

### Community 5 - "Expansor 74HC595"
Cohesion: 0.08
Nodes (34): expansor_74hc595_deinit_all(), expansor_74hc595_get_info(), expansor_74hc595_init(), expansor_74hc595_set_enabled(), expansor_74hc595_set_spi_handle(), expansor_74hc595_write(), hc595_spi_write(), expansor_74lvc138a_deinit_all() (+26 more)

### Community 6 - "Expansor 74HC165"
Cohesion: 0.09
Nodes (30): expansor_74hc165_deinit_all(), expansor_74hc165_get_info(), expansor_74hc165_init(), expansor_74hc165_read(), expansor_74hc165_set_enabled(), expansor_74hc165_set_spi_handle(), hc165_spi_read(), expansor_max31855_init_spi() (+22 more)

### Community 7 - "RTC Driver"
Cohesion: 0.09
Nodes (32): rtc_check_drift(), rtc_driver_init(), rtc_driver_t, rtc_enable_32khz_output(), rtc_get_temp(), rtc_get_time(), rtc_get_unix_time(), rtc_set_time() (+24 more)

### Community 8 - "Ethernet Driver"
Cohesion: 0.08
Nodes (25): eth_config_gpio(), eth_deinit(), eth_get_chip_name(), eth_init(), eth_init_mac_native(), eth_init_spi(), eth_is_connected(), eth_is_initialized() (+17 more)

### Community 9 - "Expansor MCP23S17"
Cohesion: 0.11
Nodes (36): expansor_mcp23s17_init_spi(), expansor_mcp23s17_read_gpio_spi(), expansor_mcp23s17_read_interrupt(), expansor_mcp23s17_read_olat(), expansor_mcp23s17_read_reg_spi(), expansor_mcp23s17_set_direction_spi(), expansor_mcp23s17_set_pullup(), expansor_mcp23s17_setup_interrupts() (+28 more)

### Community 10 - "Health Monitor"
Cohesion: 0.08
Nodes (26): health_monitor_check_all(), health_monitor_feed_watchdog(), health_monitor_init(), health_monitor_register_task(), health_monitor_task(), keeloq_decrypt(), rf_433_deinit(), rf_433_init() (+18 more)

### Community 11 - "Log Buffer/Forwarder"
Cohesion: 0.09
Nodes (25): event_type_t, log_entry_t, event_type_to_string(), forward_to_mqtt(), forward_to_syslog(), get_device_id(), get_hostname(), log_forwarder_enqueue() (+17 more)

### Community 12 - "JWT Auth"
Cohesion: 0.12
Nodes (18): auth_jwt_generate(), auth_jwt_init(), auth_jwt_set_secret(), auth_jwt_verify(), base64url_decode(), base64url_encode(), hmac_sha256(), credential_change_pin() (+10 more)

### Community 13 - "RS485 Modbus"
Cohesion: 0.15
Nodes (17): handle_read_device_id(), handle_read_registers(), handle_write_multiple_registers(), handle_write_single_register(), modbus_crc16(), process_control_register(), process_modbus_frame(), rs485_deinit() (+9 more)

### Community 14 - "Power Monitor"
Cohesion: 0.11
Nodes (12): power_monitor_get_battery_voltage(), power_monitor_init(), power_monitor_is_mains_present(), power_monitor_set_thresholds(), eol_adc_init(), eol_adc_read_ads1115(), eol_adc_read_averaged(), eol_adc_read_deol() (+4 more)

### Community 15 - "State Persistence"
Cohesion: 0.15
Nodes (23): alarm_state_persist_load(), alarm_state_persist_save(), bcd_to_dec(), cellular_call_alert(), cellular_deinit(), cellular_get_state(), cellular_init(), cellular_process_incoming() (+15 more)

### Community 16 - "Zone Bypass Manager"
Cohesion: 0.10
Nodes (8): zone_bypass(), zone_get_bypassed_count(), zone_get_bypassed_list(), zone_is_bypassed(), zone_unbypass_all(), setUp(), test_bypass_manager_basic(), test_bypass_manager_unbypass_all()

### Community 17 - "Config Backup/Log"
Cohesion: 0.16
Nodes (18): config_manager_periodic_backup(), log_buffer_create_new_block(), log_buffer_export_json(), log_buffer_finalize_current_block(), log_buffer_find_current_block(), log_buffer_get_stats(), log_buffer_init(), log_buffer_load_index() (+10 more)

### Community 18 - "Board Config/CAN"
Cohesion: 0.10
Nodes (3): alarm_has_can(), alarm_has_wifi(), test_multi_target_build()

### Community 19 - "Build Scripts"
Cohesion: 0.15
Nodes (4): copy_sdkconfig(), generate_partitions_c(), get_target_from_env(), run_idf_menuconfig()

### Community 20 - "ADC Config"
Cohesion: 0.30
Nodes (12): ads1115_channel_t, ads1115_gain_t, ads1115_info_t, ads1115_read_conversion(), ads1115_write_config(), expansor_ads1115_deinit_all(), expansor_ads1115_get_info(), expansor_ads1115_init() (+4 more)

### Community 21 - "Expansor MCP23017"
Cohesion: 0.36
Nodes (12): expansor_mcp23017_deinit_all(), expansor_mcp23017_get_info(), expansor_mcp23017_init(), expansor_mcp23017_read_gpio(), expansor_mcp23017_set_direction(), expansor_mcp23017_set_enabled(), expansor_mcp23017_set_pullup(), expansor_mcp23017_write_gpio() (+4 more)

### Community 22 - "RTC DS1302"
Cohesion: 0.31
Nodes (11): bcd2dec(), dec2bcd(), ds1302_read_byte(), ds1302_read_reg(), ds1302_write_byte(), ds1302_write_reg(), rtc_ds1302_get_temp(), rtc_ds1302_get_time() (+3 more)

### Community 23 - "RTC PCF2129"
Cohesion: 0.38
Nodes (10): bcd2dec(), dec2bcd(), pcf2129_read_reg(), pcf2129_write_reg(), rtc_pcf2129_get_temp(), rtc_pcf2129_get_time(), rtc_pcf2129_init(), rtc_pcf2129_is_running() (+2 more)

## Knowledge Gaps
- **1 thin communities (<3 nodes) omitted from report** — run `graphify query` to explore isolated nodes.

## Suggested Questions
_Questions this graph is uniquely positioned to answer:_

- **Why does `log_buffer_get_event_counter()` connect `Alarm Arm/Disarm` to `RF/Wiegand Protocols`, `Zone Config`, `Expansor MCP23S17`, `Health Monitor`, `State Persistence`, `Zone Bypass Manager`, `Config Backup/Log`?**
  _High betweenness centrality (0.011) - this node is a cross-community bridge._
- **Should `Alarm State Machine` be split into smaller, more focused modules?**
  _Cohesion score 0.05045045045045045 - nodes in this community are weakly interconnected._
- **Why does `app_main()` connect `State Persistence` to `Alarm Arm/Disarm`, `Comm Protocols Core`, `RF/Wiegand Protocols`, `Ethernet Driver`, `Expansor MCP23S17`, `Config Backup/Log`?**
  _High betweenness centrality (0.007) - this node is a cross-community bridge._
- **Should `Alarm Arm/Disarm` be split into smaller, more focused modules?**
  _Cohesion score 0.06583850931677018 - nodes in this community are weakly interconnected._
- **Should `Comm Protocols Core` be split into smaller, more focused modules?**
  _Cohesion score 0.059562841530054644 - nodes in this community are weakly interconnected._
- **Should `RF/Wiegand Protocols` be split into smaller, more focused modules?**
  _Cohesion score 0.06892655367231638 - nodes in this community are weakly interconnected._
- **Should `Zone Config` be split into smaller, more focused modules?**
  _Cohesion score 0.14745098039215687 - nodes in this community are weakly interconnected._