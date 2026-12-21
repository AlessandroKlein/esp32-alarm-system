# ESP32 Alarm System - API Reference

## REST API

Base URL: `http://<device-ip>/api` or `https://<device-ip>/api`

All endpoints require JWT authentication except `/api/auth/login`.

### Authentication

```
POST /api/auth/login
Content-Type: application/json

{
  "username": "admin",
  "pin": "1234"
}
```

Response:
```json
{
  "token": "eyJhbGciOiJIUzI1NiIsInR5cCI6IkpXVCJ9...",
  "expires_in": 1800,
  "user_id": 1,
  "name": "admin",
  "permissions": 63
}
```

Use token in Authorization header:
```
Authorization: Bearer <token>
```

### Alarm State

#### Get Current State
```
GET /api/state
```

Response:
```json
{
  "state": 2,
  "state_name": "ARMED_AWAY",
  "event_counter": 1234,
  "uptime": 3600,
  "bypassed_zones": 0,
  "active_zones": 8
}
```

#### Arm System
```
POST /api/arm
Content-Type: application/json

{
  "mode": "away",      // "away", "stay", or "night"
  "force": false       // true to arm with faulted zones
}
```

Response: `{ "success": true }`

#### Disarm System
```
POST /api/disarm
Content-Type: application/json

{
  "pin": "1234"
}
```

Response: `{ "success": true }`

#### Trigger Alarm (Panic)
```
POST /api/trigger
Content-Type: application/json

{
  "zone_id": 0         // 0 = general panic
}
```

### Zone Management

#### List Zones
```
GET /api/zones
```

Response:
```json
{
  "zones": [
    {
      "id": 1,
      "name": "Front Door",
      "type": 2,
      "response": 1,
      "eol_mode": 1,
      "eol_resistance": 4700,
      "debounce_ms": 50,
      "enabled": true,
      "bypassed": false,
      "expansor_id": 0,
      "adc_channel": 0,
      "state": 0,
      "state_name": "NORMAL"
    }
  ]
}
```

#### Create Zone
```
POST /api/zones
Content-Type: application/json

{
  "name": "Back Door",
  "type": 2,
  "response": 1,
  "eol_mode": 1,
  "eol_resistance": 4700,
  "debounce_ms": 50,
  "expansor_id": 0,
  "adc_channel": 1
}
```

#### Update Zone
```
PUT /api/zones/2
Content-Type: application/json

{
  "name": "Back Door Updated",
  "response": 2
}
```

#### Delete Zone
```
DELETE /api/zones/2
```

#### Bypass Zone
```
POST /api/zones/1/bypass
Content-Type: application/json

{
  "bypass": true
}
```

### Events & Logs

#### Get Events
```
GET /api/events?type=1&zone=1&since=1700000000&limit=50
```

Query parameters:
- `type`: Event type bitmask
- `zone`: Filter by zone ID
- `user`: Filter by user ID
- `since`: Unix timestamp
- `until`: Unix timestamp
- `limit`: Max results (default 100, max 1000)

Response:
```json
{
  "events": [
    {
      "timestamp": 1700000000,
      "counter": 1234,
      "type": 6,
      "zone": 1,
      "user": 1,
      "data": 0,
      "value": 0
    }
  ],
  "count": 1,
  "total": 1234
}
```

#### Export Logs
```
GET /api/logs?format=json
```

### Configuration

#### Get Full Config
```
GET /api/config
```

#### Restore Config
```
POST /api/config
Content-Type: application/json

{ ... full config JSON ... }
```

### Expansors

#### List Expansors
```
GET /api/expansors
```

Response:
```json
{
  "expansors": [
    {
      "index": 0,
      "type": 3,
      "address": 0,
      "cs_gpio": 5,
      "zone_base": 0,
      "detected": true
    }
  ]
}
```

#### Add Expansor
```
POST /api/expansors
Content-Type: application/json

{
  "type": 3,        // 1=MCP23S17, 2=MCP3008, 3=MCP3208, 4=MAX31855
  "address": 0,
  "cs_gpio": 5
}
```

### RF Remotes

#### Start Learn Mode
```
POST /api/rf/enroll
Content-Type: application/json

{
  "timeout": 60
}
```

Response:
```json
{
  "learn_mode": true,
  "timeout": 60
}
```

### Wiegand

#### Enroll Card
```
POST /api/wiegand/enroll
Content-Type: application/json

{
  "format": 26,
  "user_id": 1
}
```

Then present card to reader.

### Users

#### List Users
```
GET /api/users
```

