# Plan: Expansores y Soporte EOL (Fin de Línea)

**Estado:** Inicio — pausa y retomar mediante este archivo.
**Proyecto:** esp32-alarm-system (H:/esp32-alarm-system)
**Idioma:** español

---

## Contexto ya verificado

- `components/sensor_interface/zone_manager.c/.h`: gestiona zonas, estados EOL, expansor_id, adc_channel, gpio_pin
- `components/sensor_interface/eol_adc.c/.h`: lectura ADC EOL/DEOL para MCP3008/MCP3208/ADS1115, decodificación de voltaje a estado
- `components/expansor_spi/expansor_spi.c/.h`: gestión genérica de expansores SPI (MCP23S17, MCP3008, MCP3208, MAX31855), límite CONFIG_ALARM_MAX_EXPANSORS=8
- `components/expansor_spi/expansor_mcp23s17.c`: driver MCP23S17 GPIO SPI
- `components/expansor_spi/expansor_mcp3008.c`: driver MCP3008/MCP3208 ADC SPI
- `components/expansor_spi/CMakeLists.txt`: registra expansor_spi.c, mcp23s17.c, mcp3008.c, max31855.c
- `components/expansor_spi/Kconfig`: opciones para MCP23S17, MCP3008/3208, MAX31855
- `include/config_master.h`: ALARM_USE_EXPANSOR_SPI, pines SPI, ALARM_MAX_EXPANSORS, mapeo a CONFIG_ALARM_*
- `main/CMakeLists.txt`: REQUIRES incluye expansor_spi, sensor_interface
- `main/app_main.c`: inicializa expansor_spi_init() y zone_manager_init()

## Requerimiento del usuario

1. **EOL por zona**: el usuario decide si cada zona usa EOL o no (EOL_MODE_NONE / SINGLE_EOL / DEOL ya existe en alarm_types.h)
2. **Expansores múltiples, simultáneos, sin exclusión mutua**:
   - MCP3008 (ADC SPI, 8 canales, 10-bit) — existe parcialmente
   - MCP3208 (ADC SPI, 8 canales, 12-bit) — existe parcialmente
   - ADS1115 (ADC I2C, 4 canales, 16-bit) — NO existe
   - MCP23S17T-E/SO (GPIO SPI) — existe parcialmente (MCP23S17)
   - MCP23017 / MCP23S17 (GPIO I2C/SPI) — MCP23S17 existe, MCP23017 NO
   - PCF8575 (GPIO I2C 16-bit) — NO existe
   - 74HC165 (shift register input SPI) — NO existe
   - 74HC595 (shift register output SPI) — NO existe
   - 74LVC138A (decoder 3-to-8 SPI) — NO existe
   - Familia SC16IS7xx (UART-I2C/SPI bridge) — NO existe
   - SC16IS750, SC16IS762, SC16IS752 — NO existen
   - NXP SC18IS606, SC18IS600, SC18IS604 (I2C-SPI bridge) — NO existen

## Diseño

### Principio: múltiples simultáneos

A diferencia de RF/CAN/RS485/Ethernet (uno activo a la vez), estos expansores se pueden usar todos a la vez, en cualquier cantidad (hasta CONFIG_ALARM_MAX_EXPANSORS).

### Arquitectura por tipo de interfaz

| Tipo | Interfaz | Driver nuevo? | Archivo |
|------|----------|---------------|---------|
| MCP3008 | SPI ADC | Ya existe | expansor_mcp3008.c |
| MCP3208 | SPI ADC | Ya existe | expansor_mcp3008.c |
| ADS1115 | I2C ADC | Sí | expansor_ads1115.c |
| MCP23S17 | SPI GPIO | Ya existe | expansor_mcp23s17.c |
| MCP23017 | I2C GPIO | Sí | expansor_mcp23017.c |
| PCF8575 | I2C GPIO | Sí | expansor_pcf8575.c |
| 74HC165 | SPI shift-in | Sí | expansor_74hc165.c |
| 74HC595 | SPI shift-out | Sí | expansor_74hc595.c |
| 74LVC138A | SPI decoder | Sí | expansor_74lvc138a.c |
| SC16IS750 | UART-I2C/SPI | Sí | expansor_sc16is750.c |
| SC16IS762 | UART-I2C/SPI dual | Sí | expansor_sc16is762.c |
| SC16IS752 | UART-I2C/SPI dual | Sí | expansor_sc16is752.c |
| SC18IS606 | I2C-SPI master | Sí | expansor_sc18is606.c |
| SC18IS600/604 | I2C-SPI master | Sí | expansor_sc18is600.c |

