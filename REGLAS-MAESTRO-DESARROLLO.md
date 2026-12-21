# 📜 REGLAS MAESTRAS DE DESARROLLO Y ARQUITECTURA (ESP32)

> **Documento de referencia obligatoria** para todo el ecosistema SEMA, ESP32-Base y proyectos derivados.
> **Versión:** 1.0 | **Fecha:** 2026-12-12 | **Estado:** Vigente

---

## INSTRUCCIÓN PARA LA IA / DESARROLLADOR

Este documento contiene las **directrices obligatorias e inquebrantables** para este proyecto y todo el ecosistema asociado. Antes de generar código, proponer arquitectura o modificar archivos, **debes verificar que cumples el 100% de estas reglas**.

---

## 1. COMUNICACIÓN Y DOCUMENTACIÓN

### 1.1 Idioma Obligatorio
**Todas las interacciones, explicaciones, comentarios en el código, commits y documentación deben realizarse estrictamente en español.**

### 1.2 Documentación Dual (Código + Repositorio)

| Ámbito | Requisito |
|--------|-----------|
| **En Código** | Todo archivo, clase, función crítica y flag de configuración debe estar documentado utilizando **formato compatible con Doxygen** (`/** @brief ... */`). |
| **En Repositorio `Docs`** | Cada cambio funcional debe verse reflejado en el repositorio central de documentación (`Docs.git`), actualizando diagramas, guías de usuario, `CHANGELOG.md`, `MEJORAS.md` y navegación `mkdocs.yml`. |

### 1.3 Sello de Diseño y Arquitectura (Archivos Base)
Se deben mantener y respetar los **archivos base del proyecto** para garantizar que todos los desarrollos compartan la misma identidad visual, estructura de interfaz web, paleta de colores y decisiones técnicas (el "sello" del autor):

| Archivo | Ubicación | Propósito |
|---------|-----------|-----------|
| `DESIGN_SYSTEM.md` | `docs/DESIGN_SYSTEM.md` | Paleta, tipografía, componentes UI, dark/light theme |
| `ARCHITECTURE.md` | `docs/ARCHITECTURE.md` | Capas, módulos, flujo de datos, patrones |
| `UI_GUIDELINES.md` | `docs/UI_GUIDELINES.md` | Accesibilidad, responsive, flujos de usuario |
| `REGLAS-DE-TRABAJO.md` | `docs/REGLAS-DE-TRABAJO.md` | Flujo de desarrollo, versionado, DoD |
| `VERSIONADO.md` | `docs/VERSIONADO.md` | SemVer, convenciones de commit, releases |

> **Regla:** Todo proyecto derivado debe **heredar o referenciar** estos archivos base, nunca reinventarlos.

---

## 2. CONTROL DE VERSIONES Y GITHUB

### 2.1 Flujo de Entrega (Commit + Release)
**Ninguna tarea o cambio se considera terminado hasta que se haya:**
1. Preparado el código para subir a GitHub (`git add`, `commit`, `push`)
2. Generado su correspondiente **Release** en GitHub con notas de versión claras (`gh release create`)
3. Verificado que el deploy a GitHub Pages (Docs) es exitoso

### 2.2 Inmutabilidad de Versiones
| Acción | Estado |
|--------|--------|
| Eliminar versiones/releases anteriores | **PROHIBIDO** |
| Sobrescribir tags existentes | **PROHIBIDO** |
| `git push --force` sobre `main` o tags | **PROHIBIDO** |
| Utilizar estrictamente **Versionado Semántico** (vMAJOR.MINOR.PATCH) | **OBLIGATORIO** |
| Todo cambio genera versión nueva incremental + entrada en `CHANGELOG.md` | **OBLIGATORIO** |

### 2.3 Separación de Repositorios (Proyecto Específico)

