# ESP32 Alarm System - Troubleshooting Guide

## Common Issues

### Zone Issues

#### Zone Always Shows FAULT (Wire Cut)
**Symptoms**: Zone state = FAULT even when sensor is closed
**Causes**:
- EOL resistor value mismatch (check config matches hardware)
- Broken wire between panel and sensor
- Loose connection at sensor or panel
- ADC channel not connected to expansor

**Diagnosis**:
1. Measure resistance at panel terminals with sensor closed
2. Verify matches configured EOL resistance
3. Check ADC reading: should be ~50% VCC for normal closed

#### Zone Always Shows TAMPER (Short)
**Symptoms**: Zone state = TAMPER
**Causes**:
- Short circuit on zone wiring
- Sensor stuck closed (mechanical issue)
- Water/condensation on contacts
- Wrong EOL mode (DEOL vs Single EOL)

**Diagnosis**:
1. Disconnect zone at panel, measure resistance
2. Should read open circuit when sensor open
3. Check ADC reading: should be near 0% VCC

#### Zone Not Responding
**Symptoms**: Zone state stuck at NORMAL or UNKNOWN
**Causes**:
- Zone not enabled in config
- Wrong expansor ID or ADC channel
- Expansor not detected/initialized
- Sensor wire disconnected

**Diagnosis**:
1. Verify zone enabled in web UI
2. Check expansor detection in Expansors page
3. Verify ADC reading changes when sensor operates
4. Check expansor wiring (SPI, CS, power)

### EOL/DEOL Calibration

#### Wrong Thresholds
**Symptoms**: False alarms or missed events
**Solution**:
1. Measure actual voltages for each state:
   - Short (tamper): 0-10% VCC
   - Normal (closed): 40-60% VCC (Single EOL) or ~33% (DEOL)
   - Alarm (open): 80-95% VCC (Single EOL) or ~50% (DEOL)
   - Fault (open circuit): >95% VCC
2. Adjust EOL resistance in config to match measured values
3. Use `eol_calibrate_zone()` during installation

### Communication Issues

#### CAN Bus Not Working
**Symptoms**: No CAN communication, error frames
**Checks**:
1. Verify bitrate matches all nodes (125k/250k/500k/1M)
2. Check termination: 120Ω at BOTH ends of bus
3. Verify CANH/CANL not swapped
4. Check transceiver power (3.3V/5V)
5. Monitor with CAN analyzer

#### RS-485 Not Working
**Symptoms**: No Modbus response, garbled data
**Checks**:
1. Verify baudrate (9600 default), parity (Even), stop bits (1)
2. Check DE/RE GPIO toggling correctly
3. Verify A/B not swapped
4. Check termination at far end only
5. Monitor with RS-485 sniffer

#### RF Remote Not Working
**Symptoms**: Remote presses not detected
**Checks**:
1. Verify frequency: 433MHz vs 868MHz (CC1101 config)
2. Check antenna: 1/4 wave (16.5cm @ 433MHz, 8.2cm @ 868MHz)
3. Verify CC1101 SPI communication
4. Check GDO0 interrupt on ESP32
5. Verify learn mode enrollment
6. For rolling code: check manufacturer key matches

#### Wiegand Not Reading
**Symptoms**: Cards not detected
**Checks**:
1. Verify D0/D1 wiring (D0=GPIO34, D1=GPIO35 default)
2. Check reader voltage: 5V reader needs level shifter
3. Verify pull-ups on D0/D1 (internal enabled)
4. Check card format matches (26/34/37/42/50 bit)
5. Monitor GPIO interrupts with logic analyzer

#### MQTT Not Connecting
**Symptoms**: MQTT broker connection fails
**Checks**:
1. Verify broker URI format: `mqtt://host:1883`
2. Check username/password if required
3. Verify network connectivity (ping broker)
4. Check firewall rules
5. Check client ID conflicts
6. Enable MQTT debug logging

#### NTP Sync Failing
**Symptoms**: RTC time wrong, NTP timeout
**Checks**:
1. Verify internet connectivity
2. Check NTP server reachable (`pool.ntp.org`)
3. Verify DNS working
4. Check firewall allows UDP 123
5. Try alternative NTP servers

### Power Issues

#### Mains Loss Not Detected
**Symptoms**: No MAINS_LOST event when power cut
**Checks**:
1. Verify optocoupler wiring (see HARDWARE.md)
2. Check optocoupler LED current (series resistor)
3. Verify GPIO interrupt configuration
4. Test with multimeter: GPIO should change state

#### Battery Low Not Detected
**Symptoms**: Battery critical but no event
**Checks**:
1. Verify battery voltage divider (100k/10k for 12V)
2. Check ADC channel assignment
3. Verify thresholds in config (11.5V low, 10.5V critical)
4. Measure actual battery voltage at ADC input