#### Create User
```
POST /api/users
Content-Type: application/json

{
  "name": "john",
  "pin": "5678",
  "permissions": 7,    // disarm + arm_away + arm_stay
  "rf_remote_id": 0,
  "wiegand_card_id": 0
}
```

#### Delete User
```
DELETE /api/users/2
```

### System

#### Reboot
```
POST /api/system/reboot
```

#### Factory Reset
```
POST /api/system/factory_reset
```

#### OTA Update
```
POST /api/ota
Content-Type: multipart/form-data

file: <firmware.bin>
```

### WebSocket

Connect to `/ws` for real-time updates.

Messages from server:
```json
{
  "type": "state_change",
  "state": 3,
  "state_name": "ARMED_STAY",
  "timestamp": 1700000000
}
```

```json
{
  "type": "zone_event",
  "zone": 1,
  "state": 1,
  "state_name": "ALARM",
  "timestamp": 1700000000
}
```

```json
{
  "type": "event",
  "event": { ... }
}
```

## MQTT API

### Topics

| Topic | Direction | Description |
|-------|-----------|-------------|
| `alarm/<id>/state` | Pub | Current alarm state |
| `alarm/<id>/command` | Sub | Commands (ARM_AWAY, ARM_STAY, DISARM, TRIGGER) |
| `alarm/<id>/zone/<n>/state` | Pub | Zone states |
| `alarm/<id>/events` | Pub | Event stream |
| `alarm/<id>/availability` | Pub | Online/offline |

### State Values

- `disarmed`
- `arming` (exit delay)
- `armed_away`
- `armed_stay`
- `pending` (entry delay)
- `triggered`
- `lockout`

### Command Format

```json
{
  "command": "ARM_AWAY",
  "force": false
}
```

```json
{
  "command": "DISARM",
  "pin": "1234",
  "user_id": 1
}
```

```json
{
  "command": "TRIGGER",
  "zone_id": 1
}
```

### Home Assistant Discovery

Auto-published on startup to:
- `homeassistant/alarm_control_panel/<device_id>/config`
- `homeassistant/binary_sensor/<device_id>_zone_<n>/config`

### HA Services

- `alarm_control_panel.alarm_arm_away`
- `alarm_control_panel.alarm_arm_stay`
- `alarm_control_panel.alarm_disarm`
- `alarm_control_panel.alarm_trigger`

## Error Responses

All endpoints return standard HTTP codes:

- `200 OK` - Success
- `400 Bad Request` - Invalid JSON or parameters
- `401 Unauthorized` - Invalid/missing token
- `403 Forbidden` - Insufficient permissions
- `404 Not Found` - Resource not found
- `500 Internal Server Error` - System error

Error format:
```json
{
  "error": "Description of error"
}
```

## Event Types

| ID | Name | Description |
|----|------|-------------|
| 1 | STATE_CHANGE | Alarm state changed |
| 2 | ZONE_TRIGGER | Zone alarm |
| 3 | ZONE_TAMPER | Zone tamper |
| 4 | ZONE_FAULT | Zone fault/wire cut |
| 5 | ZONE_RESTORE | Zone restored to normal |
| 6 | ARM | System armed |
| 7 | DISARM | System disarmed |
| 8 | ARM_FAILED | Arm failed |
| 9 | BYPASS | Zone bypassed |
| 10 | UNBYPASS | Zone unbypassed |
| 11 | FORCE_ARM | Force armed |
| 12 | USER_ACTION | Generic user action |
| 13 | POWER_MAINS_LOST | Mains power lost |
| 14 | POWER_MAINS_RESTORED | Mains restored |
| 15 | POWER_BATTERY_LOW | Battery low |
| 16 | POWER_BATTERY_CRITICAL | Battery critical |
| 17 | SIREN_START | Siren activated |
| 18 | SIREN_STOP | Siren stopped |
| 19 | SIREN_TAMPER | Siren tamper |
| 20 | RF_REMOTE_USED | RF remote button pressed |
| 21 | WIEGAND_CARD_USED | Wiegand card presented |
| 22 | KEYPAD_PIN_USED | Keypad PIN entered |
| 23 | CONFIG_CHANGE | Configuration changed |
| 24 | FIRMWARE_UPDATE | OTA update performed |
| 25 | SYSTEM_BOOT | System started |
| 26 | SYSTEM_ERROR | System error |
| 31 | NTP_SYNC | NTP time synchronized |
| 33 | LOCKOUT_START | Lockout began |
| 34 | LOCKOUT_END | Lockout ended |
| 35 | AUTO_REARM | Auto-rearmed after timeout |