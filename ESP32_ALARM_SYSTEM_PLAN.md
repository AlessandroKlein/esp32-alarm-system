# ESP32 Alarm System - Comprehensive Project Plan

## Context

Build a professional-grade alarm system for homes/offices based on ESP32, using Ethernet as primary communication (WiFi optional). The system supports multiple sensor types (PIR, magnetic, glass break, etc.) with EOL/DEOL resistor monitoring, multiple communication protocols (CAN, RS-485, RF 433/868MHz, Wiegand), web interface with REST/MQTT/Home Assistant integration, dual-core architecture for reliability, NVS state persistence, RTC backup, and modular expansor support via SPI. Must be compatible with ESP32, ESP32-S2, ESP32-S3, ESP32-C6, ESP32-H2/H4, ESP32-P4 variants.

## Approach

### Phase 1: Foundation & Architecture (Week 1-2)

#### 1.1 Project Structure & Build System
- Create PlatformIO/ESP-IDF project structure with multi-target support
- Configure `sdkconfig.defaults` per target (ESP32, S2, S3, C6, H2/H4, P4)
- Set up component-based architecture: `alarm_core`, `sensor_interface`, `comm_protocols`, `web_interface`, `storage`, `rtc_driver`, `expansor_spi`
- Define Kconfig options for feature toggles (WiFi, CAN, RS-485, RF, Wiegand, RTC type)
- Create `CMakeLists.txt` for each component with proper dependencies

#### 1.2 Dual-Core Task Architecture
- **Core 1 (App Core - Alarm Critical):**
  - `alarm_task`: State machine, zone monitoring, EOL/DEOL ADC reading, siren control, Wiegand interrupt handling, NVS writes
  - `sensor_poll_task`: Expansor SPI polling, CAN/RS-485 sensor polling
  - `watchdog_task`: Task watchdog feeding, system health monitoring
  - Priority: High (configMAX_PRIORITIES - 1)

- **Core 0 (Pro Core - Network/Storage):**
  - `network_task`: Ethernet, optional WiFi, MQTT, NTP, REST API, Home Assistant API
  - `web_server_task`: HTTP server, WebSocket for real-time updates
  - `storage_task`: LittleFS circular log buffer, log rotation, external syslog/MQTT forwarding
  - `rtc_sync_task`: NTP → RTC synchronization
  - Priority: Normal

- Inter-core communication via FreeRTOS queues (zone events, config changes, log entries)

#### 1.3 NVS State Persistence
- Define `alarm_state_t` struct: state enum, bypassed zones bitmask, event counter, arm/disarm timestamps
- Implement `nvs_storage` component with atomic write (write→verify→commit)
- Save on every state change, zone bypass, config change
- Restore in `app_main()` before enabling sensor interrupts
- Handle NVS corruption: fallback to DISARMED + factory defaults

### Phase 2: Sensor Interface & EOL/DEOL (Week 2-3)

#### 2.1 ADC EOL/DEOL Reading (Expansor SPI ADCs)
- Support MCP3008/MCP3208 (SPI 8-ch ADC) and ADS1115 (I2C fallback) via expansors
- Configure voltage divider: VCC → R_pullup → ADC_IN → R_EOL → GND
- Implement hysteresis-based state detection:
  - SHORT (Tamper): 0 - 10% VCC
  - NORMAL (Closed): 40-60% VCC (adjustable per R_EOL value)
  - ALARM (Open): 80-95% VCC
  - FAULT (Open circuit): >95% VCC
- DEOL: Two resistors (R1 in series, R2 parallel at sensor) → 5 distinct voltage levels
- Configurable per-zone: EOL resistance value, debounce time (50-500ms), integration time

#### 2.2 Zone Configuration (Web-Configurable)
```c
typedef struct {
    uint8_t zone_id;
    char name[32];
    zone_type_t type;           // PIR, MAGNETIC, GLASS_BREAK, SMOKE, PANIC, TAMPER, etc.
    zone_response_t response;   // INSTANT, DELAYED, ENTRY_DELAY, FOLLOWER, 24H
    eol_mode_t eol_mode;        // NONE, SINGLE_EOL, DEOL
    uint16_t eol_resistance;    // ohms (2k2, 4k7, 10k, custom)
    uint16_t debounce_ms;       // 50-500ms
    bool enabled;
    bool bypassed;
    expansor_id_t expansor_id;  // which expansor/ADC channel
    uint8_t adc_channel;
} zone_config_t;
```

