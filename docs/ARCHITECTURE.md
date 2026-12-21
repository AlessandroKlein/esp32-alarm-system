# ESP32 Alarm System - Architecture Overview

## System Overview

The ESP32 Alarm System is a professional-grade security system designed for homes and offices. It uses an ESP32-family microcontroller with dual-core architecture for high reliability, supporting multiple sensor types, communication protocols, and integration with Home Assistant.

## Core Architecture

### Dual-Core Design

The system leverages the dual-core nature of ESP32, ESP32-S3, ESP32-C6, ESP32-H2/H4, and ESP32-P4:

**Core 1 (App Core) - Alarm Critical Tasks:**
- `alarm_task` (Priority: configMAX_PRIORITIES-1): Main state machine, zone monitoring, EOL/DEOL processing, siren control
- `sensor_poll_task` (Priority: configMAX_PRIORITIES-2): Expansor SPI polling, CAN/RS-485 sensor polling
- `watchdog_task` (Priority: configMAX_PRIORITIES-1): Task health monitoring, stack watermark checking

**Core 0 (Pro Core) - Network/Storage Tasks:**
- `network_task` (Priority: configMAX_PRIORITIES-4): Ethernet, WiFi, MQTT, NTP
- `web_server_task` (Priority: configMAX_PRIORITIES-4): HTTP/HTTPS server, WebSocket
- `storage_task` (Priority: configMAX_PRIORITIES-5): LittleFS logging, config backup
- `rtc_sync_task` (Priority: configMAX_PRIORITIES-6): NTP to RTC synchronization

### Inter-Core Communication

Three FreeRTOS queues facilitate communication:
- `g_alarm_event_queue`: Core 1 → Core 0 (zone events, state changes)
- `g_config_change_queue`: Core 0 → Core 1 (configuration updates)
- `g_log_queue`: Core 1 → Core 0 (log entries for persistence/forwarding)

## Component Architecture

```
┌─────────────────────────────────────────────────────────────┐
│                      Application Layer                       │
│  ┌─────────────┐  ┌─────────────┐  ┌─────────────────────┐  │
│  │ Alarm Core  │  │  Web UI     │  │  Config Manager     │  │
│  │ State Mach. │◄─┤  REST/MQTT  │──┤  Backup/Restore     │  │
│  └──────┬──────┘  └──────┬──────┘  └──────────┬──────────┘  │
│         │                │                     │             │
├─────────┼────────────────┼─────────────────────┼─────────────┤
│         ▼                ▼                     ▼             │
│  ┌─────────────────────────────────────────────────────┐    │
│  │              Sensor Interface Layer                  │    │
│  │  ┌──────────┐  ┌──────────┐  ┌──────────────────┐  │    │
│  │  │ Zone Mgr │  │ EOL/DEOL │  │ Expansor SPI     │  │    │
│  │  │          │  │ ADC Dec. │  │ MCP23S17/MCP3008 │  │    │
│  │  └──────────┘  └──────────┘  └──────────────────┘  │    │
│  └─────────────────────────────────────────────────────┘    │
│         │                │                     │             │
├─────────┼────────────────┼─────────────────────┼─────────────┤
│         ▼                ▼                     ▼             │
│  ┌─────────────────────────────────────────────────────┐    │
│  │           Communication Protocols Layer              │    │
│  │  ┌────────┐ ┌────────┐ ┌────────┐ ┌──────────────┐  │    │
│  │  │ CAN    │ │ RS-485 │ │ RF     │ │ Wiegand      │  │    │
│  │  │ Bus    │ │ Modbus │ │ 433/868│ │ 26-50 bit    │  │    │
│  │  └────────┘ └────────┘ └────────┘ └──────────────┘  │    │
│  └─────────────────────────────────────────────────────┘    │
│         │                │                     │             │
├─────────┼────────────────┼─────────────────────┼─────────────┤
│         ▼                ▼                     ▼             │
│  ┌─────────────────────────────────────────────────────┐    │
│  │              Hardware Abstraction Layer              │    │
│  │  ┌──────────┐  ┌──────────┐  ┌──────────────────┐  │    │
│  │  │ RTC Drv  │  │ Power Mon│  │ GPIO/Peripheral  │  │    │
│  │  │ DS3231/  │  │ Mains/   │  │ Mapping          │  │    │
│  │  │ DS3234/  │  │ Battery  │  │ Board Config     │  │    │
│  │  │ PCF2129  │  │ Siren    │  │                  │  │    │
│  │  └──────────┘  └──────────┘  └──────────────────┘  │    │
│  └─────────────────────────────────────────────────────┘    │
└─────────────────────────────────────────────────────────────┘
```

