# ESP32 Alarm System - Developer Guide

## Adding New Zone Types

1. Add to `zone_type_t` enum in `alarm_types.h`
2. Add string name in `zone_type_to_string()` in `zone_response.c`
3. Add default response mapping in `s_response_matrix` in `zone_response.c`
4. Update web UI zone type dropdown

## Adding New Communication Protocols

1. Create component in `components/comm_protocols/`
2. Add Kconfig options for enable/disable
3. Implement init/poll/deinit functions
3. Register in `comm_protocols/CMakeLists.txt`
4. Add event forwarding to `g_alarm_event_queue`
5. Update web UI for configuration

## Adding New Expansor Types

1. Add type to `expansor_type_t` in `expansor_spi.h`
2. Create driver file (e.g., `expansor_newtype.c`)
3. Implement init/read/write functions
4. Add detection in `expansor_spi_auto_detect()`
5. Add polling in `expansor_spi_poll_all()`
6. Register in `expansor_spi/CMakeLists.txt`

## Adding New RTC Drivers

1. Create `rtc_newdriver.c` in `components/rtc_driver/`
2. Implement `rtc_driver_t` interface:
   - `init()`
   - `get_time()`
   - `set_time()`
   - `get_temp()`
   - `is_running()`
   - `lost_power()`
3. Add to `rtc_abstraction.c` selection logic
4. Add Kconfig option
5. Register in `rtc_driver/CMakeLists.txt`

## Custom Siren Patterns

Add to `siren_pattern_step_t` arrays in `siren_control.c`:

```c
static const siren_pattern_step_t s_pattern_custom[] = {
    {200, 200},  // 2 short beeps
    {200, 200},
    {1000, 2000}, // long pause
    {0, 0}       // end
};
```

Then add pattern enum and case in `siren_control_start()`.

## Event System

### Adding New Event Types

1. Add to `event_type_t` enum in `alarm_types.h`
2. Add string in `event_type_to_string()` in `log_forwarder.c`
3. Add to web UI event filter
4. Update HA discovery if needed

### Event Flow

```
Source (Zone, User, System) 
    │
    ▼
Create alarm_event_t
    │
    ▼
xQueueSend(g_alarm_event_queue) ───► Core 0
    │                                    │
    ▼                                    ▼
State Machine (Core 1)           Log Buffer / MQTT / Syslog / Webhook
```

## Building Custom Firmware

### Prerequisites

- ESP-IDF v5.x
- Python 3.8+
- Git

### Build Commands

```bash
# Set target
export IDF_TARGET=esp32s3

# Configure
idf.py menuconfig

# Build
idf.py build

# Flash
idf.py -p /dev/ttyUSB0 flash monitor

# Build all targets
for t in esp32 esp32s2 esp32s3 esp32c6 esp32h2 esp32p4; do
    idf.py -DIDF_TARGET=$t build
done
```

### Custom Board Variant

1. Define `BOARD_VARIANT_MYBOARD` in CMakeLists.txt or via `-D`
2. Add pin mappings in `board_config.h` under `#elif defined(BOARD_VARIANT_MYBOARD)`
3. Build with `-DBOARD_VARIANT_MYBOARD`

## Testing

### Unit Tests (Host)

```bash
cd test/unit
cmake -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
./build/alarm_state_machine_test
```

### Integration Tests (Target)

```bash
idf.py -DIDF_TARGET=esp32s3 build
idf.py -p /dev/ttyUSB0 flash monitor
# Unity tests run automatically on boot
```

### Static Analysis

```bash
# Cppcheck
cppcheck --enable=all --std=c11 --suppress=missingIncludeSystem .

# Clang-tidy
run-clang-tidy.py -p build

# ESP-IDF clang
idf.py clang-check
```

## Debugging

### JTAG Debugging

1. Connect ESP-Prog or similar
2. OpenOCD: `openocd -f board/esp32-wrover-kit-3.3v.cfg`
3. GDB: `riscv32-esp-elf-gdb build/esp32-alarm-system.elf`
4. Target: `target remote :3333`

### Logging

Enable verbose logging in `menuconfig`:
- Component config → Log output → Default log verbosity → Debug
- Component config → Alarm System → Verbose Debug Logging

### Crash Analysis

```bash
# Decode backtrace
idf.py coredump-info build/coredump.bin

# Or use espcoredump.py
python $IDF_PATH/components/espcoredump/espcoredump.py info_corefile build/esp32-alarm-system.elf build/coredump.bin
```

## Performance Optimization

### Reducing RAM Usage

- Disable PSRAM if not needed: `CONFIG_ALARM_HAS_PSRAM=n`
- Reduce `CONFIG_ALARM_MAX_ZONES`
- Reduce `CONFIG_ALARM_LOG_INDEX_CACHE_SIZE`
- Use LittleFS instead of SPIFFS (already default)

### Reducing Flash Usage

- Disable unused protocols in Kconfig
- Disable HTTPS if not needed: `CONFIG_ALARM_HTTPS_ENABLE=n`
- Compress web assets (gzip already used)
- Reduce `CONFIG_ALARM_LOG_SIZE_KB`

### CPU Optimization

- Pin critical tasks to Core 1
- Use appropriate task priorities
- Minimize ISR work (defer to tasks)
- Use FreeRTOS queues for inter-core communication

## Security Hardening

### Production Checklist

- [ ] Change default admin password
- [ ] Use strong JWT secret (generate 32 random bytes)
- [ ] Enable HTTPS with valid certificate
- [ ] Enable signed OTA: `CONFIG_ALARM_OTA_SIGNED=y`
- [ ] Disable debug logging: `CONFIG_ALARM_DEBUG_VERBOSE=n`
- [ ] Enable brownout detector
- [ ] Enable task watchdog
- [ ] Use secure boot (ESP-IDF feature)
- [ ] Use flash encryption (ESP-IDF feature)
- [ ] Set strong MQTT passwords
- [ ] Configure firewall for device

### Key Management

Store secrets in NVS encrypted partition:
```bash
# Enable NVS encryption
CONFIG_NVS_ENCRYPTION=y
```

## Porting to New Targets

### Adding New ESP32 Variant

1. Add target detection in `board_config.h`
2. Create `sdkconfig.<target>` with appropriate defaults
3. Add target to CI build matrix
4. Test all peripherals (CAN, WiFi, BT, etc.)
5. Update documentation tables

### Non-ESP32 Ports

The architecture is ESP32-specific due to:
- Dual-core FreeRTOS SMP
- TWAI (CAN) controller
- ESP-IDF components (NVS, LittleFS, etc.)
- Hardware peripherals (LEDc, SPI, I2C)

Porting would require HAL abstraction layer.

## Coding Standards

### Style

- Follow ESP-IDF style guide
- 4-space indentation
- snake_case for functions/variables
- UPPER_CASE for macros/enums
- Prefix with component: `alarm_`, `zone_`, `expansor_`, etc.

### Error Handling

- Always check return values
- Use `ESP_ERROR_CHECK()` for critical operations
- Return `esp_err_t` from public functions
- Log errors with `ESP_LOGE(TAG, ...)`

### Memory

- Prefer stack allocation for small buffers
- Use `malloc`/`free` for large/variable data
- Free resources in reverse order of allocation
- Check for NULL after allocation

### Concurrency

- Use mutexes for shared state
- Keep critical sections short
- Prefer queues over shared memory
- Use atomic operations for simple flags

## Contributing

1. Fork repository
2. Create feature branch
3. Write tests for new functionality
4. Ensure all tests pass
5. Update documentation
6. Submit PR with clear description