#### Siren Not Sounding
**Symptoms**: Alarm triggered but siren silent
**Checks**:
1. Verify siren GPIO (default 2) connected to driver
2. Check MOSFET/driver circuit
3. Verify 12V power to siren
4. Check siren fuse
5. Test siren directly with 12V

### Web Interface Issues

#### Cannot Access Web UI
**Symptoms**: Browser shows "Connection refused" or timeout
**Checks**:
1. Verify device IP (check router DHCP)
2. Try mDNS: `http://alarm.local`
3. Check Ethernet link LED
4. Verify web server task running (health monitor)
5. Check port 80/443 not blocked

#### HTTPS Certificate Warning
**Symptoms**: Browser shows "Not Secure"
**Cause**: Self-signed certificate (default)
**Solution**: 
- Accept certificate in browser
- Or upload valid certificate via web UI
- Or disable HTTPS in Kconfig (not recommended)

#### Login Fails
**Symptoms**: "Invalid credentials" with correct PIN
**Checks**:
1. Verify username (default: admin)
2. Check PIN hash in NVS (may be corrupted)
3. Rate limiting: wait 1 minute after 10 attempts
4. Factory reset if needed (hold BOOT on startup)

### RTC Issues

#### Time Resets on Power Loss
**Symptoms**: Time wrong after reboot
**Checks**:
1. Verify RTC battery (coin cell) voltage > 2.5V
2. Check RTC communication (I2C/SPI)
3. Verify NTP sync working
4. Check `rtc_lost_power()` returns true

#### Time Drift
**Symptoms**: Time slowly drifts
**Checks**:
1. NTP sync interval (default 6 hours)
2. RTC temperature compensation working (DS3231/DS3234)
3. Check drift threshold (default 2 seconds)

### System Issues

#### Random Reboots
**Symptoms**: Device restarts unexpectedly
**Diagnosis**:
1. Check crash log in LittleFS (`/littlefs/coredump.bin`)
2. Run `idf.py coredump-info`
3. Common causes:
   - Stack overflow (increase task stack size)
   - Brownout (check power supply)
   - Watchdog timeout (task stuck)
   - Heap corruption

#### High Memory Usage
**Symptoms**: Low free heap, potential crashes
**Checks**:
1. Monitor heap in health monitor logs
2. Reduce `CONFIG_ALARM_MAX_ZONES` if not needed
3. Reduce `CONFIG_ALARM_LOG_INDEX_CACHE_SIZE`
4. Check for memory leaks in custom code

#### Task Watchdog Timeout
**Symptoms**: `TWDT` reset, "Task watchdog got triggered"
**Causes**:
- Task stuck in infinite loop
- Task blocked too long (mutex, queue)
- ISR too long
**Fix**: Add `esp_task_wdt_reset()` in long loops, increase timeout

### Debug Procedures

#### Enable Verbose Logging
```bash
# In menuconfig:
Component config → Alarm System → Verbose Debug Logging → Enable
Component config → Log output → Default log verbosity → Debug
```

#### Monitor Serial Output
```bash
idf.py -p /dev/ttyUSB0 monitor
```

#### Capture Crash Dump
```bash
idf.py -p /dev/ttyUSB0 monitor -b 115200 2>&1 | tee crash.log
# After crash:
idf.py coredump-info build/esp32-alarm-system.elf coredump.bin
```

#### Network Diagnostics
```bash
# Ping test
ping <device-ip>

# Port scan
nmap -p 80,443,1883 <device-ip>

# MQTT test
mosquitto_sub -h <broker> -t 'alarm/+/events' -v
```

#### Hardware Diagnostics
```bash
# I2C scan (RTC)
i2cdetect -y 0

# SPI test
# Use logic analyzer on SPI lines

# GPIO test
# Use multimeter on zone terminals
```

### Factory Reset

**Web UI**: System → Factory Reset

**Hardware**: 
1. Power off
2. Hold BOOT (GPIO0) button
3. Power on
4. Hold for 3 seconds
5. Release - device will erase NVS and reboot

### Log Analysis

#### Event Log Query
```bash
# Via REST API
curl -H "Authorization: Bearer <token>" \
  "http://<ip>/api/events?limit=100&type=3"  # Type 3 = ZONE_TAMPER
```

#### Export Logs
```bash
curl -H "Authorization: Bearer <token>" \
  "http://<ip>/api/logs?format=json" > alarm_logs.json
```

#### Syslog Format
```
<110>1 2026-06-15T14:30:00 alarm-123456 alarm-system 123 - - type=zone_tamper zone=3 user=0 data=0 value=1650
```

## Support Information

When reporting issues, include:
1. ESP32 variant and module
2. Firmware version (from web UI)
3. Hardware configuration (expansors, RTC, sensors)
4. Steps to reproduce
5. Serial log output
6. Crash dump if applicable
7. Network topology