### Archivos a modificar

| Archivo | Cambio |
|---------|--------|
| `include/config_master.h` | Flags ALARM_USE_EXPANSOR_* por tipo, pines I2C, límites, mapeo CONFIG_ALARM_* |
| `components/expansor_spi/Kconfig` | Opciones para cada expansor (sin exclusión mutua) |
| `components/expansor_spi/CMakeLists.txt` | Agregar nuevos .c |
| `components/sensor_interface/eol_adc.c/.h` | Agregar lectura ADS1115, integración con nuevos expansores |
| `components/sensor_interface/zone_manager.c/.h` | Ya soporta expansor_id y adc_channel; verificar |
| `main/app_main.c` | Ya inicializa expansor_spi_init(); verificar que inicialice I2C expansores |

### EOL por zona

Ya existe EOL_MODE_NONE/SINGLE_EOL/DEOL en alarm_types.h y zone_config_t.eol_mode. El usuario configura por zona vía web/NVS. No se requiere cambio de flags, solo asegurar que el UI/web permita elegir.

## Tareas pendientes

1. [ ] config_master.h: flags ALARM_USE_EXPANSOR_* por tipo (sin exclusión mutua), pines I2C SDA/SCL, mapeo CONFIG_ALARM_*
2. [ ] components/expansor_spi/Kconfig: opciones para cada expansor
3. [ ] components/expansor_spi/CMakeLists.txt: agregar nuevos drivers
4. [ ] Crear expansor_ads1115.c/.h (I2C ADC)
5. [ ] Crear expansor_mcp23017.c/.h (I2C GPIO)
6. [ ] Crear expansor_pcf8575.c/.h (I2C GPIO)
7. [ ] Crear expansor_74hc165.c/.h (SPI shift-in)
8. [ ] Crear expansor_74hc595.c/.h (SPI shift-out)
9. [ ] Crear expansor_74lvc138a.c/.h (SPI decoder)
10. [ ] Crear expansor_sc16is750.c/.h, sc16is762, sc16is752 (UART bridges)
11. [ ] Crear expansor_sc18is606.c/.h, sc18is600 (I2C-SPI bridges)
12. [ ] eol_adc.c/.h: soporte ADS1115 y nuevos expansores ADC
13. [ ] main/app_main.c: inicializar expansores I2C
14. [ ] Verificación de consistencia

## Notas

- Los expansores SPI comparten el bus SPI del expansor existente (CLK/MISO/MOSI), cada uno con su propio CS.
- Los expansores I2C usan un bus I2C separado (pines dedicados en config_master.h).
- Cada expansor se registra con expansor_add() o equivalente, obteniendo un expansor_id (1-8).
- Las zonas mapean a expansor_id + canal/pin vía zone_config_t.

## Teclados Wiegand (agregado)

El usuario quiere teclados Wiegand con todas las características:
- Teclado numérico, RFID, pantalla, huella dactilar
- Protocolos Wiegand (26/34/37/42/50 bits)
- Traductores de nivel de voltaje: 74LVC244, 74AHCT125, SN74LVC2G14
  (para bajar 5V/12V del teclado a 3.3V del ESP32)

### Archivos a modificar
| Archivo | Cambio |
|---------|--------|
| `include/config_master.h` | Flags ALARM_USE_WIEGAND_KEYPAD_*, pines D0/D1, pines traductores de nivel, ALARM_USE_LEVEL_SHIFTER_* |
| `components/comm_protocols/wiegand.c` | Soporte teclado con características, detección de tipo de dispositivo |
| `components/comm_protocols/wiegand.h` | Nuevos tipos de dato para teclado (RFID, huella, pantalla) |
| `main/app_main.c` | Ya inicializa wiegand_init(); verificar |

### Teclados soportados
- Teclado numérico Wiegand básico
- Teclado + RFID (125kHz/13.56MHz)
- Teclado + pantalla LCD/OLED
- Teclado + huella dactilar
- Teclado + RFID + pantalla + huella (todo integrado)

### Traductores de nivel
- 74LVC244: buffer 8-bit, 3.3V tolerant, para D0/D1
- 74AHCT125: buffer quad con 3-state, para isolación
- SN74LVC2G14: Schmitt trigger inverter, para limpieza de señal

## Archivo de reanudación

Continuar desde tarea 1 al retomar.