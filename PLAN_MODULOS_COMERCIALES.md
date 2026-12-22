# Plan: Módulos Comerciales RF 433 / CAN / RS-485

**Estado:** En curso — pausa y retomar mediante este archivo.
**Proyecto:** esp32-alarm-system (H:/esp32-alarm-system)
**Idioma del código/comentarios:** español (REGLAS-MAESTRO §1.1)

---

## Contexto ya verificado (no re-leer)

- Build: PlatformIO + ESP-IDF, `default_envs = esp32s3`, `extra_scripts = pre:scripts/pio_extra.py`
- Punto único de configuración: `include/config_master.h` (feature flags `ALARM_USE_*`, pines `ALARM_PIN_*`, mapeo a `CONFIG_ALARM_*`, validaciones `#error` y `_Static_assert` al final)
- Componente existente: `components/comm_protocols/` con `rf_433.c/.h`, `can_bus.c/.h`, `rs485_modbus.c/.h`, `wiegand.c/.h`
- `components/comm_protocols/CMakeLists.txt` registra todos los `.c` del componente (se compilan siempre; la exclusión es vía `#if CONFIG_ALARM_HAS_*` dentro de cada archivo y en `app_main.c`)
- `components/comm_protocols/Kconfig`: menú "Communication Protocols"; RF tiene un `choice` (CC1101 vs Simple OOK); CAN y RS485 son `if CONFIG_ALARM_HAS_CAN/RS485`
- `main/app_main.c`: inicializa condicionalmente `can_bus_init()`, `rs485_modbus_init()`, `rf_433_init()`, `wiegand_init()` según `CONFIG_ALARM_HAS_*`
- `include/board_config.h`: mapea pines desde `CONFIG_ALARM_*` y defines de target; incluye `config_master.h`
- Reglas maestras: `REGLAS-MAESTRO-DESARROLLO.md` (§3.2 guards de compilación condicional, §5.1 feature flags, §5.2 punto único de configuración, §5.3 bloqueo de pines en producción, §4.2 colisiones de pines)

---

## Requerimiento del usuario

1. **RF 433 MHz** — agregar todos estos módulos comerciales, pero solo uno habilitado a la vez:
   - Módulo De Chip Receptor RF de 433 MHz WL700
   - SYN480R / RXB6
   - Módulo Transceptor Inalámbrico CC1101 con Antena SMA
   - Ebyte CC1101 Wireless Transceiver E07-M1101D-SMA
   - CC1101 433MHz Data Transceiver Module
   - SYN480R RF Receiver Module 433MHz Superheterodyne
   - RXB61 433MHz Wireless Receiver Module

2. **CAN bus** — chips recomendados, solo uno a la vez:
   - Waveshare SN65HVD230 CAN
   - CJMCU-1051 TJA1051 CAN Transceiver Module
   - Bitrate: 50 kbps o 100 kbps

3. **RS-485** — solo uno a la vez:
   - SIT3088E
   - MAX3485
   - SN65HVD75
   - ADM2483BRWZ
   - TD501D485H
   - Baudrate Modbus: 9600 / 19200 bps

---

## Diseño de implementación

### Principio: "uno activo a la vez"

Cada familia (RF, CAN, RS485) ya tiene su `ALARM_USE_*` maestro. Se agregarán sub-flags `ALARM_USE_<FAMILIA>_<MODULO>` con validación `#error` si se activan más de uno por familia, y fallback por defecto (primero de la lista) si `ALARM_USE_<FAMILIA>` está en 1 pero ningún sub-módulo seleccionado.

### Archivos a modificar

| Archivo | Cambio |
|---------|--------|
| `include/config_master.h` | Agregar sub-flags RF/CAN/RS485, pines específicos por transceptor, validaciones `#error` de exclusión mutua y colisiones, mapeo a `CONFIG_ALARM_*` |
| `components/comm_protocols/Kconfig` | Agregar `choice` de hardware por familia con rango de pines y bitrates |
| `components/comm_protocols/CMakeLists.txt` | Posiblemente agregar archivos nuevos de driver (si se crean) |
| `components/comm_protocols/rf_433.c` | Abstraer inicialización por módulo (CC1101 SPI vs WL700/SYN480R/RXB6 GPIO-interrupt) |
| `components/comm_protocols/can_bus.c` | Soportar selección de transceptor CAN (SN65HVD230 vs TJA1051) — principalmente documentar pines; el driver TWAI es interno al ESP32 |
| `components/comm_protocols/rs485_modbus.c` | Soportar selección de transceptor RS485 (MAX3485 etc.) — driver UART es interno |
| `main/app_main.c` | Ya condiciona por `CONFIG_ALARM_HAS_*`; no cambia salvo agregar logs de qué transceptor se usó |

### Nuevos pines a centralizar en config_master.h

- RF: `ALARM_PIN_RF_DATA` (GPIO de datos para módulos simples WL700/SYN480R/RXB6/RXB61), `ALARM_PIN_RF_SDA`/`ALARM_PIN_RF_SCL` si aplica
- CAN: `ALARM_PIN_CAN_STBY` (standby del transceptor), opcional
- RS485: ya tiene TX/RX/DE_RE; agregar `ALARM_PIN_RS485_VCC` o `ALARM_PIN_RS485_RE` si es necesario

### Bitrates / velocidad

- CAN: `CONFIG_ALARM_CAN_BITRATE` rango 50000 / 100000 (ajustar Kconfig `range 125000 1000000` actual → permitir 50000)
- RS485: `CONFIG_ALARM_RS485_BAUDRATE` 9600 / 19200 (ya soporta rango 1200-115200)

---

## Tareas pendientes (orden)

1. [ ] Editar `include/config_master.h`: sub-flags RF (WL700, SYN480R, RXB6, CC1101, EBYTE_E07, CC1101_SMA, RXB61), sub-flags CAN (SN65HVD230, TJA1051), sub-flags RS485 (SIT3088E, MAX3485, SN65HVD75, ADM2483BRWZ, TD501D485H); pines; validaciones `#error`; mapeo `CONFIG_ALARM_*`
2. [ ] Editar `components/comm_protocols/Kconfig`: `choice` por familia, bitrates CAN 50k/100k, baudrates RS485
3. [ ] Editar `components/comm_protocols/rf_433.c`: soporte GPIO-interrupt para receptores simples (WL700/SYN480R/RXB6/RXB61) además de CC1101 SPI
4. [ ] Editar `components/comm_protocols/can_bus.c`: log/selección de transceptor CAN
5. [ ] Editar `components/comm_protocols/rs485_modbus.c`: log/selección de transceptor RS485
6. [ ] Verificar compilación (chequeo estático; no hay toolchain ESP-IDF confirmado en esta máquina)

---

## Notas de arquitectura

- CC1101 (SPI) es un transceptor completo: necesita CS, GDO0 (IRQ), GDO2 opcional, y usa el bus SPI compartido con expansor/RTC.
- WL700 / SYN480R / RXB6 / RXB61 son receptores simples de datos (GPIO): solo un pin de datos con interrupción; decodificación por software (patrones de pulso).
- CAN y RS485 transceivers son de nivel físico: el ESP32 usa TWAI (CAN) y UART (RS485) internamente; el transceptor solo necesita pines de control (STBY, DE/RE) y los pines TX/RX ya existen.
- La regla de "solo uno a la vez" se aplica por familia; se pueden usar RF + CAN + RS485 simultáneamente (familias distintas), pero solo un transceptor de cada familia.

---

## Archivo de reanudación

Cuando se retome, continuar desde la tarea 1 (config_master.h) y marcar las completadas. No repetir lecturas ya hechas.