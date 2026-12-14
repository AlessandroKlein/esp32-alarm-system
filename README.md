# ESP32 Alarm System

A professional-grade, multi-target alarm system for ESP32 family microcontrollers with dual-core architecture, supporting 8+ zone types, 5 communication protocols, and Home Assistant integration.

## Features

- **Multi-Target Support**: ESP32, ESP32-S2, ESP32-S3, ESP32-C3, ESP32-C6, ESP32-H2, ESP32-H4, ESP32-P4
- **Dual-Core Architecture**: Alarm-critical tasks on Core 1, network/storage on Core 0
- **Zone Management**: Up to 256 zones with EOL/DEOL support (4k7, 2k2, custom resistors)
- **5 Communication Protocols**:
  - CAN Bus (ISO 11898 / CAN 2.0B)
  - RS-485 (Modbus RTU + Custom)
  - RF 433/868 MHz (CC1101, Keeloq rolling code)
  - Wiegand (26/34/37/42/50-bit)
  - Ethernet/WiFi (LAN8720 + native)
- **Real-Time Clock**: 5 hardware RTCs (DS3231, DS3234, PCF2129, DS1305, DS1302) with NTP sync
- **Web Interface**: HTTPS, REST API, WebSocket, JWT authentication, OTA updates
- **Home Assistant**: MQTT Discovery + Direct REST API integration
- **Security**: PBKDF2-SHA256 PIN hashing, signed OTA, rate limiting
- **Logging**: LittleFS circular buffer with MQTT/Syslog/Webhook forwarding
- **Power Monitoring**: Mains loss, battery low/critical, siren tamper detection

## Quick Start

### Prerequisites

- ESP-IDF v5.2+ or PlatformIO
- ESP32 development board
- Sensors and expansors (see Hardware Guide)

### Using ESP-IDF

```bash
# Clone repository
git clone https://github.com/yourusername/esp32-alarm-system.git
cd esp32-alarm-system

# Set target (esp32, esp32s2, esp32s3, esp32c3, esp32c6, esp32h2, esp32h4, esp32p4)
export IDF_TARGET=esp32s3

# Configure (optional)
idf.py menuconfig

# Build and flash
idf.py build flash monitor
```

### Using PlatformIO

```bash
# Install PlatformIO
pip install platformio

# Build for specific environment
pio run -e esp32s3

# Build all targets
pio run

# Flash and monitor
pio run -e esp32s3 -t upload
pio device monitor
```

## Hardware Overview

### Supported ESP32 Variants

| Variant | Cores | CAN | WiFi | Ethernet | PSRAM | Max Zones |
|---------|-------|-----|------|----------|-------|-----------|
| ESP32   | 2     | ✓   | ✓    | ✓        | ✓     | 64        |
| ESP32-S2| 1     | ✗   | ✓    | ✓        | ✗     | 32        |
| ESP32-S3| 2     | ✓   | ✓    | ✓        | ✓     | 128       |
| ESP32-C3| 1     | ✓   | ✓    | ✗        | ✗     | 32        |
| ESP32-C6| 1     | ✓   | ✓    | ✓        | 512KB | 64        |
| ESP32-H2| 1     | ✓   | ✗    | ✓        | 320KB | 32        |
| ESP32-H4| 1     | ✓   | ✗    | ✓        | 320KB | 32        |
| ESP32-P4| 2     | ✓   | ✗    | 2x       | 16MB+ | 256       |

### Required Components

- **ADC Expansor**: MCP3008/MCP3208 (8-ch, SPI) for EOL/DEOL zone inputs
- **GPIO Expansor**: MCP23S17 (16-ch, SPI) for relay outputs / digital zones
- **RTC**: DS3231 (I2C) or DS3234/PCF2129 (SPI) with battery backup
- **Ethernet**: LAN8720 (RMII) for wired connectivity
- **RF**: CC1101 module for 433/868 MHz sensors
- **RS-485**: MAX485/SN65HVD7x transceiver
- **CAN**: MCP2551/SN65HVD230 transceiver
- **Siren**: 12V piezo/speaker with MOSFET driver

See [HARDWARE.md](docs/HARDWARE.md) for detailed wiring diagrams.

## Configuration

### Web Interface

1. Connect via Ethernet
2. Navigate to `http://<device-ip>/` or `https://<device-ip>/`
3. Default login: `admin` / `admin` (change immediately!)
4. Run setup wizard:
   - Set admin password
   - Configure network (DHCP/Static)
   - Set timezone & NTP
   - Configure MQTT (optional)
   - Add zones

### Zone Configuration