#### 2.3 Expansor SPI Management
- Generic `expansor_spi` driver supporting:
  - MCP23S17 (16 GPIO) - for digital zones, siren/relay outputs
  - MCP3008/3208 (8-ch ADC) - for EOL zones
  - MAX31855/31865 (thermocouple/RTD) - for fire sensors
  - Daisy-chain SPI with shared CS per expansor bank
- Auto-detection at startup, configurable max expansors (8-16)
- Web UI: "Add Expansor" → select type → assign zones

### Phase 3: Communication Protocols (Week 3-4)

#### 3.1 CAN Bus (ISO 11898 / CAN 2.0B)
- Driver: ESP32 built-in CAN controller (TWAI driver)
- Custom protocol: 11-bit ID = zone_id (0-2047), DLC=1-8 data bytes
- Frame types: ZONE_STATE, ZONE_CONFIG, HEARTBEAT, FIRMWARE_UPDATE
- Bitrate configurable: 125k, 250k, 500k, 1Mbps
- Termination resistor control via GPIO

#### 3.2 RS-485 (Modbus RTU + Custom)
- Transceiver: MAX485 / SN65HVD7x via UART1/UART2
- Modbus RTU slave for expanders/keypads (addressable 1-247)
- Custom protocol for keypads with display: framed packets with CRC16
- Daisy-chain wiring support, auto-baud detection
- Half-duplex DE/RE control via GPIO

#### 3.3 RF 433/868 MHz (CC1101 / RXB6 / Superheterodyne)
- SPI CC1101 driver (preferred) or GPIO interrupt for simple OOK/FSK RX
- Supported protocols:
  - Fixed code (legacy) - with warning
  - Keeloq / HCS301 rolling code - decrypt with manufacturer key
  - Custom encrypted protocol (AES-128 + counter)
- Per-remote enrollment via web UI (learn mode)
- Signal strength (RSSI) logging for antenna placement

#### 3.4 Wiegand (26/34/37/42/50-bit)
- D0/D1 pins → GPIO interrupts on both cores (Core 1 preferred)
- Bit timing: 1ms pulse, 2ms inter-bit, 50ms card gap
- Supports: Wiegand-26, Wiegand-34, HID Corporate 1000, custom
- Keypad Wiegand: 4-bit burst per keypress
- Facility code + card number parsing, anti-passback support

### Phase 4: Alarm State Machine (Week 4-5)

#### 4.1 State Definitions & Transitions
```c
typedef enum {
    STATE_DISARMED = 0,
    STATE_EXIT_DELAY,
    STATE_ARMED_AWAY,
    STATE_ARMED_STAY,
    STATE_ENTRY_DELAY,
    STATE_TRIGGERED,
    STATE_LOCKOUT
} alarm_state_t;
```

#### 4.2 Timers (FreeRTOS Timers, Non-blocking)
- Exit delay: 30-300s (configurable per arm mode)
- Entry delay: 10-120s (configurable)
- Siren timeout: 60-900s (bell timeout, regulatory)
- Lockout: 5-60 min after N failed attempts (configurable)
- Auto-rearm: optional, after siren timeout

#### 4.3 Zone Response Logic
| Zone Type | DISARMED | EXIT_DELAY | ARMED_AWAY | ARMED_STAY | ENTRY_DELAY | TRIGGERED |
|-----------|----------|------------|------------|------------|-------------|-----------|
| INSTANT (PIR interior) | Log only | Log only | TRIGGER | Ignored | TRIGGER | TRIGGER |
| DELAYED (Entry door) | Log only | Log only | ENTRY_DELAY | ENTRY_DELAY | TRIGGER | TRIGGER |
| FOLLOWER (Interior PIR) | Log only | Log only | ENTRY_DELAY | Ignored | TRIGGER | TRIGGER |
| 24H (Smoke/Panic/Tamper) | TRIGGER | TRIGGER | TRIGGER | TRIGGER | TRIGGER | TRIGGER |
| PERIMETER (Window/Door) | Log only | Log only | TRIGGER | TRIGGER | TRIGGER | TRIGGER |

