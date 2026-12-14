# ESP32 Alarm System - Migration Guide

## Version History

### v1.0.0 (Initial Release)
- Dual-core architecture
- Zone management with EOL/DEOL
- CAN, RS-485, RF, Wiegand support
- Web UI with REST API
- MQTT + Home Assistant integration
- NVS persistence + LittleFS logging
- Multi-target support (ESP32, S2, S3, C6, H2, H4, P4)

## Upgrading from Pre-Release

If you were using a development build:

1. **Backup Configuration**
   - Web UI → System → Backup Config
   - Save JSON file locally

2. **Flash New Firmware**
   - Use `idf.py flash` or web OTA
   - Device will boot with factory defaults

3. **Restore Configuration**
   - Web UI → System → Restore Config
   - Select backup JSON
   - Device reboots with restored config

4. **Verify**
   - Check all zones show correct state
   - Test arm/disarm cycle
   - Verify MQTT/HA connectivity

## Breaking Changes by Version

### v1.1.0 (Planned)
- **Zone Config Format**: Added `gpio_pin` field for native GPIO zones
  - Migration: Auto-added with default 0xFF (unused)
- **Event Types**: Renamed `EVENT_ZONE_ALARM` → `EVENT_ZONE_TRIGGER`
  - Migration: Log forwarder handles both
- **MQTT Topics**: Added `availability` topic
  - Migration: HA discovery re-published on boot

### v1.2.0 (Planned)
- **User Permissions**: Changed from bitmask to role-based
  - Migration: Automatic conversion on first boot
- **RF Protocol**: Added protocol version field
  - Migration: Existing remotes default to v1

## Configuration Migration

### NVS Namespace Changes

| Version | Namespace | Changes |
|---------|-----------|---------|
| v1.0 | `alarm` | Initial |
| v1.1 | `alarm` | Added `gpio_pin` to zone configs |
| v1.2 | `alarm_v2` | New namespace for role-based users |

The system automatically detects old namespace and migrates on first boot.

### Zone Configuration Migration

Old format (v1.0):
```json
{
  "zone_id": 1,
  "name": "Front Door",
  "type": 2,
  "response": 1,
  "eol_mode": 1,
  "eol_resistance": 4700,
  "debounce_ms": 50,
  "enabled": true,
  "bypassed": false,
  "expansor_id": 0,
  "adc_channel": 0
}
```

New format (v1.1+):
```json
{
  "zone_id": 1,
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
  "gpio_pin": 255
}
```

Migration adds `gpio_pin: 255` (unused) automatically.

### User Configuration Migration

Old format (v1.0-v1.1):
```json
{
  "user_id": 1,
  "name": "admin",
  "pin_hash": [...],
  "salt": [...],
  "permissions": 63,
  "rf_remote_id": 0,
  "wiegand_card_id": 0,
  "enabled": true
}
```

New format (v1.2+):
```json
{
  "user_id": 1,
  "name": "admin",
  "pin_hash": [...],
  "salt": [...],
  "role": "admin",
  "rf_remote_id": 0,
  "wiegand_card_id": 0,
  "enabled": true,
  "created_at": 1700000000,
  "last_used": 1700000000
}
```

Migration converts permissions bitmask to role:
- 63 (all bits) → "admin"
- 7 (bits 0,1,2) → "user"
- 3 (bits 0,1) → "arm_only"
- 1 (bit 0) → "disarm_only"

## Firmware Upgrade Procedures

### OTA via Web UI (Recommended)

1. Download new firmware `.bin` from releases
2. Web UI → System → Firmware Update
3. Select file → Upload
4. Wait for verification and install
5. Device reboots automatically

**Requirements**:
- Signed firmware (if `CONFIG_ALARM_OTA_SIGNED=y`)
- HTTPS recommended
- Stable power during update

### Serial Flash (Recovery)

```bash
# Normal flash
idf.py -p /dev/ttyUSB0 flash

# With monitor
idf.py -p /dev/ttyUSB0 flash monitor

# Erase flash first (factory reset)
idf.py -p /dev/ttyUSB0 erase_flash flash
```

### UART Bootloader (Brick Recovery)

1. Hold BOOT (GPIO0) + EN (Reset)
2. Release EN, then BOOT
3. Device enters UART bootloader
4. Flash with `esptool.py`:

```bash
esptool.py -p /dev/ttyUSB0 -b 921600 \
  --before default_reset --after hard_reset \
  write_flash -z --flash_mode dio --flash_freq 80m --flash_size 4MB \
  0x0 build/bootloader/bootloader.bin \
  0x8000 build/partition_table/partition-table.bin \
  0x10000 build/esp32-alarm-system.bin
```

## Data Migration Scripts

### Export All Data (Pre-Upgrade)

```bash
# Via REST API (requires auth token)
curl -H "Authorization: Bearer $TOKEN" \
  http://<ip>/api/config > backup_config.json

curl -H "Authorization: Bearer $TOKEN" \
  "http://<ip>/api/events?limit=10000" > backup_events.json

curl -H "Authorization: Bearer $TOKEN" \
  http://<ip>/api/logs > backup_logs.json
```

### Import Data (Post-Upgrade)

```bash
# Config restore via Web UI or:
curl -X POST -H "Authorization: Bearer $TOKEN" \
  -H "Content-Type: application/json" \
  -d @backup_config.json \
  http://<ip>/api/config
```

## Rollback Procedure

If upgrade causes issues:

1. **OTA Rollback** (if previous firmware in OTA partition):
   - Web UI → System → Rollback Firmware
   - Or: `idf.py -p /dev/ttyUSB0 ota_rollback`

2. **Full Rollback**:
   - Flash previous known-good firmware
   - Restore config backup from before upgrade

3. **Factory Reset** (last resort):
   - Web UI → System → Factory Reset
   - Reconfigure from scratch

## Compatibility Matrix

| Firmware | Config Format | NVS Schema | MQTT API | HA Discovery |
|----------|---------------|------------|----------|--------------|
| v1.0 | v1 | v1 | v1 | v1 |
| v1.1 | v1.1 | v1 | v1.1 | v1 |
| v1.2 | v2 | v2 | v2 | v2 |

- **Forward compatible**: New firmware reads old config
- **Backward compatible**: Old firmware cannot read new config
- **Always backup before upgrading!**

## Migration Checklist

### Pre-Upgrade
- [ ] Backup config via Web UI
- [ ] Export event logs if needed
- [ ] Note current zone states
- [ ] Verify stable power supply
- [ ] Download correct firmware for target

### During Upgrade
- [ ] Monitor serial output for errors
- [ ] Wait for automatic reboot
- [ ] Verify device comes online

### Post-Upgrade
- [ ] Check web UI loads correctly
- [ ] Verify all zones show correct state
- [ ] Test arm/disarm cycle
- [ ] Verify MQTT/HA connectivity
- [ ] Check RF remotes still work
- [ ] Check Wiegand cards still work
- [ ] Verify time/date correct
- [ ] Check siren test works

### Rollback Ready
- [ ] Keep previous firmware `.bin` accessible
- [ ] Keep config backup accessible
- [ ] Document any manual changes needed

## Support

For migration issues:
1. Check TROUBLESHOOTING.md
2. Enable debug logging
3. Capture serial logs
4. Report with firmware versions (from and to)