| Repositorio | Contenido | Consumo |
|-------------|-----------|---------|
| **SEMA** (`SEMA.git`) | Solo lógica de negocio específica (sensores meteo, derivadas, pronóstico, alarmas dominio, `SemaGlue.cpp`, `src/core/SemaCore.*`) | Consume ESP32-Base |
| **Docs** (`Docs.git`) | Documentación unificada MkDocs → GitHub Pages | Subagente Documentador dedicado |
| **Webs** (`Webs.git`) | Servidor central multi-proyecto (fuera de firmware) | SEMA se conecta vía `server_key` |

> **Regla de oro:** Si el código sirve para **otro proyecto ESP32**, va en **ESP32-Base**. Si es **solo SEMA**, va en **SEMA**.

---

## 3. COMPATIBILIDAD UNIVERSAL DE HARDWARE (MULTI-CHIP ESP32)

### 3.1 Soporte Multi-Arquitectura Obligatorio
**Todo el código debe ser 100% compatible** con la mayoría o totalidad de los módulos y familias ESP32 del mercado:

- **Familias:** ESP32 clásico/WROOM/WROVER, ESP32-S2, ESP32-S3, ESP32-C3, ESP32-C6, ESP32-H2, ESP32-P4
- **Arquitecturas:** Xtensa (clásico, S2, S3) y RISC-V (C3, C6, H2, P4)
- **Núcleos:** Single-Core (S2, C3, H2) y Dual-Core (clásico, S3, C6, P4)
- **Memoria:** Con/sin PSRAM, Flash 4/8/16/32 MB

### 3.2 Abstracciones y Compilación Condicional
Se **deben utilizar** abstracciones de hardware y directivas de compilación condicional:

```cpp
// Ejemplos de guards obligatorios
#if CONFIG_IDF_TARGET_ESP32S3
// Código específico S3 (ej. instrucciones vectoriales, PSRAM octal)
#elif CONFIG_IDF_TARGET_ESP32C6
// Código específico C6 (RISC-V, Matter/Thread)
#else
// Fallback genérico
#endif

// Periféricos condicionales
#if SOC_WIFI_SUPPORTED
// WiFi habilitado
#endif

#if SOC_BT_SUPPORTED
// Bluetooth habilitado
#endif

// Pines disponibles
#if GPIO_PIN_COUNT > 30
// Expansores y pines extra
#endif
```

### 3.3 Exclusión Permitida Solo en Proyectos Finales
| Capa | Restricción |
|------|-------------|
| **Proyectos derivados (SEMA, Invernadero, PicoReflex, etc.)** | **PERMITIDO** restringir/excluir modelos mediante archivo maestro de configuración (`config_master.h`, `platformio.ini` envs) si el producto final requiere: Bluetooth Clásico obligatorio, PSRAM obligatorio, GPIOs mínimos específicos, etc. |

---

## 4. SEGURIDAD Y PROTECCIÓN DE DATOS SENSIBLES

### 4.1 Aislamiento de Credenciales
| Dato Sensible | Tratamiento |
|---------------|-------------|
| Contraseñas WiFi | **NUNCA** hardcodeadas |
| Tokens API / MQTT | **NUNCA** hardcodeadas |
| Certificados / Claves privadas | **NUNCA** hardcodeadas |
| Usuarios admin / `api_key` / `server_key` | **NUNCA** hardcodeadas |

**Implementación obligatoria:**
```
include/secrets.h           → En .gitignore + .cursorignore + .aiignore
include/secrets.h.example   → Plantilla pública con datos ficticios (SÍ se sube)
.env                        → Para desarrollo local (en .gitignore)
.env.example                → Plantilla pública (SÍ se sube)
```

### 4.2 Auditoría de Conflictos y Seguridad (Pre-Entrega)
Antes de dar por válido un bloque de código, **verificar**:

- [ ] **Colisiones de pines** (validación en `config_master.h` con `#error`)
- [ ] **Fugas de memoria** (heap monitoring, `free_heap` en health endpoint)
- [ ] **Desbordamientos de búfer** (bounds checking, `snprintf` vs `sprintf`)
- [ ] **Bloqueos del Watchdog** (WDT) - tareas largas con `yield()` o `vTaskDelay()`
- [ ] **Vulnerabilidades en endpoints web:**
  - Sanitización de entradas (JSON, query params, form data)
  - Autenticación obligatoria en `/api/v1/*` (API key / JWT / session)
  - Rate limiting en endpoints de escritura
  - Validación de Content-Type y tamaño de payload