#### 4.4 Bypass & Force Arm
- Per-zone bypass (web UI, keypad, remote)
- Force arm: arm with bypassed zones, log event
- Auto-unbypass on disarm (configurable)

### Phase 5: Web Interface & APIs (Week 5-6)

#### 5.1 Embedded Web Server (ESP-IDF HTTPD)
- **Pages:**
  - Dashboard: State, zones status, events log (real-time via WebSocket)
  - Zones: Configure each zone (type, response, EOL, expansor, channel)
  - Expansors: Add/remove, assign SPI bus, test
  - Sensors RF: Enroll remotes, view signal strength
  - Wiegand: Enroll cards, configure formats
  - Communication: CAN/RS-485/MQTT/NTP settings
  - Users/PINs: Manage users, PIN hashes (SHA-256 + salt), RFID UIDs, permissions
  - Logs: View, filter, export (CSV/JSON)
  - System: Firmware update (OTA), backup/restore config, reboot

#### 5.2 REST API (JSON)
- `GET/POST /api/state` - current alarm state
- `POST /api/arm` - {mode: "away|stay", force: bool}
- `POST /api/disarm` - {pin: "hash", user_id}
- `GET/POST /api/zones` - list/configure zones
- `GET /api/events` - paginated event log
- `GET/POST /api/config` - full config backup/restore
- `POST /api/expansors` - add expansor
- `POST /api/rf/enroll` - start RF learn mode
- `POST /api/wiegand/enroll` - enroll card
- Auth: JWT tokens (HS256), per-user permissions, rate limiting

#### 5.3 MQTT (Local Broker / Home Assistant)
- Discovery: `homeassistant/alarm_control_panel/<device_id>/config`
- State topic: `alarm/<device_id>/state` (disarmed/armed_away/armed_stay/triggered)
- Command topic: `alarm/<device_id>/command` (ARM_AWAY/ARM_STAY/DISARM/TRIGGER)
- Zone topics: `alarm/<device_id>/zone/<id>/state` (open/closed/tamper/fault)
- Events: `alarm/<device_id>/events` (JSON with timestamp, zone, type, user)
- Availability: `alarm/<device_id>/availability` (online/offline)
- HA Services: `alarm_arm_away`, `alarm_arm_stay`, `alarm_disarm`, `alarm_trigger`

#### 5.4 Home Assistant API (Direct)
- Long-lived HTTP polling or WebSocket for HA event bus
- Register as custom component via `manifest.json`
- Entity registry integration

### Phase 6: RTC & Timekeeping (Week 6)

#### 6.1 RTC Driver Abstraction
```c
typedef struct {
    esp_err_t (*init)(void);
    esp_err_t (*get_time)(struct tm *time);
    esp_err_t (*set_time)(const struct tm *time);
    esp_err_t (*get_temp)(float *temp);  // DS3231/PCF2129
    bool (*is_running)(void);
    bool (*lost_power)(void);
} rtc_driver_t;
```

#### 6.2 Supported RTCs (All SPI except DS3231 I2C)
| RTC | Interface | Features | Driver File |
|-----|-----------|----------|-------------|
| DS3234 | SPI | Temp comp, 32kHz out, alarms | `rtc_ds3234.c` |
| PCF2129/PCF2127 | SPI | Temp comp, 32kHz, battery switchover | `rtc_pcf2129.c` |
| DS1305/DS1306 | SPI | Trickle charge, alarms | `rtc_ds1305.c` |
| DS1302 | SPI | 3-wire, trickle charge | `rtc_ds1302.c` |
| DS3231 | I2C | Temp comp, 32kHz, alarms | `rtc_ds3231.c` |

