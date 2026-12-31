# ESP32 Alarm System v2.0.0

**Release Date:** 2026-12-31  
**Commit:** `9add94028e141cfb411520dec784200b146f7c1b`  
**Build:** PlatformIO + ESP-IDF 5.5.3 (espressif32@6.13.0)  
**Target:** ESP32 Dev Module (4MB Flash, 320KB RAM)

---

## 🎉 Major Release — Complete Web Interface Redesign

This release delivers a complete overhaul of the web interface with all 10 pages redesigned, Night Mode support, API fixes, and robust WiFi/AP handling.

---

## ✨ New Features

### Complete Web Interface Redesign (All 10 Pages)
| Page | Description |
|------|-------------|
| **Login** | Modern auth with JWT, localStorage token persistence |
| **Dashboard** | System status, arm/disarm controls, real-time events via SSE, Night Mode toggle |
| **Zones** | Full CRUD with night_mode checkbox for Night Mode exemptions |
| **Sensors** | RF 433MHz & Wiegand enrollment, sub-tabs for organization |
| **Remotes** | Remote control management with enrollment |
| **Keypads** | Keypad code management |
| **Users** | User management with permission bitmasks |
| **WiFi** | STA/AP configuration, credentials from `.env` |
| **Access** | Web access mode control (AP only, Ethernet only, Both) |
| **Config** | Global settings (timezone, NTP, backup/restore, OTA) |

### Design Standards Applied
- **iOS Human Interface Guidelines** — native feel, consistent spacing, semantic colors
- **Refactoring UI** — visual hierarchy, reduced clutter, purposeful motion
- **UX Heuristics** — discoverability, error prevention, feedback, efficiency

### Night Mode Support
- Dashboard button to toggle Night Mode
- Zones with `night_mode` checkbox exempt sensors during sleep hours
- Prevents false alarms from bedroom presence sensors or open windows at night

### Navigation
- **Bottom tab bar** (5 tabs): Dashboard, Zones, Sensors, Users, Config
- **Sub-tabs in Sensors**: RF 433MHz, Wiegand, RF Enroll
- **Link cards in Config**: WiFi, Access, Backup/Restore, OTA

### Technical Architecture
- All pages as **minified .h headers** (gzipped C arrays via `gzip + xxd -i`)
- Served from dedicated routes: `/page/login`, `/page/dashboard`, etc.
- **Server-Sent Events (SSE)** for real-time state updates (max 8 clients)
- Centralized auth in `common.js` with localStorage token persistence (fixes login loop)

---

## 🔧 API Fixes & New Endpoints

| Endpoint | Method | Description |
|----------|--------|-------------|
| `/api/config/access` | POST | Set web access mode (AP/Ethernet/Both) |
| `/api/config/backup` | GET | Download full config backup (JSON) |
| `/api/config/restore` | POST | Restore config from backup |
| `/api/config/wifi` | GET | Get WiFi configuration |
| `/api/config/wifi/ap` | POST | Save AP credentials |
| `/api/config/wifi/sta` | POST | Save STA credentials |
| `/api/zones` | POST | Auto-generate zone ID (was manual) |
| `/api/sensors/rf/enroll` | POST | Extended timeout (30s) for RF enrollment |
| `/api/users` | POST/GET | Fixed permissions bitmask handling |

### Fixed Bugs
- **Timezone bug** — Proper TZ string handling in config
- **Users permissions** — Correct bitmask read/write
- **Zones auto-ID** — Server assigns next available ID
- **RF enroll timeout** — Extended from 10s to 30s
- **Login loop** — `common.js` now persists JWT in localStorage, checks validity on load

---

## 🐛 Bug Fixes (Since v1.4.1)

| Commit | Description |
|--------|-------------|
| 9558b4d | Web server idempotent start, fix `/api/events` JSON array response |
| 449e086 | Root path handler for SPA, remove duplicate task_wdt_init |
| 735d2dc | Socket config fixes, graceful error handling, max_open_sockets=4 |
| a31c06b | WiFi reconnect loop fix — check STA netif before connect |
| 5c0885e | Web server starts only on AP entry, not at task start |
| fe88abf | task_wdt panic disabled, AP web server restart |
| 1f208d4 | Web server binds all interfaces including AP |
| d12bfb1 | AP mode DHCP works correctly, prevent infinite start loop |
| f2a2ce8 | AP DHCP + LittleFS mount for `.env` credentials |
| 9751374 | AP DHCP + WiFi from `.env` auto-connect, NVS persistence |
| 617fa20 | WiFi auto AP fallback (3 retries), MDNS stub |
| 7fe3e14 | mDNS support (esp32-alarm.local) |

---

## 🏗️ Internal Improvements

- **Task Watchdog** — All tasks (Core 0 + Core 1) now subscribed to ESP Task WDT
- **Default Admin User** — Created on first boot if no users exist
- **Consolidated Code** — Removed `web_config.c/h`, merged into `api_handlers.c/h`
- **Build Config** — Updated `platformio.ini` and `sdkconfig.esp32-web-eth`

---

## 📦 Build Artifacts

| File | SHA256 | Size |
|------|--------|------|
| `firmware.bin` | `8b2be2b3661e2f1986778030d30b2a420663b08a0002ea2306e56f7cd81c990c` | 982,816 bytes |
| `bootloader.bin` | `7879aa2daa666c68ca8eec9828ba7a370b79ac2e77645b79d66741f9128cdb8c` | 26,528 bytes |
| `partitions.bin` | `a099416b15b778bcdd3e1b19af44a186caaaf25cbed03e23e3b00de5e716261a` | 3,072 bytes |

### Memory Usage
- **RAM:** 25.5% (83,476 / 327,680 bytes)
- **Flash:** 62.5% (982,405 / 1,572,864 bytes)

---

## 🚀 Installation

### Flash via PlatformIO
```bash
platformio run --target upload --environment esp32-web-eth
```

### Flash via esptool (manual)
```bash
# Bootloader @ 0x1000
esptool.py --chip esp32 --port COM4 write_flash 0x1000 bootloader.bin

# Partitions @ 0x8000
esptool.py --chip esp32 --port COM4 write_flash 0x8000 partitions.bin

# App @ 0x10000
esptool.py --chip esp32 --port COM4 write_flash 0x10000 firmware.bin
```

### WiFi Configuration
Create `.env` file on LittleFS (or use AP mode to configure):
```ini
WIFI_SSID=your_network
WIFI_PASSWORD=your_password
```

Device will:
1. Try STA connection (3 retries by default)
2. Auto-fallback to AP mode (`192.168.4.1`, SSID: `ESP32-Alarm-Setup`)
3. Configure via web UI at `http://192.168.4.1` or `http://esp32-alarm.local` (mDNS)

---

## 📋 Manual Release Commands

```bash
# 1. Create annotated tag
git tag -a v2.0.0 -m "Release v2.0.0"

# 2. Push tag (triggers CI release workflow if configured)
git push origin v2.0.0

# 3. Or create GitHub Release manually via UI using RELEASE_NOTES.md
```

---

## 🔗 Links

- **Repository:** https://github.com/AlessandroKlein/esp32-alarm-system
- **Issues:** https://github.com/AlessandroKlein/esp32-alarm-system/issues
- **Full Changelog:** [CHANGELOG.md](CHANGELOG.md)