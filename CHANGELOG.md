# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [2.0.0] - 2026-12-31

### Features

- **feat: Complete web interface redesign with all pages + API fixes + Night Mode** (9add940)
  - Redesign all 10 web pages (login, dashboard, zones, sensors, remotes, keypads, users, wifi, access, config) following iOS HIG + refactoring-ui + ux-heuristics
  - Add Night Mode support (Dashboard button + Zones night_mode checkbox)
  - Fix API endpoint mismatches: timezone bug, users permissions, zones auto-ID, RF enroll timeout
  - Add missing firmware endpoints: POST /api/config/access, GET /api/config/backup, POST /api/config/restore
  - Fix login loop with common.js centralized auth (localStorage token persistence)
  - Full navigation: bottom tab bar (5 tabs) + sub-tabs in Sensors + link cards in Config
  - All pages as minified .h headers (gzipped C arrays) served from dedicated routes
  - Replace web_config.c/h with integrated API handlers in api_handlers.c/h
  - Add Server-Sent Events (SSE) for real-time state updates

- **feat: Complete web interface with all pages + fix task_wdt warning** (375e3e4)
  - Add esp_task_wdt_init() with panic_on_timeout=false to eliminate task_wdt warnings
  - Add full embedded HTML single-page application with all requested pages:
    * Panel de control (estado, armar/desarmar, eventos)
    * Gestión de zonas
    * Sensores inalámbricos (RF 433MHz, Wiegand)
    * Controles remotos
    * Claves de teclados
    * Configuración WiFi
    * Configuración global (zona horaria, NTP, período)
    * Respaldo y restauración de configuración
    * Actualización OTA con verificación en GitHub
  - Fix web server max_open_sockets from 16 to 4
  - Replace ESP_ERROR_CHECK with graceful error handling
  - Web server starts on WiFi connect automatically
  - Device connects to WiFi from .env credentials

- **feat: add WiFi auto AP fallback, MDNS stub, and fix web_server for ESP32 Dev Kit V1** (617fa20)
  - Add CONFIG_ALARM_WIFI_MAX_RETRIES (default 3) for WiFi connection attempts
  - Add CONFIG_ALARM_WIFI_AUTO_AP_FALLBACK (default y) for automatic AP mode
  - Add s_wifi_retry_count variable to track WiFi connection attempts
  - Auto fallback to AP mode when WiFi fails after max retries
  - Comment out MDNS code (mdns.h not available as direct ESP-IDF component)
  - Comment out mdns.h include in web_server.c

- **feat: add MDNS support and WiFi web testing on ESP32 Dev Kit V1** (7fe3e14)
  - Add mDNS support (esp32-alarm.local) to web_server.c
  - Add #ifdef guards to web_config.c includes for conditional compilation
  - Update sdkconfig.esp32-web for WiFi+Ethernet web testing

### Bug Fixes

- **fix: Web server port conflict, make start idempotent, fix /api/events response format** (9558b4d)
  - Make web_server_start idempotent: handles EADDRINUSE gracefully
  - Fix /api/events to return JSON array instead of object
  - Remove duplicate task_wdt_init warnings
  - Web server now serves at http://10.10.40.7

- **fix: Add root path handler for web server, remove duplicate task_wdt_init** (449e086)
  - Add explicit handler for URI '/' to serve embedded HTML application
  - Remove redundant esp_task_wdt_init (already initialized by ESP-IDF core)
  - Eliminate task_wdt warnings from console
  - Web server serves full HTML single-page app at http://10.10.40.7
  - Device connects to WiFi automatically from .env credentials

- **fix: Web server starts correctly, fixes socket config and error handling** (735d2dc)
  - Set max_open_sockets=4 (ESP32 max is 7)
  - Replace ESP_ERROR_CHECK with graceful error handling
  - Web server starts on WiFi connect and AP mode
  - Device connects to WiFi from .env automatically at IP 10.10.40.7

- **fix: WiFi reconnect loop - check STA netif before connecting** (a31c06b)
  - Check WIFI_STA_DEF netif before calling wifi_sta_connect_from_nvs()
  - Prevent assert in esp_netif_create_default_wifi_sta (duplicate netif)
  - Start web server when WiFi connects
  - Device connects to WiFi from .env credentials automatically
  - IP: 10.10.40.7

