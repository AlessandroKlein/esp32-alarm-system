# ESP32 Alarm System - Claude Code Guidelines

## Project Overview
ESP32-based alarm system with dual-core architecture (Core 0: Network/Storage, Core 1: Alarm Critical). Uses ESP-IDF 5.5.3 via PlatformIO.

## Key Commands
- `platformio run` - Build project
- `platformio run --target sdkconfig` - Regenerate sdkconfig
- `git status --short` - Check modified files
- `git diff --stat` - Show change summary

## Build System Quirks
- **ESP-IDF 5.x component registration**: Use `REQUIRES` for public deps, `PRIV_REQUIRES` for private deps
- **Include paths**: Relative to component root, use `INCLUDE_DIRS "."` for local headers
- **Driver dependencies**: `driver` component must be in `REQUIRES` for SPI/I2C/GPIO headers
- **Missing headers**: ESP-IDF 5.x moved some headers; check component `include/` directories

## Common Fixes Applied
- `ets_delay_us` → `esp_rom_delay_us` (deprecated in ESP-IDF 5.x)
- `LEDC_HIGH_SPEED_MODE` → `LEDC_LOW_SPEED_MODE` (S3 doesn't support high speed)
- Add `stdbool.h` for `bool` type in C files
- Add `sys/time.h` for `settimeofday()` and `time()`
- Add `time.h` for `struct tm`, `mktime()`, `localtime_r()`
- Rename function parameters conflicting with standard functions (e.g., `time` → `time_out`)

## Component Patterns
- **Kconfig**: Use independent `config` options (not `if/endif` blocks) for mutually inclusive features
- **CMakeLists**: `REQUIRES driver` for SPI/I2C/GPIO; `PRIV_REQUIRES freertos` for internal use
- **Headers**: Add `stdbool.h` before `bool` usage; include `esp_http_server.h` for `httpd_req_t`

## Storage
- Use SPIFFS (partition "littlefs") instead of LittleFS (not in ESP-IDF 5.x core)
- `esp_vfs_spiffs_register()` with `esp_vfs_spiffs_conf_t`
- Partition CSV: `littlefs, data, spiffs, 0x3D0000, 0x200000`

## RTC Drivers
- ESP32-S3 has no native Ethernet MAC - use W5500 SPI Ethernet
- RTC SPI pins need explicit Kconfig options (CLK, MOSI, MISO, CS)
- DS1302 uses 3-wire SPI (shared MOSI/MISO)

## Web Interface
- API handlers need `esp_http_server.h` for `httpd_req_t`
- Add `stdbool.h` to headers using `bool`
- Headers: `mqtt_ha.h`, `credential_security.h`, `web_config.h`, `auth_jwt.h` need `stdbool.h`

## Configuration
- Centralized in `include/config_master.h` - single source of truth for pins/features
- `config_master.h` maps `ALARM_USE_*` → `CONFIG_ALARM_*`
- Pin validation via `_Static_assert` in config_master.h

## NVS
- Disable `CONFIG_NVS_ENCRYPTION` if HMAC eFuse block not configured
- `nvs_flash` required in `PRIV_REQUIRES` for NVS operations

## Testing
- Build with `platformio run` - check for `fatal error:` and `error:`
- Core components that should build: `alarm_core`, `expansor_spi`, `sensor_interface`, `comm_protocols`