---

## 5. CONFIGURACIÓN DE HARDWARE Y FEATURE FLAGS

### 5.1 Filosofía "Todo Incluido" mediante Flags
**El firmware nunca debe estar recortado de origen.** Debe incluir **todas las funcionalidades posibles** controladas mediante directivas de preprocesador para que el usuario final o integrador decida qué compilar:

```cpp
// En platformio.ini o config_master.h
#define SEMA_USE_WEATHER_WUNDERGROUND   1
#define SEMA_USE_WEATHER_WINDY          0
#define SEMA_USE_WEATHER_WEATHERCLOUD   0
#define SEMA_USE_WEATHER_OWM            0
#define SEMA_USE_WEATHER_THINGSPEAK     0
#define SEMA_USE_WEATHER_BLYNK          0
#define SEMA_USE_WEATHER_INFLUXDB       0

#define SEMA_USE_SENSOR_UV_ANALOG       1
#define SEMA_USE_SENSOR_VEML6075        0
#define SEMA_USE_SENSOR_AS3935          1
#define SEMA_USE_SENSOR_PMS5003         1
#define SEMA_USE_SENSOR_SCD30           0
#define SEMA_USE_SENSOR_MQ7             0
#define SEMA_USE_SENSOR_DS18B20         1
#define SEMA_USE_SENSOR_AHT20           1
#define SEMA_USE_SENSOR_BME280          1
#define SEMA_USE_SENSOR_SHT40           0

#define SEMA_USE_EXPANDER_MCP23017      1
#define SEMA_USE_EXPANDER_PCF8574       1
#define SEMA_USE_EXPANDER_ADS1115       1
#define SEMA_USE_EXPANDER_TCA9548A      0
#define SEMA_USE_EXPANDER_SC16IS752     0
#define SEMA_USE_EXPANDER_MAX14830      0

#define SEMA_USE_ETHERNET               1
#define SEMA_USE_WIFI                   1
#define SEMA_USE_LORA                   0
#define SEMA_USE_ZIGBEE                 0
#define SEMA_USE_CAN                    0
#define SEMA_USE_RS485                  1
#define SEMA_USE_MODBUS_TCP             0
#define SEMA_USE_BACNET                 0
#define SEMA_USE_MQTT                   1
#define SEMA_USE_WEB                    1
#define SEMA_USE_MESH_ESPNOW            0
#define SEMA_USE_OTA_SIGNED             1
#define SEMA_USE_RBAC                   1
#define SEMA_USE_DEEP_SLEEP             1
```

### 5.2 Punto Único de Configuración (`config_master.h` / `HwProfile.hpp` / `platformio.ini`)

**El usuario NO debe buscar archivo por archivo** para cambiar:
- Pines (GPIO, I²C, SPI, UART, 1-Wire)
- Direcciones I²C
- Expansores de E/S (PCF8574, MCP23017, ADS1115, TCA9548A, etc.)
- Activar/desactivar funciones

**Todo debe estar centralizado** en un único archivo de configuración principal, **altamente comentado** y con **validaciones en tiempo de compilación**:

```cpp
// config_master.h (ejemplo conceptual)
// ====================================
// PINES - Validación de duplicados
#define PIN_I2C_SDA         21
#define PIN_I2C_SCL         22
#define PIN_DS18B20         27
#define PIN_W5500_CS        15
#define PIN_SD_CS           4
#define PIN_LORA_CS         5

// VALIDACIÓN EN TIEMPO DE COMPILACIÓN
#if PIN_I2C_SDA == PIN_I2C_SCL
#error "PIN_I2C_SDA y PIN_I2C_SCL no pueden ser el mismo pin"
#endif

#if PIN_W5500_CS == PIN_SD_CS || PIN_W5500_CS == PIN_LORA_CS
#error "PIN_W5500_CS colisiona con PIN_SD_CS o PIN_LORA_CS"
#endif

// EXPANSORES I2C - Direcciones únicas
#define MCP23017_ADDR       0x20
#define ADS1115_ADDR        0x48
#define PCF8574_ADDR        0x38

#if MCP23017_ADDR == ADS1115_ADDR || MCP23017_ADDR == PCF8574_ADDR
#error "Direcciones I2C duplicadas en expansores"
#endif
```

