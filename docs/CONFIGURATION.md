# ESP32 Alarm System - Configuration Guide

## Web Interface Configuration

Access the web interface at `http://<device-ip>/` or `https://<device-ip>/`.

### Initial Setup

1. Connect to the device via Ethernet
2. Open browser to device IP (check router DHCP list or use mDNS `alarm.local`)
3. Default login: admin / admin (change immediately!)
4. Run through setup wizard:
   - Set admin password
   - Configure network (static IP or DHCP)
   - Set timezone and NTP server
   - Configure MQTT (optional)
   - Add zones

## Zone Configuration

### Zone Types

| Type | Description | Typical Response |
|------|-------------|------------------|
| PIR | Passive Infrared motion | INSTANT or INTERIOR |
| Magnetic | Door/window contact | DELAYED (entry) or PERIMETER |
| Glass Break | Audio/vibration sensor | INSTANT |
| Smoke | Smoke detector | 24H / FIRE |
| Heat | Heat detector | 24H / FIRE |
| Panic | Panic button | 24H |
| Tamper | Enclosure tamper | 24H |
| Water | Water leak sensor | 24H |
| Gas | CO/Gas detector | 24H |

### Zone Responses

| Response | Disarmed | Exit Delay | Armed Away | Armed Stay | Entry Delay | Triggered |
|----------|----------|------------|------------|------------|-------------|-----------|
| INSTANT | Log | Log | **TRIGGER** | Ignored | **TRIGGER** | **TRIGGER** |
| DELAYED | Log | Log | ENTRY_DELAY | ENTRY_DELAY | **TRIGGER** | **TRIGGER** |
| FOLLOWER | Log | Log | ENTRY_DELAY | Ignored | **TRIGGER** | **TRIGGER** |
| 24H | **TRIGGER** | **TRIGGER** | **TRIGGER** | **TRIGGER** | **TRIGGER** | **TRIGGER** |
| PERIMETER | Log | Log | **TRIGGER** | **TRIGGER** | **TRIGGER** | **TRIGGER** |
| INTERIOR | Log | Log | **TRIGGER** | Ignored | **TRIGGER** | **TRIGGER** |
| FIRE | **TRIGGER** | **TRIGGER** | **TRIGGER** | **TRIGGER** | **TRIGGER** | **TRIGGER** |

### EOL Configuration

**Single EOL (2-wire):**
- Resistor at end of line (at sensor)
- 3 states: Normal (closed), Alarm (open), Tamper (short)
- Typical values: 2k2, 4k7, 10k

**DEOL (Double EOL, 2-wire):**
- Two resistors: R1 in series, R2 parallel at sensor
- 5 states: Short, Normal (R1+R2), Alarm (R1), Tamper (R2), Fault (open)
- Typical: R1=2k2, R2=2k2

**EOL Resistance Calculation:**
```
Voltage divider: VCC → R_pullup → ADC → R_EOL → GND
V_ADC = VCC × R_EOL / (R_pullup + R_EOL)

For 3.3V VCC, 4k7 pullup, 4k7 EOL:
Normal = 3.3 × 4700 / (4700 + 4700) = 1.65V (50%)
```

### Zone Settings

- **Name**: Descriptive name (max 32 chars)
- **Type**: Select from list
- **Response**: Select behavior
- **EOL Mode**: NONE, SINGLE_EOL, DEOL
- **EOL Resistance**: Ohms (auto-calculates thresholds)
- **Debounce**: 50-500ms (default 50ms)
- **Expansor**: Which ADC expansor (0 = native, 1+ = SPI)
- **ADC Channel**: 0-7 on MCP3008/3208
- **Enabled**: Toggle zone on/off
- **Bypassed**: Temporary bypass (auto-clears on disarm if configured)

## User Management

### Permissions

| Bit | Permission | Description |
|-----|------------|-------------|
| 0 | Disarm | Can disarm system |
| 1 | Arm Away | Can arm in Away mode |
| 2 | Arm Stay | Can arm in Stay mode |
| 3 | Bypass | Can bypass/unbypass zones |
| 4 | Config | Can modify system config |
| 5 | Admin | Full admin access |

### User Setup

1. Go to Users page
2. Click "Add User"
3. Enter name, PIN (4-8 digits), permissions
4. Optionally link RF remote or Wiegand card
5. Save

### PIN Security