- Kconfig: `CONFIG_ALARM_RTC_TYPE` selects driver at compile time
- Auto-detect on I2C/SPI bus at runtime (optional)
- NTP sync: on boot, then every 6h; write to RTC if drift > 2s

### Phase 7: Power Monitoring & Hardware Supervision (Week 7)

#### 7.1 Mains / Battery Monitoring
- ADC channels (via expansor) for:
  - Mains present: 220V AC → optocoupler → GPIO (or ADC divider)
  - Battery voltage: 12V → divider → ADC (monitor 10.5V-14.5V)
- Events: MAINS_LOST, MAINS_RESTORED, BATTERY_LOW (11.5V), BATTERY_CRITICAL (10.5V)
- UPS runtime estimation based on battery capacity config

#### 7.2 Siren Management
- PWM output via expansor GPIO or native LEDC
- Patterns: Continuous, Pulsed (1Hz), Temporal-3 (fire), Custom
- Bell timeout: hard limit (config 5-15 min), auto-silence but stay armed
- Siren tamper: monitor current draw / voltage drop on output

#### 7.3 Watchdog & Health
- Task Watchdog (TWDT) on both cores: 30s timeout
- Panic handler: write crash log to LittleFS before reset
- Brownout detector enabled
- FreeRTOS stack watermark monitoring

### Phase 8: Security & Logging (Week 7-8)

#### 8.1 Event Logging (LittleFS Circular Buffer)
- Format: Binary TLV (Type-Length-Value) for compactness
- Event types: STATE_CHANGE, ZONE_TRIGGER, ZONE_TAMPER, ZONE_FAULT, ARM, DISARM, BYPASS, USER_ACTION, POWER_EVENT, SYSTEM_EVENT, COMM_EVENT
- Rotation: 4KB blocks, max 512KB (configurable), oldest overwritten
- Index: In-RAM index of last 1000 events for fast query
- Export: JSON/CSV via web API

#### 8.2 External Log Forwarding
- MQTT: `alarm/<device_id>/events` (JSON)
- Syslog: RFC 5424 over UDP to configurable host:port
- HTTP webhook: POST JSON to configurable URL
- Batch send every 10s or 50 events

#### 8.3 Credential Security
- PIN storage: PBKDF2-SHA256 (100k iterations) + 16-byte salt
- RFID UID: Stored raw (not secret), but access logged
- Web config: HTTPS (self-signed cert or user-provided), HSTS
- Critical pins (siren, tamper, Wiegand D0/D1): Hardware-pinned, not reassignable via web
- OTA: Signed firmware only (RSA-2048/ECDSA-P256 verification)

### Phase 9: Multi-Target Compatibility (Week 8)

#### 9.1 Target-Specific Configurations
| Target | Flash | PSRAM | CAN | Ethernet | Notes |
|--------|-------|-------|-----|----------|-------|
| ESP32-WROOM | 4/8/16MB | 0/2/8MB | Yes | MAC + PHY (LAN8720) | Dual core |
| ESP32-S2 | 4MB | 0 | No | MAC + PHY | Single core, USB OTG |
| ESP32-S3 | 4/8/16MB | 0/2/8/16MB | Yes | MAC + PHY | Dual core, USB OTG |
| ESP32-C6 | 4/8/16MB | 512KB | Yes | MAC + PHY | RISC-V, Zigbee/Thread |
| ESP32-H2/H4 | 4MB/ext | 320KB | Yes | MAC + PHY | RISC-V, Zigbee/Thread |
| ESP32-P4 | Ext | 16/32MB | Yes | MAC + 2x PHY | Dual RISC-V, no WiFi |

#### 9.2 Conditional Compilation
- `sdkconfig.esp32`, `sdkconfig.s2`, `sdkconfig.s3`, `sdkconfig.c6`, `sdkconfig.h2`, `sdkconfig.p4`
- Kconfig symbols: `CONFIG_ALARM_HAS_CAN`, `CONFIG_ALARM_HAS_ETH`, `CONFIG_ALARM_HAS_WIFI`, `CONFIG_ALARM_HAS_PSRAM`
- Component `CMakeLists.txt`: `if(CONFIG_ALARM_HAS_CAN)` for CAN driver