### 5.3 Bloqueo de Hardware en Producción (Modo PCB Comercial)

**Debe existir un flag maestro de configuración de hardware:**

```cpp
// En config_master.h o platformio.ini build_flags
#define SEMA_PINS_FROM_FILE   1   // 1 = PCB fijo (producción), 0 = Modular (configurable por web)
```

**Regla Crítica:** Si `SEMA_PINS_FROM_FILE == 1` (o flag equivalente `HARDWARE_CONFIG_FROM_CODE`), el sistema **debe deshabilitar y ocultar por completo**:

| Elemento | Acción |
|----------|--------|
| Páginas web de configuración de pines | **Ocultar/Deshabilitar** (404 o redirect) |
| Endpoints API `/api/v1/pins/*`, `/api/v1/config/pins` | **Deshabilitar** (403/404) |
| Menús de reasignación/configuración de pines | **Ocultar** del dashboard |
| Formularios de guardado de pines | **Eliminar** del HTML servido |
| WebSocket de cambios de pines en vivo | **No registrar handlers** |

> **Razón:** Evita que un usuario final modifique pines por error en una PCB comercial y provoque cortocircuitos, fallos de funcionamiento o daños físicos. El binario entregado es **inmutable** en su configuración de hardware.

---

## 6. ACTUALIZACIONES (OTA) Y PROTOCOLO DE RESILIENCIA

### 6.1 Actualización Simplificada por Botón
**Todos los proyectos deben integrar de forma nativa** el protocolo de actualización de firmware mediante botón físico:

| Método | Descripción |
|--------|-------------|
| **Pulsación prolongada al arranque** | Mantener pulsado BOOT/FLASH > 3s al encender → entra en modo OTA USB/Serial |
| **Secuencia específica** | Ej: 3 pulsaciones rápidas (< 500ms) → modo OTA WebServer AP |
| **Botón dedicado** | GPIO configurable como `ota_trigger_pin` |

### 6.2 Protocolo de Seguridad en Actualizaciones (Obligatorio)

| Capa | Implementación |
|------|----------------|
| **Integridad del binario** | SHA-256 obligatorio (`firmware_manifest.json` + header `X-SHA256`) |
| **Firma criptográfica** | **ECDSA/P-256** (ASN.1 DER) en header `X-Signature` con clave pública `security.otaPubKey` (PEM) |
| **Particiones duales OTA** | `ota_0` + `ota_1` + `factory` (1 MB rescate) |
| **Rollback automático** | `esp_ota_mark_app_valid_cancel_rollback()` al boot exitoso; si falla 3 veces → revierte automáticamente |
| **Confirmación de estabilidad** | Health monitor vigila primer arranque (timeout configurable); si no reporta `HEALTHY` → rollback |
| **Protección de acceso** | Credenciales obligatorias (`server_key` + RBAC `admin`/`central_server`) |
| **Bloqueo durante flasheo** | Deshabilitar endpoints críticos (`/api/v1/config`, `/api/v1/gpio`, `/api/v1/restart`) mientras `ota_state == DOWNLOADING/WRITING` |
| **Descarga reanudable** | HTTP Range Requests (`/api/v1/ota/download`) para redes inestables |
| **mTLS opcional** | Certificado cliente + CA configurable para entornos enterprise |