- Stored as PBKDF2-SHA256 (100,000 iterations) + 16-byte salt
- Rate limited: 10 attempts/minute per IP
- Lockout after 5 failed attempts (5 min default)

## RF Remotes

### Supported Protocols

1. **Fixed Code** (legacy) - Not secure, warning shown
2. **Keeloq / HCS301** - Rolling code, needs manufacturer key
3. **Custom AES-128** - Encrypted with counter

### Enrollment

1. Go to RF Remotes page
2. Click "Start Learn Mode" (30-300 sec timeout)
3. Press button on remote
4. System shows remote serial and signal strength
5. Assign to user (optional)
6. Save

### Remote Buttons

| Button | Default Action |
|--------|----------------|
| 1 (Lock) | Arm Away |
| 2 (Unlock) | Disarm |
| 3 (Lightning) | Panic / Trigger |
| 4 (Asterisk) | Arm Stay |

## Wiegand Cards

### Supported Formats

- Wiegand-26 (standard)
- Wiegand-34
- HID Corporate 1000 (37-bit)
- Wiegand-42
- Wiegand-50

### Enrollment

1. Go to Wiegand page
2. Click "Enroll Card"
3. Present card to reader
4. System shows facility code and card number
5. Assign to user
6. Enable anti-passback if needed

## Communication Settings

### Ethernet

- DHCP or Static IP
- Gateway, DNS
- Hostname (default: alarm-<MAC>)

### WiFi (if enabled)

- SSID/Password
- Static IP option
- Power save mode

### MQTT

- Broker URI: `mqtt://host:1883` or `mqtts://host:8883`
- Client ID: `alarm-%MAC%` (auto)
- Username/Password (optional)
- Keepalive: 60s
- QoS: 1
- Retain: true

### NTP

- Server: `pool.ntp.org` (default)
- Sync interval: 6 hours
- Timezone offset: -12 to +14 hours
- DST: Auto or manual

### RS-485

- Baudrate: 9600 (default)
- Modbus address: 1-247
- Custom protocol for keypads

### CAN Bus

- Bitrate: 125k, 250k, 500k, 1M
- Termination control GPIO (optional)

## System Timers

| Timer | Min | Max | Default | Description |
|-------|-----|-----|---------|-------------|
| Exit Delay | 10s | 300s | 60s | Time to leave after arming |
| Entry Delay | 5s | 120s | 30s | Time to disarm after entry |
| Siren Timeout | 30s | 900s | 180s | Max siren duration |
| Lockout Duration | 1m | 60m | 15m | Lockout after failed attempts |
| Lockout Attempts | 3 | 10 | 5 | Failed attempts before lockout |

## Logging & Forwarding

### Local Log (LittleFS)

- Circular buffer: 64-2048 KB
- Binary TLV format for efficiency
- RAM index of last 1000 events

### Forwarding Options

1. **MQTT**: `alarm/<device_id>/events` (JSON)
2. **Syslog**: RFC 5424 UDP to configurable host:port
3. **Webhook**: HTTP POST to URL with batching

## Backup & Restore

### Manual Backup

- Web UI: System → Backup Config
- Creates timestamped JSON in `/littlefs/config_backups/`
- Keeps last N backups (configurable 1-10)

### Restore

- Web UI: System → Restore Config
- Select backup file
- Reboots after restore

### Factory Reset

- Web UI: System → Factory Reset
- Or hold GPIO0 low on boot (if configured)
- Erases all NVS, restores defaults

## Firmware Updates

### OTA via Web

1. System → Firmware Update
2. Select .bin file
3. Verify signature (if enabled)
4. Install and reboot

### Signed Firmware

- RSA-2048 or ECDSA-P256
- Public key embedded in firmware
- Rejects unsigned/modified firmware

## Troubleshooting Configuration

### Common Issues

| Issue | Solution |
|-------|----------|
| Zone always fault | Check EOL resistance matches config |
| Zone always tamper | Short circuit on wiring |
| RF remote not working | Check frequency (433 vs 868), re-enroll |
| Wiegand not reading | Check D0/D1 wiring, 5V vs 3.3V reader |
| MQTT not connecting | Check broker URI, credentials, firewall |
| Time wrong | Check NTP server, timezone, RTC battery |

### Debug Mode

Enable `CONFIG_ALARM_DEBUG_VERBOSE=y` in Kconfig for detailed logs.