| Type | Description | Typical Response |
|------|-------------|------------------|
| PIR | Motion detector | INSTANT / INTERIOR |
| Magnetic | Door/window contact | DELAYED / PERIMETER |
| Glass Break | Audio/vibration | INSTANT |
| Smoke | Smoke detector | 24H / FIRE |
| Heat | Heat detector | 24H / FIRE |
| Panic | Panic button | 24H |
| Tamper | Enclosure tamper | 24H |

### EOL/DEOL Wiring

**Single EOL (2-wire)**:
```
3.3V ── 4k7 (pullup) ── ADC ── 4k7 (EOL at sensor) ── GND
                           │
                      Sensor (NC)
                           │
                          GND (when closed)
```

**DEOL (Double EOL, 2-wire)**:
```
3.3V ── 4k7 ── ADC ── R1(2k2) ──┬── R2(2k2) ── GND
                               │
                          Sensor (at junction)
                               │
                              GND
```

## API Reference

### REST API

```
GET  /api/state              # Current alarm state
POST /api/arm                # Arm system
POST /api/disarm             # Disarm system
POST /api/trigger            # Panic trigger
GET  /api/zones              # List zones
POST /api/zones              # Create zone
PUT  /api/zones/:id          # Update zone
DELETE /api/zones/:id        # Delete zone
POST /api/zones/:id/bypass   # Bypass/unbypass zone
GET  /api/events             # Query event log
GET  /api/logs               # Export logs
WS   /ws                     # Real-time updates
```

### MQTT Topics

| Topic | Direction | Description |
|-------|-----------|-------------|
| `alarm/<id>/state` | Pub | Current state |
| `alarm/<id>/command` | Sub | ARM_AWAY, ARM_STAY, DISARM, TRIGGER |
| `alarm/<id>/zone/<n>/state` | Pub | Zone states |
| `alarm/<id>/events` | Pub | Event stream |

### Home Assistant

Auto-discovered on startup. Supports:
- `alarm_control_panel` (Arm Away/Stay/Night, Disarm, Trigger)
- `binary_sensor` (Zone states)
- Services: `alarm_arm_away`, `alarm_arm_stay`, `alarm_disarm`, `alarm_trigger`

## Building

### ESP-IDF

```bash
# Single target
idf.py -DIDF_TARGET=esp32s3 build

# All targets
for t in esp32 esp32s2 esp32s3 esp32c3 esp32c6 esp32h2 esp32h4 esp32p4; do
  idf.py -DIDF_TARGET=$t build
done

# Size analysis
idf.py size
```

### PlatformIO

```bash
# Single environment
pio run -e esp32s3

# All environments
pio run

# Upload
pio run -e esp32s3 -t upload

# Monitor
pio device monitor
```

## Testing

```bash
# Unit tests (host)
cd test/unit
cmake -B build
cmake --build build
./build/alarm_state_machine_test

# Integration tests (target)
idf.py -DIDF_TARGET=esp32s3 build
idf.py -p /dev/ttyUSB0 flash monitor
# Unity tests run on boot
```

## Documentation

- [Architecture](docs/ARCHITECTURE.md) - System design & data flow
- [Hardware](docs/HARDWARE.md) - Wiring diagrams & BOM
- [Configuration](docs/CONFIGURATION.md) - Web UI setup guide
- [API](docs/API.md) - REST/MQTT/HA reference
- [Developer](docs/DEVELOPER.md) - Extending the system
- [Troubleshooting](docs/TROUBLESHOOTING.md) - Common issues
- [Migration](docs/MIGRATION.md) - Upgrade procedures

## Example Configurations

- [Small Home](config_examples/small_home.json) - 8 zones, 1 expansor, RF remote
- [Office](config_examples/office.json) - 32 zones, CAN, Wiegand, RS-485
- [Warehouse](config_examples/warehouse.json) - 64 zones, multiple expansors

## Security

- PINs stored as PBKDF2-SHA256 (100k iterations) + 16-byte salt
- HTTPS with self-signed or custom certificates
- Signed OTA updates (RSA-2048/ECDSA-P256)
- JWT HS256 session tokens
- Rate limiting: 10 req/min/IP
- Lockout after 5 failed attempts

## License

MIT License - see [LICENSE](LICENSE) for details.

## Contributing

1. Fork the repository
2. Create feature branch
3. Write tests for new functionality
4. Ensure all tests pass
5. Update documentation
6. Submit PR

See [DEVELOPER.md](docs/DEVELOPER.md) for coding standards.

## Support

- Check [Troubleshooting](docs/TROUBLESHOOTING.md)
- Enable debug logging in menuconfig
- Capture serial logs
- Report issues with firmware version & hardware config