#### 9.3 Pin Mapping Abstraction
- `board_config.h` per target (generated from Kconfig or JSON)
- Functions: `alarm_get_pin_siren()`, `alarm_get_pin_wiegand_d0()`, `alarm_get_spi_pins()`, etc.
- Web UI shows actual GPIO numbers for selected target

### Phase 10: Testing, Documentation & Polish (Week 9-10)

#### 10.1 Testing
- Unit tests: State machine, EOL decoding, Wiegand parsing, RTC drivers (Unity)
- Integration tests: Hardware-in-loop with ESP32 dev boards
- Stress: 1000 zone events, 24h run, power cut simulation
- Security: PIN brute-force, replay attacks, OTA signature verification

#### 10.2 Documentation (in `docs/`)
- `ARCHITECTURE.md` - System overview, core assignment, data flow
- `HARDWARE.md` - Schematics, pinouts, expansor wiring, RTC wiring
- `CONFIGURATION.md` - Web UI guide, zone types, EOL calculation
- `API.md` - REST, MQTT, HA integration, WebSocket
- `DEVELOPER.md` - Adding protocols, expansors, zone types
- `TROUBLESHOOTING.md` - Common issues, log analysis
- `MIGRATION.md` - Upgrading from older versions

#### 10.3 Example Configurations
- `config_examples/small_home.json` - 8 zones, 1 expansor, RF remote
- `config_examples/office.json` - 32 zones, CAN bus, Wiegand keypads, RS-485
- `config_examples/warehouse.json` - 64 zones, multiple expansors, RF sensors

## Critical Files & Anchors

| File | Purpose | Key Symbols/Regions |
|------|---------|---------------------|
| `main/app_main.c` | Entry point, core pinning, NVS restore | `app_main()`, `core1_task_init()`, `core0_task_init()` |
| `components/alarm_core/alarm_state_machine.c` | State machine logic | `alarm_state_machine_run()`, `handle_zone_event()` |
| `components/sensor_interface/eol_adc.c` | EOL/DEOL voltage → state | `eol_decode_voltage()`, `eol_calibrate()` |
| `components/sensor_interface/zone_manager.c` | Zone config, expansor mapping | `zone_config_t`, `zone_manager_init()` |
| `components/expansor_spi/expansor_spi.c` | SPI expansor management | `expansor_spi_add()`, `expansor_spi_poll_all()` |
| `components/comm_protocols/can_bus.c` | CAN driver & protocol | `can_bus_init()`, `can_bus_send_zone_state()` |
| `components/comm_protocols/rs485_modbus.c` | RS-485 Modbus RTU | `rs485_modbus_init()`, `rs485_poll()` |
| `components/comm_protocols/rf_433.c` | CC1101/RXB6 driver | `rf_init()`, `rf_enroll_remote()`, `rf_decode_keeloq()` |
| `components/comm_protocols/wiegand.c` | Wiegand interrupt handler | `wiegand_init()`, `wiegand_isr_d0()`, `wiegand_parse_bits()` |
| `components/web_interface/web_server.c` | HTTPD + WebSocket + REST | `web_server_start()`, `api_* handlers` |
| `components/web_interface/mqtt_ha.c` | MQTT + HA discovery | `mqtt_init()`, `ha_publish_discovery()` |
| `components/storage/nvs_config.c` | NVS state + config | `nvs_save_state()`, `nvs_load_state()` |
| `components/storage/log_buffer.c` | LittleFS circular log | `log_event()`, `log_query()`, `log_export()` |
| `components/rtc_driver/rtc_*.c` | RTC abstraction + drivers | `rtc_driver_t`, `rtc_init()`, `rtc_sync_ntp()` |
| `components/power_monitor/power_monitor.c` | Mains/battery ADC | `power_monitor_init()`, `power_monitor_poll()` |
| `board_config.h` | Target-specific pin mapping | `ALARM_PIN_SIREN`, `ALARM_PIN_WIEGAND_D0`, etc. |
| `CMakeLists.txt` (root) | Build config, component deps | `idf_component_register()` |