### 6.3 Endpoints OTA Estándar
| Endpoint | Método | Auth | Descripción |
|----------|--------|------|-------------|
| `/api/v1/ota/check` | POST | `server_key` | Verificar releases en GitHub |
| `/api/v1/ota/download` | POST | `server_key` | Descargar con Range/Resume |
| `/api/v1/ota/status` | GET | `api_key` | Estado particiones + progreso |
| `/api/v1/ota/rollback` | POST | `server_key` + `admin` | Rollback manual |
| `/api/v1/ota/binary` | GET | `server_key` | Binario directo (para scripts) |
| `/api/v1/ota/mtls` | POST | `server_key` | Configurar certs mTLS |
| `/api/v1/ota` | POST (multipart) | `server_key` + `X-SHA256` + `X-Signature` | Subida directa |

---

## 7. ARQUITECTURA DE CÓDIGO Y ORGANIZACIÓN

### 7.1 Reglas de Archivos
| Regla | Descripción |
|-------|-------------|
| **Una clase por archivo** | `.hpp` en `include/core/`, `.cpp` en `src/core/` |
| **Separar dominios** | WiFi (`core/network/`), Web (`core/web/`), Sensores (`core/sensors/`), Publicadores (`core/publishers/`), Storage (`core/storage/`), Alarmas (`core/alarms/`), Módulos (`core/modules/`) |
| **No mezclar** | WiFi con Web, Sensores con Publicadores, etc. |
| **Comentar el "por qué"** | No el "qué"; `// TODO:` / `// FIXME:` con fecha y autor |

### 7.2 Optimización Obligatoria (ESP32 con RAM/Flash limitadas)
| Práctica | Obligatoriedad |
|----------|----------------|
| Cada feature con flag `SEMA_USE_*=0/1` compilación condicional | **SÍ** |
| Sin código muerto ni deuda técnica | **SÍ** |
| Assets web en PROGMEM (no heap) | **SÍ** |
| LittleFS para config > 4 KB (NVS limit) | **SÍ** |
| Buffer pooling / zero-copy en HTTP | **SÍ** |
| `const` correctness en getters | **SÍ** |

### 7.3 No Inventar APIs / Librerías / Flags
- Verificar contra código real o documentación oficial (PlatformIO, ESP-IDF, arduino-esp32)
- Ante la duda: **preguntar**, no asumir

### 7.4 No Refactorizar Código que No Se Toca
- Solo cleanup local < 10 líneas en archivos modificados
- Cambios estructurales → issue + plan separado

---

## 8. ESTRUCTURA DE MÓDULOS (SEMA v1.115.0+)

### 8.1 ModuleManager + Interfaces Estándar
```cpp
// include/core/ModuleManager.hpp
class IModule {
public:
    virtual ~IModule() = default;
    virtual bool init() = 0;
    virtual bool start() = 0;
    virtual void stop() = 0;
    virtual void deinit() = 0;
    virtual const char* name() const = 0;
    virtual uint8_t priority() const = 0;  // orden de inicio
};

// Módulos registrados automáticamente vía SemaGlue.cpp
// SensorModule, PublishersModule, AlarmModule, ConfigModule, etc.
```

### 8.2 SensorModule (Ciclo de vida completo)
- `init()` → detectar I²C, 1-Wire, registrar sensores en factory
- `start()` → iniciar lecturas periódicas, timers
- `stop()` → pausar lecturas, cancelar timers
- `deinit()` → liberar drivers, memoria

### 8.3 PublishersModule (Ciclo de vida completo)
- `init()` → cargar config publicadores, crear colas Store&Forward
- `start()` → iniciar tareas de publicación (HTTP/MQTT/Weather)
- `stop()` → flush colas, cerrar conexiones
- `deinit()` → liberar buffers, colas

---

## 9. CHECKLIST PRE-ENTREGA (VERIFICACIÓN AUTOMÁTICA)

**Antes de finalizar cualquier respuesta con código, verifica TODOS los items:**

