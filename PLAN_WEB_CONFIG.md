# Plan: Página Web de Configuración del Sistema de Alarma

**Estado:** En curso
**Proyecto:** esp32-alarm-system
**Idioma:** español

## Objetivo

Crear una página web embebida que permita al usuario configurar desde el navegador:
- Cantidad de zonas y tipos de sensores (PIR, magnético, humo, etc.)
- Teclados Wiegand (numérico, RFID, pantalla, huella)
- Pines para cada usuario
- Configuración Wi-Fi (modo AP y estación)
- Modo de acceso: solo desde AP, solo desde Ethernet, o ambos
- Expansores y sus zonas asignadas
- Relés y elementos de alarma (sirena interna/externa, luz, etc.)
- EOL por zona (ninguno, single, double)

## Restricciones del usuario

- La configuración se hace principalmente desde `config_master.h` y flags
- La página web es para habilitar/deshabilitar controles con nombre a quien pertenece
- Conexión de sensores PIR cableados o inalámbricos
- Sensores magnéticos cableados o inalámbricos
- Zonas, teclados, pin para cada usuario
- La página de configuración específica debe poder colocarse de solo ingreso desde AP o cualquiera desde Ethernet
- Debe existir una página para configurar Wi-Fi cuando está en modo AP

## Archivos a crear/modificar

### Crear
| Archivo | Contenido |
|---------|-----------|
| `components/web_interface/web_config.h` | Header de endpoints de configuración web |
| `components/web_interface/web_config.c` | Implementación de endpoints API y página HTML embebida |
| `components/web_interface/index.html` (embebido) | Página principal de configuración |
| `components/web_interface/wifi_config.html` (embebido) | Página de configuración Wi-Fi en modo AP |

### Modificar
| Archivo | Cambio |
|---------|--------|
| `components/web_interface/web_server.c` | Agregar modo AP (softAP) y registrar nuevos URI handlers |
| `components/web_interface/api_handlers.c` | Agregar endpoints: /api/config/zones, /api/config/users, /api/config/wifi, /api/config/keypads, /api/config/system, /api/config/access |
| `components/web_interface/CMakeLists.txt` | Agregar web_config.c |
| `include/config_master.h` | Agregar flags para modo AP, acceso web, configuración Wi-Fi |
| `main/app_main.c` | Inicializar modo AP si está configurado |

## Endpoints API nuevos

| Endpoint | Método | Descripción |
|----------|--------|-------------|
| `/api/config/zones` | GET/POST | Obtener/configurar zonas (cantidad, tipos, EOL) |
| `/api/config/users` | GET/POST/PUT/DELETE | Gestionar usuarios y PINes |
| `/api/config/wifi` | GET/POST | Configurar Wi-Fi (AP + estación) |
| `/api/config/keypads` | GET/POST | Configurar teclados Wiegand |
| `/api/config/system` | GET/POST | Configuración general del sistema |
| `/api/config/access` | GET/POST | Configurar acceso web (AP/Ethernet/ambos) |
| `/api/config/expansors` | GET/POST | Configurar expansores asignados |
| `/api/config/relays` | GET/POST | Configurar relés de alarma |

## Modo de acceso web

- `ALARM_WEB_ACCESS_AP_ONLY`: Solo desde punto de acceso
- `ALARM_WEB_ACCESS_ETH_ONLY`: Solo desde Ethernet
- `ALARM_WEB_ACCESS_BOTH`: Desde ambos (por defecto)

## Modo AP

Cuando el sistema está en modo AP, se crea una red Wi-Fi "ESP32-Alarm-XXXX" para configuración inicial.

## Archivo de reanudación

Continuar implementando endpoints y página HTML.