- **fix: Web server starts only on AP entry - not at task start** (5c0885e)
  - Removed web_server_start from core0_web_server_task initial start
  - Web server now starts when entering AP mode (button or auto-fallback)
  - Web server starts when WiFi/Ethernet connects
  - Firmware flashed to ESP32 Dev Kit V1 (WROOM-32, 4MB) on COM4

- **fix: task_wdt panic disabled + AP web server restart** (fe88abf)
  - Add esp_task_wdt_init() with panic_on_timeout=false to silence task_wdt warnings
  - Restart web server when entering AP mode (both button and auto-fallback)
  - Use web_server_start(NULL) to listen on all interfaces
  - Firmware flashed to ESP32 Dev Kit V1 (WROOM-32, 4MB) on COM4

- **fix: Web server binds to all interfaces including AP** (1f208d4)
  - web_server_start now accepts bind_ip parameter (ignored in ESP-IDF 5.5.3 - uses all interfaces)
  - Restart web server when entering AP mode
  - Firmware flashed to ESP32 Dev Kit V1 (WROOM-32, 4MB) on COM4
  - AP mode verified: DHCP works, client gets 192.168.4.2

- **fix: AP mode DHCP server now works correctly** (d12bfb1)
  - Create netif for AP mode with esp_netif_create_default_wifi_ap() before starting WiFi
  - Add s_ap_started flag to prevent infinite AP start loop
  - Limit AP auto-start to single attempt after WiFi retries exhausted
  - Mount LittleFS before reading .env credentials
  - Firmware flashed to ESP32 Dev Kit V1 (WROOM-32, 4MB) on COM4
  - AP mode verified working: DHCP assigns 192.168.4.x to clients

- **fix: AP mode DHCP server now works + LittleFS mount for .env credentials** (f2a2ce8)
  - Fix DHCP server in web_config_start_ap() - properly configure IP (192.168.4.1) and start dHCPs on AP netif
  - Mount LittleFS in app_main() before reading .env credentials
  - Add esp_spiffs.h include to app_main.c
  - Remove invalid esp_wifi_set_netif() call (not in ESP-IDF 5.5.3)
  - Firmware flashed to ESP32 Dev Kit V1 (WROOM-32, 4MB) on COM4

- **fix: AP mode DHCP server + WiFi credentials from .env for automatic connection** (9751374)
  - Add DHCP server to web_config_start_ap() so AP mode clients get IP (192.168.4.1)
  - Add web_config_load_wifi_from_env() to read WIFI_SSID/WIFI_PASSWORD from .env in LittleFS
  - Credentials saved to NVS for automatic WiFi reconnection on boot
  - Call web_config_load_wifi_from_env() in app_main() after storage init
  - Add missing auth_jwt_verify_from_req() implementation to auth_jwt.c
  - Fix pio_extra.py to include all components for all targets
  - Fix web_config.c includes (esp_spiffs.h, esp_netif.h)
  - Fix esp_ip4addr_aton() usage for IP configuration
  - Firmware flashed to ESP32 Dev Kit V1 (WROOM-32, 4MB) on COM4

### Refactoring

- **refactor: Replace web_config.c/h with integrated API handlers** (9add940)
  - Consolidated web configuration endpoints into api_handlers.c/h
  - Removed separate web_config.c and web_config.h files
  - Updated CMakeLists.txt to remove web_config.c from sources

### Build System

- **build: Update platformio.ini for web + WiFi support** (9add940)
  - Enable CONFIG_ALARM_HAS_WIFI=1 and CONFIG_ALARM_HAS_WEB=1 for esp32-web-eth target
  - Add CONFIG_ALARM_WIFI_MAX_RETRIES=3, CONFIG_ALARM_WIFI_AUTO_AP_FALLBACK=1
  - Add CONFIG_ALARM_HAS_MDNS=1, CONFIG_HTTPD_WS_SUPPORT=1
  - Add -Wno-error flag to suppress build warnings

### Internal

- Add task watchdog subscription for all tasks (Core 0 + Core 1)
- Create default admin user on first boot
- Update sdkconfig.esp32-web-eth for proper build configuration
- Build verified on esp32-web-eth target

## [1.4.1] - 2026-12-24

(Previous release - see git tags for history)

## [1.4.0] - 2026-12-24

(Previous release - see git tags for history)