| # | Verificación | Estado |
|---|--------------|--------|
| 1 | ¿Está todo en **español** y documentado (Doxygen + README/CHANGELOG)? | ☐ |
| 2 | ¿Es **100% compatible** con todas las variantes ESP32 (Xtensa/RISC-V, Single/Dual Core) en **ESP32-Base**? | ☐ |
| 3 | ¿Están los pines y flags **centralizados** en `config_master.h` / `HwProfile.hpp` / `platformio.ini`? | ☐ |
| 4 | ¿Se respetó el **bloqueo de páginas de pines** si `SEMA_PINS_FROM_FILE=1`? | ☐ |
| 5 | ¿Están los **datos sensibles fuera** del código principal (`.env` / `secrets.h` / `.gitignore`)? | ☐ |
| 6 | ¿Se indicó la **nueva versión** (SemVer) y pasos para **Release en GitHub + Docs**? | ☐ |
| 7 | ¿Compila sin warnings en **todos los entornos** (`pio run -e esp32doit-devkit-v1`, etc.)? | ☐ |
| 8 | ¿`mkdocs build` pasa **sin errores** (warnings solo pre-existentes)? | ☐ |
| 9 | ¿`CHANGELOG.md` actualizado con formato **Keep a Changelog**? | ☐ |
| 10 | ¿`MEJORAS.md` actualizado reflejando estado real de fases/DoD? | ☐ |
| 11 | ¿Navegación `mkdocs.yml` actualizada si hay nuevos archivos `.md`? | ☐ |
| 12 | ¿Tests unitarios/integración pasan (`pio test`)? | ☐ |
| 13 | ¿Endpoints críticos tienen **autenticación + rate limiting + sanitización**? | ☐ |
| 14 | ¿OTA incluye **SHA-256 + firma ECDSA + rollback automático**? | ☐ |
| 15 | ¿Configuración de hardware tiene **validación `#error` en tiempo de compilación**? | ☐ |

---

## 10. GENERACIÓN DE ARCHIVOS BASE PARA OTROS PROYECTOS

**Desde este proyecto (SEMA) se deben crear/extraer archivos markdown base** que sirvan como plantilla para otros proyectos, garantizando **apariencia similar y decisiones coherentes** (el "sello" del autor):

| Archivo Base | Origen | Destino (Docs / ESP32-Base) | Descripción |
|--------------|--------|-----------------------------|-------------|
| `DESIGN_SYSTEM_BASE.md` | `docs/DESIGN_SYSTEM.md` | `ESP32-Base/docs/` / `Docs/inicio/` | Paleta OLED dark, teal accent, SF Mono/Roboto, componentes |
| `ARCHITECTURE_BASE.md` | `docs/ARCHITECTURE.md` | `ESP32-Base/docs/` / `Docs/inicio/` | Capas: HAL → Core → Modules → Domain → Web/API |
| `UI_GUIDELINES_BASE.md` | `docs/UI_GUIDELINES.md` | `ESP32-Base/docs/` / `Docs/inicio/` | Dashboard modular, responsive, dark-only, accessibility |
| `CONFIG_MASTER_TEMPLATE.h` | `include/hw/HwProfile.hpp` + `platformio.ini` | `ESP32-Base/include/config_master.h.template` | Punto único de configuración con validaciones |
| `SECRETS_TEMPLATE.h` | `include/secrets.h.example` | `ESP32-Base/include/secrets.h.example` | Plantilla credenciales |
| `OTA_PROTOCOL_BASE.md` | `docs/OTA-y-Actualizacion.md` | `ESP32-Base/docs/` / `Docs/inicio/` | Protocolo completo botón + web + seguridad |
| `RBAC_SPEC_BASE.md` | `docs/Seguridad.md` | `ESP32-Base/docs/` / `Docs/inicio/` | Roles: viewer/operator/admin/central_server |
| `MODULE_INTERFACE_BASE.hpp` | `include/core/IModule.hpp` | `ESP32-Base/include/core/` | Interface estándar de módulos |
| `VERSIONADO_BASE.md` | `docs/VERSIONADO.md` | `ESP32-Base/docs/` / `Docs/inicio/` | SemVer, convenciones commit, release flow |
| `REGLAS_BASE.md` | `docs/REGLAS-DE-TRABAJO.md` | `ESP32-Base/docs/` / `Docs/inicio/` | Flujo desarrollo, DoD, checklists |