## Verification

### End-to-End Test Scenarios

1. **Basic Arm/Disarm Cycle**
   - Configure: 1 magnetic door (DELAYED), 1 PIR (INSTANT), 1 siren
   - Arm Away → Exit delay counts down → ARMED_AWAY
   - Open door → Entry delay starts → Disarm with PIN → DISARMED
   - Verify: State transitions logged, siren silent

2. **EOL Tamper Detection**
   - Configure zone with 4k7 EOL
   - Short zone wires → TAMPER event → Siren triggers (if armed)
   - Cut zone wire → ALARM event
   - Restore → NORMAL
   - Verify: 4 states distinguished in logs

3. **RF Remote Enroll & Rolling Code**
   - Start RF learn mode via web
   - Press HCS301 remote → Enrolled, serial stored
   - Press remote → DISARM (if authorized)
   - Replay captured packet → Rejected (counter mismatch)
   - Verify: Replay attack prevented

4. **Wiegand Card Access**
   - Enroll card via web (read UID)
   - Present card → Disarm (if authorized user)
   - Present unenrolled card → Log denied, stay armed
   - Verify: 26/34-bit parsed correctly

5. **Power Loss & Restore**
   - Arm Away → Cut power (remove USB) → Wait 10s → Restore
   - Verify: State = ARMED_AWAY, zones active, event counter continued
   - Check NVS: state, bypass, counter persisted

6. **Dual-Core Isolation**
   - Flood MQTT/HTTP with requests (1000/sec)
   - Trigger zone on Core 1
   - Verify: Zone triggers within 50ms, no missed events
   - Check: Core 0 watchdog not triggered

7. **Multi-Target Build**
   - `idf.py -DIDF_TARGET=esp32 build`
   - `idf.py -DIDF_TARGET=esp32s3 build`
   - `idf.py -DIDF_TARGET=esp32c6 build`
   - Verify: All build, correct Kconfig defaults applied

8. **RTC Failover**
   - Set RTC time, disconnect NTP
   - Reboot → Time from RTC
   - Reconnect NTP → Drift corrected, RTC updated
   - Verify: Log timestamps continuous

### Test Commands
```bash
# Build all targets
for target in esp32 esp32s2 esp32s3 esp32c6 esp32h2 esp32p4; do
  idf.py -DIDF_TARGET=$target build 2>&1 | tail -20
done

# Flash and monitor
idf.py -p /dev/ttyUSB0 flash monitor

# Run unit tests
idf.py -DIDF_TARGET=esp32s3 build test

# Stress test (run on device)
# Trigger zone events rapidly via test script
```

## Assumptions & Contingencies

| Assumption | If False → Fallback |
|------------|---------------------|
| ESP32-Base provides expansor SPI drivers | Implement `expansor_spi` from scratch using ESP-IDF SPI master |
| User has Ethernet PHY (LAN8720/DP83848) | Add WiFi fallback (Core 0 only), disable if no antenna |
| CC1101 for RF (preferred) | Support simple OOK RX (GPIO interrupt) as minimal option |
| LittleFS available on all targets | Use FATFS on ESP32-P4 (no LittleFS in IDF yet) |
| NVS fits state (4KB) | Compress state, or use LittleFS file backup |
| DS3231 I2C doesn't conflict | I2C only for DS3231; all else SPI. If conflict, use SPI RTC |
| Single SPI bus for all expansors | Support 2 SPI buses (VSPI/HSPI) via Kconfig |
| Web UI served from LittleFS | Embed minimal HTML/CSS/JS in firmware (gzip) if no FS |
| Home Assistant uses MQTT discovery | Also support manual YAML config via docs |

## Non-Goals (Explicitly Out of Scope)
- Cloud connectivity (only local MQTT/HA)
- Cellular backup (can be added via UART modem later)
- Voice announcements (no audio codec)
- Camera integration (separate system)
- Z-Wave / Zigbee / Thread (different radios)
- UL/EN certification (hardware-dependent)

---

**Plan Status:** Ready for review. Submit with `propose esp32-alarm-system-plan` when approved.