## Data Flow

### Zone Event Processing (Core 1)

```
Sensor Input (ADC/GPIO/CAN/RS485/RF/Wiegand)
         │
         ▼
Expansor SPI Poll / Interrupt Handler
         │
         ▼
EOL/DEOL Voltage Decoding (with hysteresis)
         │
         ▼
Debouncing (configurable 50-500ms)
         │
         ▼
Zone State Update (NORMAL/ALARM/TAMPER/FAULT)
         │
         ▼
Zone Response Matrix Lookup
         │
         ▼
Alarm State Machine Transition
         │
         ▼
Event → g_alarm_event_queue → Core 0
         │
         ▼
Siren Activation / MQTT / Logging
```

### Configuration Flow (Core 0 → Core 1)

```
Web UI / REST API / MQTT Command
         │
         ▼
Input Validation & Authentication
         │
         ▼
NVS Persistence (atomic write-verify-commit)
         │
         ▼
Config Change → g_config_change_queue → Core 1
         │
         ▼
Alarm Core Applies Changes
         │
         ▼
Confirmation Response
```

## Memory Management

- **NVS**: Alarm state, zone configs, user credentials, RF remotes, Wiegand cards (~4KB)
- **LittleFS**: Circular event log (configurable 64-2048KB), config backups
- **PSRAM**: Web server buffers, large JSON payloads (when available)
- **Internal RAM**: FreeRTOS tasks, queues, runtime state

## Security Architecture

- **PIN Storage**: PBKDF2-SHA256 (100k iterations) + 16-byte salt
- **Web Transport**: HTTPS with self-signed or user-provided certificates
- **OTA Updates**: RSA-2048/ECDSA-P256 signature verification
- **Session Management**: JWT HS256 tokens with configurable expiry
- **Rate Limiting**: Per-IP API rate limiting
- **Critical Pins**: Hardware-pinned (siren, tamper, Wiegand) - not reassignable via web

## Multi-Target Support

| Target | Cores | CAN | WiFi | Ethernet | PSRAM | Max Zones |
|--------|-------|-----|------|----------|-------|-----------|
| ESP32  | 2     | ✓   | ✓    | ✓        | ✓     | 64        |
| ESP32-S2 | 1   | ✗   | ✓    | ✓        | ✗     | 32        |
| ESP32-S3 | 2   | ✓   | ✓    | ✓        | ✓     | 128       |
| ESP32-C6 | 1   | ✓   | ✓    | ✓        | 512KB | 64        |
| ESP32-H2 | 1   | ✓   | ✗    | ✓        | 320KB | 32        |
| ESP32-H4 | 1   | ✓   | ✗    | ✓        | 320KB | 32        |
| ESP32-P4 | 2   | ✓   | ✗    | 2x       | 16MB+ | 256       |

Conditional compilation via Kconfig symbols:
- `CONFIG_ALARM_HAS_CAN`
- `CONFIG_ALARM_HAS_WIFI`
- `CONFIG_ALARM_HAS_ETHERNET`
- `CONFIG_ALARM_HAS_RF`
- `CONFIG_ALARM_HAS_WIEGAND`
- `CONFIG_ALARM_HAS_PSRAM`

## Reliability Features

- **Task Watchdog**: 30s timeout on both cores
- **Brownout Detector**: Enabled at 2.7V threshold
- **NVS Corruption Handling**: Fallback to DISARMED + factory defaults
- **RTC Backup**: Multiple RTC options with NTP sync
- **Power Monitoring**: Mains loss, battery low/critical events
- **Siren Tamper**: Current/voltage monitoring on siren output
- **Stack Watermark Monitoring**: Periodic stack usage checks
- **Panic Handler**: Crash log to LittleFS before reset