> **Regla:** Estos archivos base se **copian/referencian** en nuevos proyectos, nunca se reescriben desde cero.

---

## 11. FLUJO DE TRABAJO ESTÁNDAR (RESUMEN EJECUTABLE)

```bash
# 1. Desarrollar en rama feature/
git checkout -b feat/nueva-funcionalidad

# 2. Implementar con flags, config_master.h, secrets.h.example
#    - Código en include/core/ + src/core/
#    - Tests en test/
#    - Documentación inline (Doxygen)

# 3. Validar localmente
pio run -e esp32doit-devkit-v1      # Compilar
pio test                             # Tests
python -m mkdocs build               # Docs (si aplica)

# 4. Actualizar memoria del proyecto
#    - CHANGELOG.md (nueva entrada)
#    - MEJORAS.md (si cambia estado fases/DoD)
#    - mkdocs.yml (si nuevos .md)
#    - VERSIONADO.md (si cambia política)

# 5. Bump versión en include/core/Version.hpp (SemVer)
#    - MAJOR: breaking API/hardware
#    - MINOR: features nuevas
#    - PATCH: fixes

# 6. Commit convencional (inglés)
git add -A
git commit -m "feat: descripción corta
- Detalle 1
- Detalle 2"

# 7. Tag + Push + Release
git tag -a vX.Y.Z -m "vX.Y.Z: descripción"
git push origin main --tags
gh release create vX.Y.Z --repo AlessandroKlein/SEMA \
  --notes-file <(cat <<'EOF'
## vX.Y.Z - Fecha
### Added
- ...
### Changed
- ...
### Fixed
- ...
EOF
) firmware.bin

# 8. Deploy Docs (automático via GitHub Actions al push main)
#    Verificar: gh run list --limit 1
```

---

## 12. REFERENCIAS Y ARCHIVOS VINCULADOS

| Archivo | Ubicación | Descripción |
|---------|-----------|-------------|
| `AGENTS.md` | Raíz SEMA | Memoria de arranque multi-agente |
| `REGLAS-DE-TRABAJO.md` | `docs/` | Flujo desarrollo detallado |
| `VERSIONADO.md` | `docs/` | SemVer, commits, releases |
| `CONTINUACION.md` | `docs/` | Estado actual + próximos pasos |
| `PENDIENTES.md` | `docs/` | Backlog priorizado |
| `DUDAS-Y-DECISIONES.md` | `docs/` | ADR D-0001...D-0060 |
| `GUIA.md` | `docs/` | Guía de inicio rápido |
| `PINES-POR-BOARD.md` | `docs/` | Mapeo pines por env PlatformIO |
| `MEJORAS.md` | `docs/` | Roadmap 9 fases + DoD |
| `CHANGELOG.md` | `docs/` | Historial versiones |
| `DESIGN_SYSTEM.md` | `docs/` | Sistema visual |
| `ARCHITECTURE.md` | `docs/` | Arquitectura técnica |
| `UI_GUIDELINES.md` | `docs/` | Guías UI/UX |
| `HwProfile.hpp` | `include/hw/` | Perfiles hardware + identidades OTA |
| `Version.hpp` | `include/core/` | Versión firmware (SOMENTE fuente) |
| `platformio.ini` | Raíz | Envs, build_flags, lib_deps |
| `firmware_manifest.json` | Raíz | SHA-256 + metadatos OTA |

---

## 13. HISTORIAL DE CAMBIOS DE ESTE DOCUMENTO

| Versión | Fecha | Autor | Cambios |
|---------|-------|-------|---------|
| 1.0 | 2026-12-12 | AlessandroKlein | Creación inicial basada en reglas maestras proporcionadas |

---

**FIN DEL DOCUMENTO — CUMPLIMIENTO OBLIGATORIO**