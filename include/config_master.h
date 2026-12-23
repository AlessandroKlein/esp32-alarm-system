/*
 * config_master.h - Punto Único de Configuración (ESP32 Alarm System)
 *
 * Este archivo centraliza TODO lo configurable del proyecto:
 *   - Feature flags (habilitar / deshabilitar módulos)
 *   - Pines de GPIO por módulo
 *   - Parámetros de zona, EOL, RTC, potencia, web, MQTT, etc.
 *
 * Regla (REGLAS-MAESTRO §5.2): el usuario NO debe buscar archivo por archivo
 * para cambiar pines o activar/desactivar funciones. Todo está aquí.
 *
 * Incluir este archivo en cada unidad de compilación (vía -I include +
 * #include "config_master.h") expone tanto macros ALARM_USE_* / ALARM_PIN_*
 * como los CONFIG_ALARM_* que esperan los componentes existentes.
 */

#ifndef CONFIG_MASTER_H
#define CONFIG_MASTER_H

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * 1. FEATURE FLAGS (habilitar / deshabilitar módulos)
 * ============================================================================

   Pon en 0 para excluir un módulo del firmware (ahorra flash/RAM).
   Pon en 1 para incluirlo.
 */

#ifndef ALARM_USE_WIFI
#define ALARM_USE_WIFI 1
#endif
#ifndef ALARM_USE_ETHERNET
#define ALARM_USE_ETHERNET 1
#endif
#ifndef ALARM_USE_CAN
#define ALARM_USE_CAN 1
#endif
#ifndef ALARM_USE_RS485
#define ALARM_USE_RS485 1
#endif
#ifndef ALARM_USE_RF
#define ALARM_USE_RF 1
#endif
#ifndef ALARM_USE_WIEGAND
#define ALARM_USE_WIEGAND 1
#endif
#ifndef ALARM_USE_EXPANSOR_SPI
#define ALARM_USE_EXPANSOR_SPI 1
#endif

/* --- Seguridad física y resiliencia (múltiples, sin exclusión mutua) --- */

/* Interruptor Tamper de gabinete (microswitch NC contra tapa y pared) */
#ifndef ALARM_USE_TAMPER_SWITCH
#define ALARM_USE_TAMPER_SWITCH 0
#endif

/* Watchdog externo por hardware (TPS3823, MAX706, etc.) */
#ifndef ALARM_USE_HW_WATCHDOG
#define ALARM_USE_HW_WATCHDOG 0
#endif

/* Módulo celular 4G LTE / GSM por UART (SIM7600, A7670, etc.) */
#ifndef ALARM_USE_CELLULAR
#define ALARM_USE_CELLULAR 0
#endif

/* RTC con batería de botón (DS3231) para mantener hora sin NTP */
#ifndef ALARM_USE_RTC_BATTERY_BACKUP
#define ALARM_USE_RTC_BATTERY_BACKUP 0
#endif

/* Persistencia de estado de alarma (sobrevive a reinicios por watchdog) */
#ifndef ALARM_USE_STATE_PERSISTENCE
#define ALARM_USE_STATE_PERSISTENCE 1
#endif

/* --- Configuración Web y Acceso Remoto (múltiples, sin exclusión mutua) --- */

/* Modo de acceso web: AP solo, Ethernet solo, o ambos */
#ifndef ALARM_USE_WEB_ACCESS_AP_ONLY
#define ALARM_USE_WEB_ACCESS_AP_ONLY 0
#endif
#ifndef ALARM_USE_WEB_ACCESS_ETH_ONLY
#define ALARM_USE_WEB_ACCESS_ETH_ONLY 0
#endif
#ifndef ALARM_USE_WEB_ACCESS_BOTH
#define ALARM_USE_WEB_ACCESS_BOTH 1
#endif

/* Modo Wi-Fi: estación, punto de acceso, o ambos */
#ifndef ALARM_USE_WIFI_MODE_STA
#define ALARM_USE_WIFI_MODE_STA 1
#endif
#ifndef ALARM_USE_WIFI_MODE_AP
#define ALARM_USE_WIFI_MODE_AP 0
#endif
#ifndef ALARM_USE_WIFI_MODE_AP_STA
#define ALARM_USE_WIFI_MODE_AP_STA 0
#endif

/* Configuración Wi-Fi desde página web (modo AP para setup inicial) */
#ifndef ALARM_USE_WIFI_WEB_CONFIG
#define ALARM_USE_WIFI_WEB_CONFIG 1
#endif

/* Credenciales del punto de acceso (para configuración inicial) */
#ifndef ALARM_WEB_AP_SSID
#define ALARM_WEB_AP_SSID "ESP32-Alarm"
#endif
#ifndef ALARM_WEB_AP_PASSWORD
#define ALARM_WEB_AP_PASSWORD "alarm123"
#endif
#ifndef ALARM_WEB_AP_CHANNEL
#define ALARM_WEB_AP_CHANNEL 1
#endif

/* Validación: solo un modo de acceso web activo */
#if (ALARM_USE_WEB_ACCESS_AP_ONLY + ALARM_USE_WEB_ACCESS_ETH_ONLY + \
     ALARM_USE_WEB_ACCESS_BOTH) > 1
#error "Solo un modo de acceso web puede estar activo (ALARM_USE_WEB_ACCESS_*)."
#endif

/* Validación: solo un modo Wi-Fi activo */
#if (ALARM_USE_WIFI_MODE_STA + ALARM_USE_WIFI_MODE_AP + \
     ALARM_USE_WIFI_MODE_AP_STA) > 1
#error "Solo un modo Wi-Fi puede estar activo (ALARM_USE_WIFI_MODE_*)."
#endif

/* --- Expansores adicionales (múltiples simultáneos, sin exclusión mutua) --- */
/* Estos expansores pueden usarse todos a la vez, en cualquier cantidad
   (hasta ALARM_MAX_EXPANSORS). Sirven para ampliar zonas y elementos. */

/* ADC analógico para EOL/DEOL (voltaje por zona) */
#ifndef ALARM_USE_EXPANSOR_MCP3008
#define ALARM_USE_EXPANSOR_MCP3008 0
#endif
#ifndef ALARM_USE_EXPANSOR_MCP3208
#define ALARM_USE_EXPANSOR_MCP3208 0
#endif
#ifndef ALARM_USE_EXPANSOR_ADS1115
#define ALARM_USE_EXPANSOR_ADS1115 0
#endif

/* GPIO digital (zonas/contactos/relés) */
#ifndef ALARM_USE_EXPANSOR_MCP23017
#define ALARM_USE_EXPANSOR_MCP23017 0
#endif
#ifndef ALARM_USE_EXPANSOR_MCP23S17
#define ALARM_USE_EXPANSOR_MCP23S17 0
#endif
#ifndef ALARM_USE_EXPANSOR_PCF8575
#define ALARM_USE_EXPANSOR_PCF8575 0
#endif

/* Shift registers y decoders (SPI) */
#ifndef ALARM_USE_EXPANSOR_74HC165
#define ALARM_USE_EXPANSOR_74HC165 0
#endif
#ifndef ALARM_USE_EXPANSOR_74HC595
#define ALARM_USE_EXPANSOR_74HC595 0
#endif
#ifndef ALARM_USE_EXPANSOR_74LVC138A
#define ALARM_USE_EXPANSOR_74LVC138A 0
#endif

// SC16IS7xx: puente UART-I2C/SPI
#ifndef ALARM_USE_EXPANSOR_SC16IS750
#define ALARM_USE_EXPANSOR_SC16IS750 0
#endif
#ifndef ALARM_USE_EXPANSOR_SC16IS762
#define ALARM_USE_EXPANSOR_SC16IS762 0
#endif
#ifndef ALARM_USE_EXPANSOR_SC16IS752
#define ALARM_USE_EXPANSOR_SC16IS752 0
#endif

// SC18IS6xx: puente I2C-SPI master
#ifndef ALARM_USE_EXPANSOR_SC18IS606
#define ALARM_USE_EXPANSOR_SC18IS606 0
#endif
#ifndef ALARM_USE_EXPANSOR_SC18IS600
#define ALARM_USE_EXPANSOR_SC18IS600 0
#endif
#ifndef ALARM_USE_EXPANSOR_SC18IS604
#define ALARM_USE_EXPANSOR_SC18IS604 0
#endif

#ifndef ALARM_USE_RTC
#define ALARM_USE_RTC 1
#endif
#ifndef ALARM_USE_POWER_MONITOR
#define ALARM_USE_POWER_MONITOR 1
#endif
#ifndef ALARM_USE_PSRAM
#define ALARM_USE_PSRAM 1
#endif
#ifndef ALARM_USE_HTTPS
#define ALARM_USE_HTTPS 1
#endif
#ifndef ALARM_USE_OTA_SIGNED
#define ALARM_USE_OTA_SIGNED 1
#endif

/* --- RF Hardware Module Selection (solo uno activo a la vez) --- */
/* El usuario elige qué módulo RF comercial usar. Ninguno por defecto si
   ALARM_USE_RF=0. Si ALARM_USE_RF=1, debe activarse exactamente uno de estos.

   Módulos basados en CC1101 (SPI, transceptor completo):
     ALARM_USE_RF_CC1101        : CC1101 433MHz Data Transceiver Module (genérico)
     ALARM_USE_RF_CC1101_SMA    : Módulo Transceptor Inalámbrico CC1101 con Antena SMA
     ALARM_USE_RF_EBYTE_E07     : Ebyte CC1101 Wireless Transceiver E07-M1101D-SMA

   Receptores simples OOK/FSK de datos (GPIO, 1 pin, decodificación por software):
     ALARM_USE_RF_WL700         : Módulo Chip Receptor RF 433 MHz WL700
     ALARM_USE_RF_SYN480R       : SYN480R RF Receiver Module 433MHz Superheterodyne
     ALARM_USE_RF_RXB6          : SYN480R / RXB6
     ALARM_USE_RF_RXB61         : RXB61 433MHz Wireless Receiver Module
 */
#ifndef ALARM_USE_RF_CC1101
#define ALARM_USE_RF_CC1101 0
#endif
#ifndef ALARM_USE_RF_CC1101_SMA
#define ALARM_USE_RF_CC1101_SMA 0
#endif
#ifndef ALARM_USE_RF_EBYTE_E07
#define ALARM_USE_RF_EBYTE_E07 0
#endif
#ifndef ALARM_USE_RF_WL700
#define ALARM_USE_RF_WL700 0
#endif
#ifndef ALARM_USE_RF_SYN480R
#define ALARM_USE_RF_SYN480R 0
#endif
#ifndef ALARM_USE_RF_RXB6
#define ALARM_USE_RF_RXB6 0
#endif
#ifndef ALARM_USE_RF_RXB61
#define ALARM_USE_RF_RXB61 0
#endif

/* Validación: máximo un módulo RF activo a la vez */
#if (ALARM_USE_RF_CC1101 + ALARM_USE_RF_CC1101_SMA + ALARM_USE_RF_EBYTE_E07 + \
     ALARM_USE_RF_WL700 + ALARM_USE_RF_SYN480R + ALARM_USE_RF_RXB6 + \
     ALARM_USE_RF_RXB61) > 1
#error "Solo un módulo RF puede estar activo a la vez (ALARM_USE_RF_*)."
#endif

/* Si RF está habilitado pero ningún módulo seleccionado, CC1101 genérico por defecto */
#if ALARM_USE_RF && !(ALARM_USE_RF_CC1101 || ALARM_USE_RF_CC1101_SMA || \
                      ALARM_USE_RF_EBYTE_E07 || ALARM_USE_RF_WL700 || \
                      ALARM_USE_RF_SYN480R || ALARM_USE_RF_RXB6 || \
                      ALARM_USE_RF_RXB61)
#undef ALARM_USE_RF_CC1101
#define ALARM_USE_RF_CC1101 1
#endif

/* --- CAN Bus Transceiver Selection (solo uno activo a la vez) --- */
/* Transceptores físicos CAN. El driver TWAI del ESP32 es interno; el
   transceptor solo necesita pines TX/RX y opcionalmente STBY. */
#ifndef ALARM_USE_CAN_SN65HVD230
#define ALARM_USE_CAN_SN65HVD230 0
#endif
#ifndef ALARM_USE_CAN_TJA1051
#define ALARM_USE_CAN_TJA1051 0
#endif

/* Validación: máximo un transceptor CAN activo */
#if (ALARM_USE_CAN_SN65HVD230 + ALARM_USE_CAN_TJA1051) > 1
#error "Solo un transceptor CAN puede estar activo a la vez (ALARM_USE_CAN_*)."
#endif

/* Si CAN está habilitado pero ningún transceptor seleccionado, SN65HVD230 por defecto */
#if ALARM_USE_CAN && !(ALARM_USE_CAN_SN65HVD230 || ALARM_USE_CAN_TJA1051)
#undef ALARM_USE_CAN_SN65HVD230
#define ALARM_USE_CAN_SN65HVD230 1
#endif

/* --- RS-485 Transceiver Selection (solo uno activo a la vez) --- */
/* Transceptores físicos RS-485. El driver UART del ESP32 es interno; el
   transceptor necesita TX/RX/DE-RE y opcionalmente VCC controlado. */
#ifndef ALARM_USE_RS485_SIT3088E
#define ALARM_USE_RS485_SIT3088E 0
#endif
#ifndef ALARM_USE_RS485_MAX3485
#define ALARM_USE_RS485_MAX3485 0
#endif
#ifndef ALARM_USE_RS485_SN65HVD75
#define ALARM_USE_RS485_SN65HVD75 0
#endif
#ifndef ALARM_USE_RS485_ADM2483BRWZ
#define ALARM_USE_RS485_ADM2483BRWZ 0
#endif
#ifndef ALARM_USE_RS485_TD501D485H
#define ALARM_USE_RS485_TD501D485H 0
#endif

/* Validación: máximo un transceptor RS-485 activo */
#if (ALARM_USE_RS485_SIT3088E + ALARM_USE_RS485_MAX3485 + \
     ALARM_USE_RS485_SN65HVD75 + ALARM_USE_RS485_ADM2483BRWZ + \
     ALARM_USE_RS485_TD501D485H) > 1
#error "Solo un transceptor RS-485 puede estar activo a la vez (ALARM_USE_RS485_*)."
#endif

/* Si RS485 está habilitado pero ningún transceptor seleccionado, MAX3485 por defecto */
#if ALARM_USE_RS485 && !(ALARM_USE_RS485_SIT3088E || ALARM_USE_RS485_MAX3485 || \
                         ALARM_USE_RS485_SN65HVD75 || ALARM_USE_RS485_ADM2483BRWZ || \
                         ALARM_USE_RS485_TD501D485H)
#undef ALARM_USE_RS485_MAX3485
#define ALARM_USE_RS485_MAX3485 1
#endif

/* --- Ethernet PHY Chip Selection (solo uno activo a la vez) --- */
/* El usuario elige qué chip Ethernet usar. Ninguno por defecto si
   ALARM_USE_ETHERNET=0. Si ALARM_USE_ETHERNET=1, debe activarse exactamente uno de estos.

   Chips con MAC nativa ESP32 (RMII/MII, solo targets con EMAC: ESP32, H2, H4, P4):
     ALARM_USE_ETH_LAN8720     : LAN8720 / LAN8720A (RMII PHY)
     ALARM_USE_ETH_RTL8201     : RTL8201 / RTL8201F (RMII PHY)
     ALARM_USE_ETH_DP83848     : DP83848 (MII/RMII PHY)
     ALARM_USE_ETH_KSZ8041     : KSZ8041 (RMII PHY)
     ALARM_USE_ETH_KSZ8081     : KSZ8081 (RMII PHY)
     ALARM_USE_ETH_LAN8670     : LAN8670 (RMII PHY)
     ALARM_USE_ETH_IP101       : IP101 (RMII PHY)

   Chips con controlador SPI (no necesitan MAC nativa, funcionan en S2/S3/C3/C6):
     ALARM_USE_ETH_W5500       : W5500 (SPI, TCP/IP offload)
     ALARM_USE_ETH_ENC28J60    : ENC28J60 (SPI, solo MAC, stack por software)
     ALARM_USE_ETH_DM9051      : DM9051 (SPI)
     ALARM_USE_ETH_CH390       : CH390 (SPI, TCP/IP offload)
     ALARM_USE_ETH_KSZ8851SNL  : KSZ8851SNL (SPI)
 */
#ifndef ALARM_USE_ETH_LAN8720
#define ALARM_USE_ETH_LAN8720 0
#endif
#ifndef ALARM_USE_ETH_RTL8201
#define ALARM_USE_ETH_RTL8201 0
#endif
#ifndef ALARM_USE_ETH_DP83848
#define ALARM_USE_ETH_DP83848 0
#endif
#ifndef ALARM_USE_ETH_KSZ8041
#define ALARM_USE_ETH_KSZ8041 0
#endif
#ifndef ALARM_USE_ETH_KSZ8081
#define ALARM_USE_ETH_KSZ8081 0
#endif
#ifndef ALARM_USE_ETH_LAN8670
#define ALARM_USE_ETH_LAN8670 0
#endif
#ifndef ALARM_USE_ETH_IP101
#define ALARM_USE_ETH_IP101 0
#endif
#ifndef ALARM_USE_ETH_W5500
#define ALARM_USE_ETH_W5500 0
#endif
#ifndef ALARM_USE_ETH_ENC28J60
#define ALARM_USE_ETH_ENC28J60 0
#endif
#ifndef ALARM_USE_ETH_DM9051
#define ALARM_USE_ETH_DM9051 0
#endif
#ifndef ALARM_USE_ETH_CH390
#define ALARM_USE_ETH_CH390 0
#endif
#ifndef ALARM_USE_ETH_KSZ8851SNL
#define ALARM_USE_ETH_KSZ8851SNL 0
#endif

/* Validación: máximo un chip Ethernet activo a la vez */
#if (ALARM_USE_ETH_LAN8720 + ALARM_USE_ETH_RTL8201 + ALARM_USE_ETH_DP83848 + \
     ALARM_USE_ETH_KSZ8041 + ALARM_USE_ETH_KSZ8081 + ALARM_USE_ETH_LAN8670 + \
     ALARM_USE_ETH_IP101 + ALARM_USE_ETH_W5500 + ALARM_USE_ETH_ENC28J60 + \
     ALARM_USE_ETH_DM9051 + ALARM_USE_ETH_CH390 + ALARM_USE_ETH_KSZ8851SNL) > 1
#error "Solo un chip Ethernet puede estar activo a la vez (ALARM_USE_ETH_*)."
#endif

/* Si Ethernet está habilitado pero ningún chip seleccionado:
   - Para ESP32S3/S2/C3/C6: usar W5500 (SPI) ya que no tienen MAC nativa
   - Para ESP32/H2/H4/P4: usar LAN8720 (MAC nativa) */
#if ALARM_USE_ETHERNET && !(ALARM_USE_ETH_LAN8720 || ALARM_USE_ETH_RTL8201 || \
                            ALARM_USE_ETH_DP83848 || ALARM_USE_ETH_KSZ8041 || \
                            ALARM_USE_ETH_KSZ8081 || ALARM_USE_ETH_LAN8670 || \
                            ALARM_USE_ETH_IP101 || ALARM_USE_ETH_W5500 || \
                            ALARM_USE_ETH_ENC28J60 || ALARM_USE_ETH_DM9051 || \
                            ALARM_USE_ETH_CH390 || ALARM_USE_ETH_KSZ8851SNL)
#if CONFIG_IDF_TARGET_ESP32S3 || CONFIG_IDF_TARGET_ESP32S2 || CONFIG_IDF_TARGET_ESP32C3 || CONFIG_IDF_TARGET_ESP32C6
#undef ALARM_USE_ETH_W5500
#define ALARM_USE_ETH_W5500 1
#else
#undef ALARM_USE_ETH_LAN8720
#define ALARM_USE_ETH_LAN8720 1
#endif
#endif
#ifndef ALARM_USE_AUTO_REARM
#define ALARM_USE_AUTO_REARM 1
#endif
#ifndef ALARM_USE_AUTO_UNBYPASS_ON_DISARM
#define ALARM_USE_AUTO_UNBYPASS_ON_DISARM 1
#endif

/* ============================================================================
 * 2. PINES (centralizados, una sola fuente de verdad)
 *
 * Cambia aquí el GPIO de cada función. Las validaciones #error al final
 * detectan colisiones y impiden compilar un firmware peligroso.
 *
 * -1 = no usado / deshabilitado por hardware.
 * ============================================================================ */

/* --- Siren --- */
#ifndef ALARM_PIN_SIREN
#define ALARM_PIN_SIREN 2
#endif

/* --- Wiegand --- */
#ifndef ALARM_PIN_WIEGAND_D0
#define ALARM_PIN_WIEGAND_D0 34
#endif
#ifndef ALARM_PIN_WIEGAND_D1
#define ALARM_PIN_WIEGAND_D1 35
#endif

/* --- Teclados Wiegand (múltiples simultáneos) --- */
/* Tipos de teclado soportados (soportan todas las características si el hardware lo tiene) */
#ifndef ALARM_USE_WIEGAND_KEYPAD_NUMERIC
#define ALARM_USE_WIEGAND_KEYPAD_NUMERIC 0
#endif
#ifndef ALARM_USE_WIEGAND_KEYPAD_RFID
#define ALARM_USE_WIEGAND_KEYPAD_RFID 0
#endif
#ifndef ALARM_USE_WIEGAND_KEYPAD_DISPLAY
#define ALARM_USE_WIEGAND_KEYPAD_DISPLAY 0
#endif
#ifndef ALARM_USE_WIEGAND_KEYPAD_FINGERPRINT
#define ALARM_USE_WIEGAND_KEYPAD_FINGERPRINT 0
#endif

/* Traductores de nivel de voltaje (para teclados 5V/12V -> ESP32 3.3V) */
#ifndef ALARM_USE_LEVEL_SHIFTER_74LVC244
#define ALARM_USE_LEVEL_SHIFTER_74LVC244 0
#endif
#ifndef ALARM_USE_LEVEL_SHIFTER_74AHCT125
#define ALARM_USE_LEVEL_SHIFTER_74AHCT125 0
#endif
#ifndef ALARM_USE_LEVEL_SHIFTER_SN74LVC2G14
#define ALARM_USE_LEVEL_SHIFTER_SN74LVC2G14 0
#endif

/* Pines para traductores de nivel de Wiegand D0/D1 */
#ifndef ALARM_PIN_WIEGAND_LEVEL_SHIFTER_D0_IN
#define ALARM_PIN_WIEGAND_LEVEL_SHIFTER_D0_IN -1
#endif
#ifndef ALARM_PIN_WIEGAND_LEVEL_SHIFTER_D0_OUT
#define ALARM_PIN_WIEGAND_LEVEL_SHIFTER_D0_OUT -1
#endif
#ifndef ALARM_PIN_WIEGAND_LEVEL_SHIFTER_D1_IN
#define ALARM_PIN_WIEGAND_LEVEL_SHIFTER_D1_IN -1
#endif
#ifndef ALARM_PIN_WIEGAND_LEVEL_SHIFTER_D1_OUT
#define ALARM_PIN_WIEGAND_LEVEL_SHIFTER_D1_OUT -1
#endif

/* --- Pines de Seguridad Física y Resiliencia --- */

/* Interruptor Tamper de gabinete (microswitch NC contra tapa y pared) */
#ifndef ALARM_PIN_TAMPER_CABINET
#define ALARM_PIN_TAMPER_CABINET -1
#endif
#ifndef ALARM_PIN_TAMPER_WALL
#define ALARM_PIN_TAMPER_WALL -1
#endif

/* Watchdog externo por hardware (TPS3823, MAX706, etc.) */
#ifndef ALARM_PIN_HW_WATCHDOG_RESET
#define ALARM_PIN_HW_WATCHDOG_RESET -1
#endif
#ifndef ALARM_PIN_HW_WATCHDOG_WDI
#define ALARM_PIN_HW_WATCHDOG_WDI -1
#endif

/* Módulo celular 4G LTE / GSM por UART (SIM7600, A7670, etc.) */
#ifndef ALARM_PIN_CELLULAR_UART_TX
#define ALARM_PIN_CELLULAR_UART_TX -1
#endif
#ifndef ALARM_PIN_CELLULAR_UART_RX
#define ALARM_PIN_CELLULAR_UART_RX -1
#endif
#ifndef ALARM_PIN_CELLULAR_PWR_KEY
#define ALARM_PIN_CELLULAR_PWR_KEY -1
#endif
#ifndef ALARM_PIN_CELLULAR_RESET
#define ALARM_PIN_CELLULAR_RESET -1
#endif
#ifndef ALARM_PIN_CELLULAR_DTR
#define ALARM_PIN_CELLULAR_DTR -1
#endif

/* RTC con batería de botón (DS3231) - usa pines I2C existentes o dedicados */
#ifndef ALARM_PIN_RTC_BATTERY_SDA
#define ALARM_PIN_RTC_BATTERY_SDA -1
#endif
#ifndef ALARM_PIN_RTC_BATTERY_SCL
#define ALARM_PIN_RTC_BATTERY_SCL -1
#endif

/* --- Relés para elementos de alarma (interna/externa, luz, etc.) --- */
/* Los relés se controlan a través de expansores (TPIC6B595, 74HC595,
   MCP23S17, ULN2803, etc.) y pueden usarse en cualquier cantidad. */
#ifndef ALARM_USE_RELAY_SIREN_INTERNAL
#define ALARM_USE_RELAY_SIREN_INTERNAL 0
#endif
#ifndef ALARM_USE_RELAY_SIREN_EXTERNAL
#define ALARM_USE_RELAY_SIREN_EXTERNAL 0
#endif
#ifndef ALARM_USE_RELAY_LIGHT
#define ALARM_USE_RELAY_LIGHT 0
#endif
#ifndef ALARM_USE_RELAY_AUX1
#define ALARM_USE_RELAY_AUX1 0
#endif
#ifndef ALARM_USE_RELAY_AUX2
#define ALARM_USE_RELAY_AUX2 0
#endif
#ifndef ALARM_USE_RELAY_AUX3
#define ALARM_USE_RELAY_AUX3 0
#endif
#ifndef ALARM_USE_RELAY_AUX4
#define ALARM_USE_RELAY_AUX4 0
#endif

/* Tipo de driver de relé (uno activo a la vez) */
#ifndef ALARM_USE_RELAY_DRIVER_TPIC6B595
#define ALARM_USE_RELAY_DRIVER_TPIC6B595 0
#endif
#ifndef ALARM_USE_RELAY_DRIVER_74HC595
#define ALARM_USE_RELAY_DRIVER_74HC595 0
#endif
#ifndef ALARM_USE_RELAY_DRIVER_MCP23S17
#define ALARM_USE_RELAY_DRIVER_MCP23S17 0
#endif
#ifndef ALARM_USE_RELAY_DRIVER_ULN2803
#define ALARM_USE_RELAY_DRIVER_ULN2803 0
#endif

/* Pines de control de relés (GPIO directo si no hay expansor) */
#ifndef ALARM_PIN_RELAY_SIREN_INTERNAL
#define ALARM_PIN_RELAY_SIREN_INTERNAL -1
#endif
#ifndef ALARM_PIN_RELAY_SIREN_EXTERNAL
#define ALARM_PIN_RELAY_SIREN_EXTERNAL -1
#endif
#ifndef ALARM_PIN_RELAY_LIGHT
#define ALARM_PIN_RELAY_LIGHT -1
#endif
#ifndef ALARM_PIN_RELAY_AUX1
#define ALARM_PIN_RELAY_AUX1 -1
#endif
#ifndef ALARM_PIN_RELAY_AUX2
#define ALARM_PIN_RELAY_AUX2 -1
#endif
#ifndef ALARM_PIN_RELAY_AUX3
#define ALARM_PIN_RELAY_AUX3 -1
#endif
#ifndef ALARM_PIN_RELAY_AUX4
#define ALARM_PIN_RELAY_AUX4 -1
#endif

/* Validación: máximo un driver de relé activo */
#if (ALARM_USE_RELAY_DRIVER_TPIC6B595 + ALARM_USE_RELAY_DRIVER_74HC595 + \
     ALARM_USE_RELAY_DRIVER_MCP23S17 + ALARM_USE_RELAY_DRIVER_ULN2803) > 1
#error "Solo un driver de relé puede estar activo a la vez (ALARM_USE_RELAY_DRIVER_*)."
#endif

/* --- MOSFETs para patrones personalizados de alarma --- */
/* Los MOSFETs se usan para controlar cargas de alta potencia (sirenas, luces, etc.)
   con patrones personalizados. Pueden usarse junto con relés o expansores. */
#ifndef ALARM_USE_MOSFET_IRLZ44N
#define ALARM_USE_MOSFET_IRLZ44N 0
#endif
#ifndef ALARM_USE_MOSFET_AO3400A
#define ALARM_USE_MOSFET_AO3400A 0
#endif
#ifndef ALARM_USE_MOSFET_IRLML6344
#define ALARM_USE_MOSFET_IRLML6344 0
#endif

/* Pines de control de MOSFET (GPIO PWM) */
#ifndef ALARM_PIN_MOSFET_SIREN_PATTERN
#define ALARM_PIN_MOSFET_SIREN_PATTERN -1
#endif
#ifndef ALARM_PIN_MOSFET_LIGHT_PATTERN
#define ALARM_PIN_MOSFET_LIGHT_PATTERN -1
#endif
#ifndef ALARM_PIN_MOSFET_AUX_PATTERN
#define ALARM_PIN_MOSFET_AUX_PATTERN -1
#endif

/* Validación: máximo un tipo de MOSFET activo como driver principal */
#if (ALARM_USE_MOSFET_IRLZ44N + ALARM_USE_MOSFET_AO3400A + ALARM_USE_MOSFET_IRLML6344) > 1
#error "Solo un tipo de MOSFET puede estar activo como driver principal (ALARM_USE_MOSFET_*)."
#endif

/* --- CAN Bus --- */
#ifndef ALARM_PIN_CAN_TX
#define ALARM_PIN_CAN_TX 5
#endif
#ifndef ALARM_PIN_CAN_RX
#define ALARM_PIN_CAN_RX 4
#endif
#ifndef ALARM_PIN_CAN_TERM
#define ALARM_PIN_CAN_TERM -1
#endif

/* --- RS-485 --- */
#ifndef ALARM_PIN_RS485_TX
#define ALARM_PIN_RS485_TX 17
#endif
#ifndef ALARM_PIN_RS485_RX
#define ALARM_PIN_RS485_RX 16
#endif
#ifndef ALARM_PIN_RS485_DE_RE
#define ALARM_PIN_RS485_DE_RE 18
#endif

/* --- Ethernet MAC nativa (RMII/MII, targets con EMAC) --- */
#ifndef ALARM_PIN_ETH_MDC
#define ALARM_PIN_ETH_MDC 23
#endif
#ifndef ALARM_PIN_ETH_MDIO
#define ALARM_PIN_ETH_MDIO 18
#endif
#ifndef ALARM_PIN_ETH_CLK
#define ALARM_PIN_ETH_CLK -1
#endif
#ifndef ALARM_PIN_ETH_CRS_DV
#define ALARM_PIN_ETH_CRS_DV -1
#endif
#ifndef ALARM_PIN_ETH_RXD0
#define ALARM_PIN_ETH_RXD0 -1
#endif
#ifndef ALARM_PIN_ETH_RXD1
#define ALARM_PIN_ETH_RXD1 -1
#endif
#ifndef ALARM_PIN_ETH_TX_EN
#define ALARM_PIN_ETH_TX_EN -1
#endif
#ifndef ALARM_PIN_ETH_TXD0
#define ALARM_PIN_ETH_TXD0 -1
#endif
#ifndef ALARM_PIN_ETH_TXD1
#define ALARM_PIN_ETH_TXD1 -1
#endif
#ifndef ALARM_PIN_ETH_PHY_POWER
#define ALARM_PIN_ETH_PHY_POWER -1
#endif
#ifndef ALARM_PIN_ETH_PHY_ADDR
#define ALARM_PIN_ETH_PHY_ADDR 0
#endif
#ifndef ALARM_PIN_ETH_PHY_RESET
#define ALARM_PIN_ETH_PHY_RESET -1
#endif

/* --- Ethernet SPI (chips sin MAC nativa: W5500, ENC28J60, DM9051, CH390, KSZ8851SNL) --- */
#ifndef ALARM_PIN_ETH_SPI_CS
#define ALARM_PIN_ETH_SPI_CS 5
#endif
#ifndef ALARM_PIN_ETH_SPI_INT
#define ALARM_PIN_ETH_SPI_INT -1
#endif
#ifndef ALARM_PIN_ETH_SPI_RESET
#define ALARM_PIN_ETH_SPI_RESET -1
#endif
#ifndef ALARM_PIN_ETH_SPI_CLK
#define ALARM_PIN_ETH_SPI_CLK 18
#endif
#ifndef ALARM_PIN_ETH_SPI_MISO
#define ALARM_PIN_ETH_SPI_MISO 19
#endif
#ifndef ALARM_PIN_ETH_SPI_MOSI
#define ALARM_PIN_ETH_SPI_MOSI 23
#endif

/* --- RF (CC1101) --- */
#ifndef ALARM_PIN_RF_CS
#define ALARM_PIN_RF_CS 15
#endif
#ifndef ALARM_PIN_RF_GDO0
#define ALARM_PIN_RF_GDO0 27
#endif
#ifndef ALARM_PIN_RF_GDO2
#define ALARM_PIN_RF_GDO2 -1
#endif

/* --- RF (receptores simples OOK/FSK: WL700, SYN480R, RXB6, RXB61) --- */
/* Pin de datos del receptor (1 GPIO, interrupción por flanco). */
#ifndef ALARM_PIN_RF_DATA
#define ALARM_PIN_RF_DATA 34
#endif

/* --- CAN Bus (transceptor físico: SN65HVD230 / TJA1051) --- */
/* Pin STBY del transceptor CAN (-1 si no se usa). */
#ifndef ALARM_PIN_CAN_STBY
#define ALARM_PIN_CAN_STBY -1
#endif

/* --- Expansor SPI --- */
#ifndef ALARM_PIN_EXPANSOR_SPI_CLK
#define ALARM_PIN_EXPANSOR_SPI_CLK 18
#endif
#ifndef ALARM_PIN_EXPANSOR_SPI_MISO
#define ALARM_PIN_EXPANSOR_SPI_MISO 19
#endif
#ifndef ALARM_PIN_EXPANSOR_SPI_MOSI
#define ALARM_PIN_EXPANSOR_SPI_MOSI 23
#endif
#ifndef ALARM_PIN_EXPANSOR_SPI_CS0
#define ALARM_PIN_EXPANSOR_SPI_CS0 5
#endif
#ifndef ALARM_PIN_EXPANSOR_SPI_CS1
#define ALARM_PIN_EXPANSOR_SPI_CS1 6
#endif

/* --- RTC --- */
#ifndef ALARM_PIN_RTC_SPI_CS
#define ALARM_PIN_RTC_SPI_CS 5
#endif
#ifndef ALARM_PIN_RTC_I2C_SDA
#define ALARM_PIN_RTC_I2C_SDA 21
#endif
#ifndef ALARM_PIN_RTC_I2C_SCL
#define ALARM_PIN_RTC_I2C_SCL 22
#endif

/* --- Expansor I2C (shared I2C bus for ADS1115, MCP23017, PCF8575) --- */
#ifndef ALARM_PIN_EXPANSOR_I2C_SDA
#define ALARM_PIN_EXPANSOR_I2C_SDA 21
#endif
#ifndef ALARM_PIN_EXPANSOR_I2C_SCL
#define ALARM_PIN_EXPANSOR_I2C_SCL 22
#endif
#ifndef ALARM_PIN_EXPANSOR_I2C_PORT
#define ALARM_PIN_EXPANSOR_I2C_PORT 0
#endif

/* --- Expansor SPI Chip Select GPIOs (one per expansor) --- */
#ifndef ALARM_PIN_EXPANSOR_SPI_CS0
#define ALARM_PIN_EXPANSOR_SPI_CS0 5
#endif
#ifndef ALARM_PIN_EXPANSOR_SPI_CS1
#define ALARM_PIN_EXPANSOR_SPI_CS1 6
#endif
#ifndef ALARM_PIN_EXPANSOR_SPI_CS2
#define ALARM_PIN_EXPANSOR_SPI_CS2 7
#endif
#ifndef ALARM_PIN_EXPANSOR_SPI_CS3
#define ALARM_PIN_EXPANSOR_SPI_CS3 8
#endif
#ifndef ALARM_PIN_EXPANSOR_SPI_CS4
#define ALARM_PIN_EXPANSOR_SPI_CS4 9
#endif
#ifndef ALARM_PIN_EXPANSOR_SPI_CS5
#define ALARM_PIN_EXPANSOR_SPI_CS5 10
#endif
#ifndef ALARM_PIN_EXPANSOR_SPI_CS6
#define ALARM_PIN_EXPANSOR_SPI_CS6 11
#endif
#ifndef ALARM_PIN_EXPANSOR_SPI_CS7
#define ALARM_PIN_EXPANSOR_SPI_CS7 12
#endif

/* --- Power Monitor --- */
#ifndef ALARM_PIN_MAINS_DETECT
#define ALARM_PIN_MAINS_DETECT -1
#endif

/* --- Ethernet (LAN8720 RMII) --- */
#ifndef ALARM_PIN_ETH_MDC
#define ALARM_PIN_ETH_MDC 23
#endif
#ifndef ALARM_PIN_ETH_MDIO
#define ALARM_PIN_ETH_MDIO 18
#endif

/* ============================================================================
 * 3. PARÁMETROS DE COMPORTAMIENTO
 * ============================================================================ */

#ifndef ALARM_MAX_ZONES
#define ALARM_MAX_ZONES 64
#endif
#ifndef ALARM_MAX_EXPANSORS
#define ALARM_MAX_EXPANSORS 8
#endif
#ifndef ALARM_MAX_RF_REMOTES
#define ALARM_MAX_RF_REMOTES 32
#endif
#ifndef ALARM_MAX_WIEGAND_CARDS
#define ALARM_MAX_WIEGAND_CARDS 256
#endif
#ifndef ALARM_MAX_USERS
#define ALARM_MAX_USERS 64
#endif

#ifndef ALARM_ZONE_DEBOUNCE_MIN_MS
#define ALARM_ZONE_DEBOUNCE_MIN_MS 50
#endif
#ifndef ALARM_ZONE_DEBOUNCE_MAX_MS
#define ALARM_ZONE_DEBOUNCE_MAX_MS 500
#endif

#ifndef ALARM_EXIT_DELAY_MIN
#define ALARM_EXIT_DELAY_MIN 30
#endif
#ifndef ALARM_EXIT_DELAY_MAX
#define ALARM_EXIT_DELAY_MAX 300
#endif
#ifndef ALARM_ENTRY_DELAY_MIN
#define ALARM_ENTRY_DELAY_MIN 10
#endif
#ifndef ALARM_ENTRY_DELAY_MAX
#define ALARM_ENTRY_DELAY_MAX 60
#endif
#ifndef ALARM_SIREN_TIMEOUT_MIN
#define ALARM_SIREN_TIMEOUT_MIN 60
#endif
#ifndef ALARM_SIREN_TIMEOUT_MAX
#define ALARM_SIREN_TIMEOUT_MAX 300
#endif
#ifndef ALARM_LOCKOUT_ATTEMPTS
#define ALARM_LOCKOUT_ATTEMPTS 5
#endif
#ifndef ALARM_LOCKOUT_DURATION_MIN
#define ALARM_LOCKOUT_DURATION_MIN 5
#endif
#ifndef ALARM_LOCKOUT_DURATION_MAX
#define ALARM_LOCKOUT_DURATION_MAX 30
#endif

#ifndef ALARM_SIREN_PWM_FREQ_HZ
#define ALARM_SIREN_PWM_FREQ_HZ 1000
#endif

#ifndef ALARM_POWER_BATTERY_NOMINAL_V
#define ALARM_POWER_BATTERY_NOMINAL_V 120  /* x0.1V -> 12.0V */
#endif
#ifndef ALARM_POWER_BATTERY_LOW_V
#define ALARM_POWER_BATTERY_LOW_V 115      /* 11.5V */
#endif
#ifndef ALARM_POWER_BATTERY_CRITICAL_V
#define ALARM_POWER_BATTERY_CRITICAL_V 105 /* 10.5V */
#endif
#ifndef ALARM_POWER_BATTERY_CAPACITY_AH
#define ALARM_POWER_BATTERY_CAPACITY_AH 70 /* x0.1Ah -> 7.0Ah */
#endif
#ifndef ALARM_POWER_POLL_INTERVAL_MS
#define ALARM_POWER_POLL_INTERVAL_MS 5000
#endif

#ifndef ALARM_WEB_SERVER_PORT
#define ALARM_WEB_SERVER_PORT 80
#endif
#ifndef ALARM_WEB_SERVER_SSL_PORT
#define ALARM_WEB_SERVER_SSL_PORT 443
#endif
#ifndef ALARM_WEB_MAX_URI_HANDLERS
#define ALARM_WEB_MAX_URI_HANDLERS 64
#endif
#ifndef ALARM_WEB_SESSION_TIMEOUT_MIN
#define ALARM_WEB_SESSION_TIMEOUT_MIN 30
#endif

#ifndef ALARM_LOG_SIZE_KB
#define ALARM_LOG_SIZE_KB 512
#endif
#ifndef ALARM_LOG_BLOCK_SIZE
#define ALARM_LOG_BLOCK_SIZE 4096
#endif
#ifndef ALARM_LOG_INDEX_CACHE_SIZE
#define ALARM_LOG_INDEX_CACHE_SIZE 1000
#endif
#ifndef ALARM_CONFIG_BACKUP_COUNT
#define ALARM_CONFIG_BACKUP_COUNT 3
#endif
#ifndef ALARM_PIN_ITERATIONS
#define ALARM_PIN_ITERATIONS 100000
#endif

#ifndef ALARM_RTC_SYNC_INTERVAL_HOURS
#define ALARM_RTC_SYNC_INTERVAL_HOURS 6
#endif
#ifndef ALARM_RTC_32KHZ_OUTPUT
#define ALARM_RTC_32KHZ_OUTPUT 0
#endif

#ifndef ALARM_EXPANSOR_POLL_INTERVAL_MS
#define ALARM_EXPANSOR_POLL_INTERVAL_MS 100
#endif
#ifndef ALARM_EXPANSOR_SPI_SPEED_HZ
#define ALARM_EXPANSOR_SPI_SPEED_HZ 1000000
#endif
#ifndef ALARM_EXPANSOR_AUTO_DETECT
#define ALARM_EXPANSOR_AUTO_DETECT 1
#endif

#ifndef ALARM_ADC_CALIBRATION
#define ALARM_ADC_CALIBRATION 1
#endif
#ifndef ALARM_EOL_SAMPLE_COUNT
#define ALARM_EOL_SAMPLE_COUNT 16
#endif
#ifndef ALARM_DEOL_SAMPLE_COUNT
#define ALARM_DEOL_SAMPLE_COUNT 32
#endif

#ifndef ALARM_WEBHOOK_BATCH_SIZE
#define ALARM_WEBHOOK_BATCH_SIZE 50
#endif
#ifndef ALARM_WEBHOOK_BATCH_INTERVAL_MS
#define ALARM_WEBHOOK_BATCH_INTERVAL_MS 10000
#endif

/* MQTT */
#ifndef ALARM_MQTT_BROKER_URI
#define ALARM_MQTT_BROKER_URI "mqtt://localhost:1883"
#endif
#ifndef ALARM_MQTT_CLIENT_ID
#define ALARM_MQTT_CLIENT_ID "alarm-%MAC%"
#endif
#ifndef ALARM_MQTT_USERNAME
#define ALARM_MQTT_USERNAME ""
#endif
#ifndef ALARM_MQTT_PASSWORD
#define ALARM_MQTT_PASSWORD ""
#endif
#ifndef ALARM_MQTT_KEEPALIVE_S
#define ALARM_MQTT_KEEPALIVE_S 60
#endif
#ifndef ALARM_MQTT_QOS
#define ALARM_MQTT_QOS 1
#endif
#ifndef ALARM_MQTT_RETAIN
#define ALARM_MQTT_RETAIN 1
#endif

/* Home Assistant */
#ifndef ALARM_HA_DISCOVERY_PREFIX
#define ALARM_HA_DISCOVERY_PREFIX "homeassistant"
#endif
#ifndef ALARM_HA_DEVICE_NAME
#define ALARM_HA_DEVICE_NAME "ESP32 Alarm System"
#endif
#ifndef ALARM_HA_UNIQUE_ID
#define ALARM_HA_UNIQUE_ID "esp32-alarm-%MAC%"
#endif

/* RTC Type selection (choice en Kconfig: 0=DS3234,1=PCF2129,2=DS1305,3=DS1302,4=DS3231,5=None) */
#ifndef ALARM_RTC_TYPE
#define ALARM_RTC_TYPE 4
#endif
#define ALARM_RTC_DS3234 (ALARM_RTC_TYPE == 0)
#define ALARM_RTC_PCF2129 (ALARM_RTC_TYPE == 1)
#define ALARM_RTC_DS1305 (ALARM_RTC_TYPE == 2)
#define ALARM_RTC_DS1302 (ALARM_RTC_TYPE == 3)
#define ALARM_RTC_DS3231 (ALARM_RTC_TYPE == 4)
#define ALARM_RTC_NONE (ALARM_RTC_TYPE == 5)

/* ============================================================================
 * 4. MAPEO A CONFIG_ALARM_* (compatibilidad con componentes existentes)
 *
 * Los componentes leen CONFIG_ALARM_* desde sdkconfig (Kconfig). Si Kconfig
 * no los define, aquí se proveen los valores desde config_master.h.
 * Este es el PUNTO ÚNICO: cambiar un valor aquí se refleja en todo el build.
 * ============================================================================ */

/* Feature flags */
#ifndef CONFIG_ALARM_HAS_WIFI
#define CONFIG_ALARM_HAS_WIFI ALARM_USE_WIFI
#endif
#ifndef CONFIG_ALARM_HAS_ETHERNET
#define CONFIG_ALARM_HAS_ETHERNET ALARM_USE_ETHERNET
#endif

/* Ethernet chip selection (uno activo a la vez) */
#ifndef CONFIG_ALARM_HAS_ETH_LAN8720
#define CONFIG_ALARM_HAS_ETH_LAN8720 ALARM_USE_ETH_LAN8720
#endif
#ifndef CONFIG_ALARM_HAS_ETH_RTL8201
#define CONFIG_ALARM_HAS_ETH_RTL8201 ALARM_USE_ETH_RTL8201
#endif
#ifndef CONFIG_ALARM_HAS_ETH_DP83848
#define CONFIG_ALARM_HAS_ETH_DP83848 ALARM_USE_ETH_DP83848
#endif
#ifndef CONFIG_ALARM_HAS_ETH_KSZ8041
#define CONFIG_ALARM_HAS_ETH_KSZ8041 ALARM_USE_ETH_KSZ8041
#endif
#ifndef CONFIG_ALARM_HAS_ETH_KSZ8081
#define CONFIG_ALARM_HAS_ETH_KSZ8081 ALARM_USE_ETH_KSZ8081
#endif
#ifndef CONFIG_ALARM_HAS_ETH_LAN8670
#define CONFIG_ALARM_HAS_ETH_LAN8670 ALARM_USE_ETH_LAN8670
#endif
#ifndef CONFIG_ALARM_HAS_ETH_IP101
#define CONFIG_ALARM_HAS_ETH_IP101 ALARM_USE_ETH_IP101
#endif
#ifndef CONFIG_ALARM_HAS_ETH_W5500
#define CONFIG_ALARM_HAS_ETH_W5500 ALARM_USE_ETH_W5500
#endif
#ifndef CONFIG_ALARM_HAS_ETH_ENC28J60
#define CONFIG_ALARM_HAS_ETH_ENC28J60 ALARM_USE_ETH_ENC28J60
#endif
#ifndef CONFIG_ALARM_HAS_ETH_DM9051
#define CONFIG_ALARM_HAS_ETH_DM9051 ALARM_USE_ETH_DM9051
#endif
#ifndef CONFIG_ALARM_HAS_ETH_CH390
#define CONFIG_ALARM_HAS_ETH_CH390 ALARM_USE_ETH_CH390
#endif
#ifndef CONFIG_ALARM_HAS_ETH_KSZ8851SNL
#define CONFIG_ALARM_HAS_ETH_KSZ8851SNL ALARM_USE_ETH_KSZ8851SNL
#endif

/* Tipo de interfaz Ethernet */
#ifndef CONFIG_ALARM_ETH_MAC_NATIVE
#define CONFIG_ALARM_ETH_MAC_NATIVE (ALARM_USE_ETH_LAN8720 || ALARM_USE_ETH_RTL8201 || \
                                     ALARM_USE_ETH_DP83848 || ALARM_USE_ETH_KSZ8041 || \
                                     ALARM_USE_ETH_KSZ8081 || ALARM_USE_ETH_LAN8670 || \
                                     ALARM_USE_ETH_IP101)
#endif
#ifndef CONFIG_ALARM_ETH_SPI
#define CONFIG_ALARM_ETH_SPI (ALARM_USE_ETH_W5500 || ALARM_USE_ETH_ENC28J60 || \
                              ALARM_USE_ETH_DM9051 || ALARM_USE_ETH_CH390 || \
                              ALARM_USE_ETH_KSZ8851SNL)
#endif

#ifndef CONFIG_ALARM_HAS_CAN
#define CONFIG_ALARM_HAS_CAN ALARM_USE_CAN
#endif
#ifndef CONFIG_ALARM_HAS_RS485
#define CONFIG_ALARM_HAS_RS485 ALARM_USE_RS485
#endif
#ifndef CONFIG_ALARM_HAS_RF
#define CONFIG_ALARM_HAS_RF ALARM_USE_RF
#endif
#ifndef CONFIG_ALARM_HAS_WIEGAND
#define CONFIG_ALARM_HAS_WIEGAND ALARM_USE_WIEGAND
#endif

/* Relés de alarma (driver uno activo a la vez) */
#ifndef CONFIG_ALARM_HAS_RELAY_DRIVER_TPIC6B595
#define CONFIG_ALARM_HAS_RELAY_DRIVER_TPIC6B595 ALARM_USE_RELAY_DRIVER_TPIC6B595
#endif
#ifndef CONFIG_ALARM_HAS_RELAY_DRIVER_74HC595
#define CONFIG_ALARM_HAS_RELAY_DRIVER_74HC595 ALARM_USE_RELAY_DRIVER_74HC595
#endif
#ifndef CONFIG_ALARM_HAS_RELAY_DRIVER_MCP23S17
#define CONFIG_ALARM_HAS_RELAY_DRIVER_MCP23S17 ALARM_USE_RELAY_DRIVER_MCP23S17
#endif
#ifndef CONFIG_ALARM_HAS_RELAY_DRIVER_ULN2803
#define CONFIG_ALARM_HAS_RELAY_DRIVER_ULN2803 ALARM_USE_RELAY_DRIVER_ULN2803
#endif

/* MOSFETs para patrones personalizados */
#ifndef CONFIG_ALARM_HAS_MOSFET_IRLZ44N
#define CONFIG_ALARM_HAS_MOSFET_IRLZ44N ALARM_USE_MOSFET_IRLZ44N
#endif
#ifndef CONFIG_ALARM_HAS_MOSFET_AO3400A
#define CONFIG_ALARM_HAS_MOSFET_AO3400A ALARM_USE_MOSFET_AO3400A
#endif
#ifndef CONFIG_ALARM_HAS_MOSFET_IRLML6344
#define CONFIG_ALARM_HAS_MOSFET_IRLML6344 ALARM_USE_MOSFET_IRLML6344
#endif

/* Pines de MOSFET */
#ifndef CONFIG_ALARM_MOSFET_SIREN_PATTERN_GPIO
#define CONFIG_ALARM_MOSFET_SIREN_PATTERN_GPIO ALARM_PIN_MOSFET_SIREN_PATTERN
#endif
#ifndef CONFIG_ALARM_MOSFET_LIGHT_PATTERN_GPIO
#define CONFIG_ALARM_MOSFET_LIGHT_PATTERN_GPIO ALARM_PIN_MOSFET_LIGHT_PATTERN
#endif
#ifndef CONFIG_ALARM_MOSFET_AUX_PATTERN_GPIO
#define CONFIG_ALARM_MOSFET_AUX_PATTERN_GPIO ALARM_PIN_MOSFET_AUX_PATTERN
#endif

/* Seguridad física y resiliencia */
#ifndef CONFIG_ALARM_USE_TAMPER_SWITCH
#define CONFIG_ALARM_USE_TAMPER_SWITCH ALARM_USE_TAMPER_SWITCH
#endif
#ifndef CONFIG_ALARM_USE_HW_WATCHDOG
#define CONFIG_ALARM_USE_HW_WATCHDOG ALARM_USE_HW_WATCHDOG
#endif
#ifndef CONFIG_ALARM_USE_CELLULAR
#define CONFIG_ALARM_USE_CELLULAR ALARM_USE_CELLULAR
#endif
#ifndef CONFIG_ALARM_USE_RTC_BATTERY_BACKUP
#define CONFIG_ALARM_USE_RTC_BATTERY_BACKUP ALARM_USE_RTC_BATTERY_BACKUP
#endif
#ifndef CONFIG_ALARM_USE_STATE_PERSISTENCE
#define CONFIG_ALARM_USE_STATE_PERSISTENCE ALARM_USE_STATE_PERSISTENCE
#endif

/* Acceso web y Wi-Fi */
#ifndef CONFIG_ALARM_USE_WEB_ACCESS_AP_ONLY
#define CONFIG_ALARM_USE_WEB_ACCESS_AP_ONLY ALARM_USE_WEB_ACCESS_AP_ONLY
#endif
#ifndef CONFIG_ALARM_USE_WEB_ACCESS_ETH_ONLY
#define CONFIG_ALARM_USE_WEB_ACCESS_ETH_ONLY ALARM_USE_WEB_ACCESS_ETH_ONLY
#endif
#ifndef CONFIG_ALARM_USE_WEB_ACCESS_BOTH
#define CONFIG_ALARM_USE_WEB_ACCESS_BOTH ALARM_USE_WEB_ACCESS_BOTH
#endif
#ifndef CONFIG_ALARM_USE_WIFI_MODE_STA
#define CONFIG_ALARM_USE_WIFI_MODE_STA ALARM_USE_WIFI_MODE_STA
#endif
#ifndef CONFIG_ALARM_USE_WIFI_MODE_AP
#define CONFIG_ALARM_USE_WIFI_MODE_AP ALARM_USE_WIFI_MODE_AP
#endif
#ifndef CONFIG_ALARM_USE_WIFI_MODE_AP_STA
#define CONFIG_ALARM_USE_WIFI_MODE_AP_STA ALARM_USE_WIFI_MODE_AP_STA
#endif
#ifndef CONFIG_ALARM_USE_WIFI_WEB_CONFIG
#define CONFIG_ALARM_USE_WIFI_WEB_CONFIG ALARM_USE_WIFI_WEB_CONFIG
#endif
#ifndef CONFIG_ALARM_WEB_AP_SSID
#define CONFIG_ALARM_WEB_AP_SSID ALARM_WEB_AP_SSID
#endif
#ifndef CONFIG_ALARM_WEB_AP_PASSWORD
#define CONFIG_ALARM_WEB_AP_PASSWORD ALARM_WEB_AP_PASSWORD
#endif
#ifndef CONFIG_ALARM_WEB_AP_CHANNEL
#define CONFIG_ALARM_WEB_AP_CHANNEL ALARM_WEB_AP_CHANNEL
#endif

/* Elementos de relé */
#ifndef CONFIG_ALARM_USE_RELAY_SIREN_INTERNAL
#define CONFIG_ALARM_USE_RELAY_SIREN_INTERNAL ALARM_USE_RELAY_SIREN_INTERNAL
#endif
#ifndef CONFIG_ALARM_USE_RELAY_SIREN_EXTERNAL
#define CONFIG_ALARM_USE_RELAY_SIREN_EXTERNAL ALARM_USE_RELAY_SIREN_EXTERNAL
#endif
#ifndef CONFIG_ALARM_USE_RELAY_LIGHT
#define CONFIG_ALARM_USE_RELAY_LIGHT ALARM_USE_RELAY_LIGHT
#endif
#ifndef CONFIG_ALARM_USE_RELAY_AUX1
#define CONFIG_ALARM_USE_RELAY_AUX1 ALARM_USE_RELAY_AUX1
#endif
#ifndef CONFIG_ALARM_USE_RELAY_AUX2
#define CONFIG_ALARM_USE_RELAY_AUX2 ALARM_USE_RELAY_AUX2
#endif
#ifndef CONFIG_ALARM_USE_RELAY_AUX3
#define CONFIG_ALARM_USE_RELAY_AUX3 ALARM_USE_RELAY_AUX3
#endif
#ifndef CONFIG_ALARM_USE_RELAY_AUX4
#define CONFIG_ALARM_USE_RELAY_AUX4 ALARM_USE_RELAY_AUX4
#endif

#ifndef CONFIG_ALARM_HAS_EXPANSOR_SPI
#define CONFIG_ALARM_HAS_EXPANSOR_SPI ALARM_USE_EXPANSOR_SPI
#endif
#ifndef CONFIG_ALARM_HAS_RTC
#define CONFIG_ALARM_HAS_RTC ALARM_USE_RTC
#endif

#ifndef CONFIG_ALARM_USE_EXPANSOR_MCP3008
#define CONFIG_ALARM_USE_EXPANSOR_MCP3008 ALARM_USE_EXPANSOR_MCP3008
#endif
#ifndef CONFIG_ALARM_USE_EXPANSOR_MCP3208
#define CONFIG_ALARM_USE_EXPANSOR_MCP3208 ALARM_USE_EXPANSOR_MCP3208
#endif
#ifndef CONFIG_ALARM_USE_EXPANSOR_ADS1115
#define CONFIG_ALARM_USE_EXPANSOR_ADS1115 ALARM_USE_EXPANSOR_ADS1115
#endif
#ifndef CONFIG_ALARM_USE_EXPANSOR_MCP23017
#define CONFIG_ALARM_USE_EXPANSOR_MCP23017 ALARM_USE_EXPANSOR_MCP23017
#endif
#ifndef CONFIG_ALARM_USE_EXPANSOR_MCP23S17
#define CONFIG_ALARM_USE_EXPANSOR_MCP23S17 ALARM_USE_EXPANSOR_MCP23S17
#endif
#ifndef CONFIG_ALARM_USE_EXPANSOR_PCF8575
#define CONFIG_ALARM_USE_EXPANSOR_PCF8575 ALARM_USE_EXPANSOR_PCF8575
#endif
#ifndef CONFIG_ALARM_USE_EXPANSOR_74HC165
#define CONFIG_ALARM_USE_EXPANSOR_74HC165 ALARM_USE_EXPANSOR_74HC165
#endif
#ifndef CONFIG_ALARM_USE_EXPANSOR_74HC595
#define CONFIG_ALARM_USE_EXPANSOR_74HC595 ALARM_USE_EXPANSOR_74HC595
#endif
#ifndef CONFIG_ALARM_USE_EXPANSOR_74LVC138A
#define CONFIG_ALARM_USE_EXPANSOR_74LVC138A ALARM_USE_EXPANSOR_74LVC138A
#endif
#ifndef CONFIG_ALARM_USE_EXPANSOR_SC16IS750
#define CONFIG_ALARM_USE_EXPANSOR_SC16IS750 ALARM_USE_EXPANSOR_SC16IS750
#endif
#ifndef CONFIG_ALARM_USE_EXPANSOR_SC16IS762
#define CONFIG_ALARM_USE_EXPANSOR_SC16IS762 ALARM_USE_EXPANSOR_SC16IS762
#endif
#ifndef CONFIG_ALARM_USE_EXPANSOR_SC16IS752
#define CONFIG_ALARM_USE_EXPANSOR_SC16IS752 ALARM_USE_EXPANSOR_SC16IS752
#endif
#ifndef CONFIG_ALARM_USE_EXPANSOR_SC18IS606
#define CONFIG_ALARM_USE_EXPANSOR_SC18IS606 ALARM_USE_EXPANSOR_SC18IS606
#endif
#ifndef CONFIG_ALARM_USE_EXPANSOR_SC18IS600
#define CONFIG_ALARM_USE_EXPANSOR_SC18IS600 ALARM_USE_EXPANSOR_SC18IS600
#endif
#ifndef CONFIG_ALARM_USE_EXPANSOR_SC18IS604
#define CONFIG_ALARM_USE_EXPANSOR_SC18IS604 ALARM_USE_EXPANSOR_SC18IS604
#endif
#ifndef CONFIG_ALARM_HAS_POWER_MONITOR
#define CONFIG_ALARM_HAS_POWER_MONITOR ALARM_USE_POWER_MONITOR
#endif
#ifndef CONFIG_ALARM_HAS_PSRAM
#define CONFIG_ALARM_HAS_PSRAM ALARM_USE_PSRAM
#endif
#ifndef CONFIG_ALARM_HTTPS_ENABLE
#define CONFIG_ALARM_HTTPS_ENABLE ALARM_USE_HTTPS
#endif
#ifndef CONFIG_ALARM_OTA_SIGNED
#define CONFIG_ALARM_OTA_SIGNED ALARM_USE_OTA_SIGNED
#endif
#ifndef CONFIG_ALARM_AUTO_REARM
#define CONFIG_ALARM_AUTO_REARM ALARM_USE_AUTO_REARM
#endif
#ifndef CONFIG_ALARM_AUTO_UNBYPASS_ON_DISARM
#define CONFIG_ALARM_AUTO_UNBYPASS_ON_DISARM ALARM_USE_AUTO_UNBYPASS_ON_DISARM
#endif

/* Pines GPIO */
#ifndef CONFIG_ALARM_WIEGAND_D0_GPIO
#define CONFIG_ALARM_WIEGAND_D0_GPIO ALARM_PIN_WIEGAND_D0
#endif
#ifndef CONFIG_ALARM_WIEGAND_D1_GPIO
#define CONFIG_ALARM_WIEGAND_D1_GPIO ALARM_PIN_WIEGAND_D1
#endif

/* Pines traductores de nivel Wiegand */
#ifndef CONFIG_ALARM_WIEGAND_LEVEL_SHIFTER_D0_IN_GPIO
#define CONFIG_ALARM_WIEGAND_LEVEL_SHIFTER_D0_IN_GPIO ALARM_PIN_WIEGAND_LEVEL_SHIFTER_D0_IN
#endif
#ifndef CONFIG_ALARM_WIEGAND_LEVEL_SHIFTER_D0_OUT_GPIO
#define CONFIG_ALARM_WIEGAND_LEVEL_SHIFTER_D0_OUT_GPIO ALARM_PIN_WIEGAND_LEVEL_SHIFTER_D0_OUT
#endif
#ifndef CONFIG_ALARM_WIEGAND_LEVEL_SHIFTER_D1_IN_GPIO
#define CONFIG_ALARM_WIEGAND_LEVEL_SHIFTER_D1_IN_GPIO ALARM_PIN_WIEGAND_LEVEL_SHIFTER_D1_IN
#endif
#ifndef CONFIG_ALARM_WIEGAND_LEVEL_SHIFTER_D1_OUT_GPIO
#define CONFIG_ALARM_WIEGAND_LEVEL_SHIFTER_D1_OUT_GPIO ALARM_PIN_WIEGAND_LEVEL_SHIFTER_D1_OUT
#endif

/* Pines de Seguridad Física y Resiliencia */
#ifndef CONFIG_ALARM_TAMPER_CABINET_GPIO
#define CONFIG_ALARM_TAMPER_CABINET_GPIO ALARM_PIN_TAMPER_CABINET
#endif
#ifndef CONFIG_ALARM_TAMPER_WALL_GPIO
#define CONFIG_ALARM_TAMPER_WALL_GPIO ALARM_PIN_TAMPER_WALL
#endif

#ifndef CONFIG_ALARM_HW_WATCHDOG_RESET_GPIO
#define CONFIG_ALARM_HW_WATCHDOG_RESET_GPIO ALARM_PIN_HW_WATCHDOG_RESET
#endif
#ifndef CONFIG_ALARM_HW_WATCHDOG_WDI_GPIO
#define CONFIG_ALARM_HW_WATCHDOG_WDI_GPIO ALARM_PIN_HW_WATCHDOG_WDI
#endif

#ifndef CONFIG_ALARM_CELLULAR_UART_TX_GPIO
#define CONFIG_ALARM_CELLULAR_UART_TX_GPIO ALARM_PIN_CELLULAR_UART_TX
#endif
#ifndef CONFIG_ALARM_CELLULAR_UART_RX_GPIO
#define CONFIG_ALARM_CELLULAR_UART_RX_GPIO ALARM_PIN_CELLULAR_UART_RX
#endif
#ifndef CONFIG_ALARM_CELLULAR_PWR_KEY_GPIO
#define CONFIG_ALARM_CELLULAR_PWR_KEY_GPIO ALARM_PIN_CELLULAR_PWR_KEY
#endif
#ifndef CONFIG_ALARM_CELLULAR_RESET_GPIO
#define CONFIG_ALARM_CELLULAR_RESET_GPIO ALARM_PIN_CELLULAR_RESET
#endif
#ifndef CONFIG_ALARM_CELLULAR_DTR_GPIO
#define CONFIG_ALARM_CELLULAR_DTR_GPIO ALARM_PIN_CELLULAR_DTR
#endif

#ifndef CONFIG_ALARM_RTC_BATTERY_SDA_GPIO
#define CONFIG_ALARM_RTC_BATTERY_SDA_GPIO ALARM_PIN_RTC_BATTERY_SDA
#endif
#ifndef CONFIG_ALARM_RTC_BATTERY_SCL_GPIO
#define CONFIG_ALARM_RTC_BATTERY_SCL_GPIO ALARM_PIN_RTC_BATTERY_SCL
#endif

/* Pines de relés de alarma */
#ifndef CONFIG_ALARM_RELAY_SIREN_INTERNAL_GPIO
#define CONFIG_ALARM_RELAY_SIREN_INTERNAL_GPIO ALARM_PIN_RELAY_SIREN_INTERNAL
#endif
#ifndef CONFIG_ALARM_RELAY_SIREN_EXTERNAL_GPIO
#define CONFIG_ALARM_RELAY_SIREN_EXTERNAL_GPIO ALARM_PIN_RELAY_SIREN_EXTERNAL
#endif
#ifndef CONFIG_ALARM_RELAY_LIGHT_GPIO
#define CONFIG_ALARM_RELAY_LIGHT_GPIO ALARM_PIN_RELAY_LIGHT
#endif
#ifndef CONFIG_ALARM_RELAY_AUX1_GPIO
#define CONFIG_ALARM_RELAY_AUX1_GPIO ALARM_PIN_RELAY_AUX1
#endif
#ifndef CONFIG_ALARM_RELAY_AUX2_GPIO
#define CONFIG_ALARM_RELAY_AUX2_GPIO ALARM_PIN_RELAY_AUX2
#endif
#ifndef CONFIG_ALARM_RELAY_AUX3_GPIO
#define CONFIG_ALARM_RELAY_AUX3_GPIO ALARM_PIN_RELAY_AUX3
#endif
#ifndef CONFIG_ALARM_RELAY_AUX4_GPIO
#define CONFIG_ALARM_RELAY_AUX4_GPIO ALARM_PIN_RELAY_AUX4
#endif

/* Teclados Wiegand */
#ifndef CONFIG_ALARM_USE_WIEGAND_KEYPAD_NUMERIC
#define CONFIG_ALARM_USE_WIEGAND_KEYPAD_NUMERIC ALARM_USE_WIEGAND_KEYPAD_NUMERIC
#endif
#ifndef CONFIG_ALARM_USE_WIEGAND_KEYPAD_RFID
#define CONFIG_ALARM_USE_WIEGAND_KEYPAD_RFID ALARM_USE_WIEGAND_KEYPAD_RFID
#endif
#ifndef CONFIG_ALARM_USE_WIEGAND_KEYPAD_DISPLAY
#define CONFIG_ALARM_USE_WIEGAND_KEYPAD_DISPLAY ALARM_USE_WIEGAND_KEYPAD_DISPLAY
#endif
#ifndef CONFIG_ALARM_USE_WIEGAND_KEYPAD_FINGERPRINT
#define CONFIG_ALARM_USE_WIEGAND_KEYPAD_FINGERPRINT ALARM_USE_WIEGAND_KEYPAD_FINGERPRINT
#endif

/* Traductores de nivel */
#ifndef CONFIG_ALARM_USE_LEVEL_SHIFTER_74LVC244
#define CONFIG_ALARM_USE_LEVEL_SHIFTER_74LVC244 ALARM_USE_LEVEL_SHIFTER_74LVC244
#endif
#ifndef CONFIG_ALARM_USE_LEVEL_SHIFTER_74AHCT125
#define CONFIG_ALARM_USE_LEVEL_SHIFTER_74AHCT125 ALARM_USE_LEVEL_SHIFTER_74AHCT125
#endif
#ifndef CONFIG_ALARM_USE_LEVEL_SHIFTER_SN74LVC2G14
#define CONFIG_ALARM_USE_LEVEL_SHIFTER_SN74LVC2G14 ALARM_USE_LEVEL_SHIFTER_SN74LVC2G14
#endif

#ifndef CONFIG_ALARM_CAN_TX_GPIO
#define CONFIG_ALARM_CAN_TX_GPIO ALARM_PIN_CAN_TX
#endif
#ifndef CONFIG_ALARM_CAN_RX_GPIO
#define CONFIG_ALARM_CAN_RX_GPIO ALARM_PIN_CAN_RX
#endif
#ifndef CONFIG_ALARM_CAN_TERMINATION_GPIO
#define CONFIG_ALARM_CAN_TERMINATION_GPIO ALARM_PIN_CAN_TERM
#endif
#ifndef CONFIG_ALARM_RS485_TX_GPIO
#define CONFIG_ALARM_RS485_TX_GPIO ALARM_PIN_RS485_TX
#endif
#ifndef CONFIG_ALARM_RS485_RX_GPIO
#define CONFIG_ALARM_RS485_RX_GPIO ALARM_PIN_RS485_RX
#endif
#ifndef CONFIG_ALARM_RS485_DE_RE_GPIO
#define CONFIG_ALARM_RS485_DE_RE_GPIO ALARM_PIN_RS485_DE_RE
#endif

/* Pines Ethernet MAC nativa */
#ifndef CONFIG_ALARM_ETH_MDC_GPIO
#define CONFIG_ALARM_ETH_MDC_GPIO ALARM_PIN_ETH_MDC
#endif
#ifndef CONFIG_ALARM_ETH_MDIO_GPIO
#define CONFIG_ALARM_ETH_MDIO_GPIO ALARM_PIN_ETH_MDIO
#endif
#ifndef CONFIG_ALARM_ETH_CLK_GPIO
#define CONFIG_ALARM_ETH_CLK_GPIO ALARM_PIN_ETH_CLK
#endif
#ifndef CONFIG_ALARM_ETH_CRS_DV_GPIO
#define CONFIG_ALARM_ETH_CRS_DV_GPIO ALARM_PIN_ETH_CRS_DV
#endif
#ifndef CONFIG_ALARM_ETH_RXD0_GPIO
#define CONFIG_ALARM_ETH_RXD0_GPIO ALARM_PIN_ETH_RXD0
#endif
#ifndef CONFIG_ALARM_ETH_RXD1_GPIO
#define CONFIG_ALARM_ETH_RXD1_GPIO ALARM_PIN_ETH_RXD1
#endif
#ifndef CONFIG_ALARM_ETH_TX_EN_GPIO
#define CONFIG_ALARM_ETH_TX_EN_GPIO ALARM_PIN_ETH_TX_EN
#endif
#ifndef CONFIG_ALARM_ETH_TXD0_GPIO
#define CONFIG_ALARM_ETH_TXD0_GPIO ALARM_PIN_ETH_TXD0
#endif
#ifndef CONFIG_ALARM_ETH_TXD1_GPIO
#define CONFIG_ALARM_ETH_TXD1_GPIO ALARM_PIN_ETH_TXD1
#endif
#ifndef CONFIG_ALARM_ETH_PHY_POWER_GPIO
#define CONFIG_ALARM_ETH_PHY_POWER_GPIO ALARM_PIN_ETH_PHY_POWER
#endif
#ifndef CONFIG_ALARM_ETH_PHY_ADDR
#define CONFIG_ALARM_ETH_PHY_ADDR ALARM_PIN_ETH_PHY_ADDR
#endif
#ifndef CONFIG_ALARM_ETH_PHY_RESET_GPIO
#define CONFIG_ALARM_ETH_PHY_RESET_GPIO ALARM_PIN_ETH_PHY_RESET
#endif

/* Pines Ethernet SPI */
#ifndef CONFIG_ALARM_ETH_SPI_CS_GPIO
#define CONFIG_ALARM_ETH_SPI_CS_GPIO ALARM_PIN_ETH_SPI_CS
#endif
#ifndef CONFIG_ALARM_ETH_SPI_INT_GPIO
#define CONFIG_ALARM_ETH_SPI_INT_GPIO ALARM_PIN_ETH_SPI_INT
#endif
#ifndef CONFIG_ALARM_ETH_SPI_RESET_GPIO
#define CONFIG_ALARM_ETH_SPI_RESET_GPIO ALARM_PIN_ETH_SPI_RESET
#endif
#ifndef CONFIG_ALARM_ETH_SPI_CLK_GPIO
#define CONFIG_ALARM_ETH_SPI_CLK_GPIO ALARM_PIN_ETH_SPI_CLK
#endif
#ifndef CONFIG_ALARM_ETH_SPI_MISO_GPIO
#define CONFIG_ALARM_ETH_SPI_MISO_GPIO ALARM_PIN_ETH_SPI_MISO
#endif
#ifndef CONFIG_ALARM_ETH_SPI_MOSI_GPIO
#define CONFIG_ALARM_ETH_SPI_MOSI_GPIO ALARM_PIN_ETH_SPI_MOSI
#endif

#ifndef CONFIG_ALARM_RF_CC1101_CS_GPIO
#define CONFIG_ALARM_RF_CC1101_CS_GPIO ALARM_PIN_RF_CS
#endif
#ifndef CONFIG_ALARM_RF_CC1101_GDO0_GPIO
#define CONFIG_ALARM_RF_CC1101_GDO0_GPIO ALARM_PIN_RF_GDO0
#endif
#ifndef CONFIG_ALARM_RF_CC1101_GDO2_GPIO
#define CONFIG_ALARM_RF_CC1101_GDO2_GPIO ALARM_PIN_RF_GDO2
#endif
#ifndef CONFIG_ALARM_EXPANSOR_SPI_CLK_GPIO
#define CONFIG_ALARM_EXPANSOR_SPI_CLK_GPIO ALARM_PIN_EXPANSOR_SPI_CLK
#endif
#ifndef CONFIG_ALARM_EXPANSOR_SPI_MISO_GPIO
#define CONFIG_ALARM_EXPANSOR_SPI_MISO_GPIO ALARM_PIN_EXPANSOR_SPI_MISO
#endif
#ifndef CONFIG_ALARM_EXPANSOR_SPI_MOSI_GPIO
#define CONFIG_ALARM_EXPANSOR_SPI_MOSI_GPIO ALARM_PIN_EXPANSOR_SPI_MOSI
#endif
#ifndef CONFIG_ALARM_EXPANSOR_SPI_SPEED_HZ
#define CONFIG_ALARM_EXPANSOR_SPI_SPEED_HZ ALARM_EXPANSOR_SPI_SPEED_HZ
#endif
#ifndef CONFIG_ALARM_EXPANSOR_AUTO_DETECT
#define CONFIG_ALARM_EXPANSOR_AUTO_DETECT ALARM_EXPANSOR_AUTO_DETECT
#endif

#ifndef CONFIG_ALARM_EXPANSOR_I2C_SDA_GPIO
#define CONFIG_ALARM_EXPANSOR_I2C_SDA_GPIO ALARM_PIN_EXPANSOR_I2C_SDA
#endif
#ifndef CONFIG_ALARM_EXPANSOR_I2C_SCL_GPIO
#define CONFIG_ALARM_EXPANSOR_I2C_SCL_GPIO ALARM_PIN_EXPANSOR_I2C_SCL
#endif
#ifndef CONFIG_ALARM_EXPANSOR_I2C_PORT
#define CONFIG_ALARM_EXPANSOR_I2C_PORT ALARM_PIN_EXPANSOR_I2C_PORT
#endif

#ifndef CONFIG_ALARM_EXPANSOR_SPI_CS0_GPIO
#define CONFIG_ALARM_EXPANSOR_SPI_CS0_GPIO ALARM_PIN_EXPANSOR_SPI_CS0
#endif
#ifndef CONFIG_ALARM_EXPANSOR_SPI_CS1_GPIO
#define CONFIG_ALARM_EXPANSOR_SPI_CS1_GPIO ALARM_PIN_EXPANSOR_SPI_CS1
#endif
#ifndef CONFIG_ALARM_EXPANSOR_SPI_CS2_GPIO
#define CONFIG_ALARM_EXPANSOR_SPI_CS2_GPIO ALARM_PIN_EXPANSOR_SPI_CS2
#endif
#ifndef CONFIG_ALARM_EXPANSOR_SPI_CS3_GPIO
#define CONFIG_ALARM_EXPANSOR_SPI_CS3_GPIO ALARM_PIN_EXPANSOR_SPI_CS3
#endif
#ifndef CONFIG_ALARM_EXPANSOR_SPI_CS4_GPIO
#define CONFIG_ALARM_EXPANSOR_SPI_CS4_GPIO ALARM_PIN_EXPANSOR_SPI_CS4
#endif
#ifndef CONFIG_ALARM_EXPANSOR_SPI_CS5_GPIO
#define CONFIG_ALARM_EXPANSOR_SPI_CS5_GPIO ALARM_PIN_EXPANSOR_SPI_CS5
#endif
#ifndef CONFIG_ALARM_EXPANSOR_SPI_CS6_GPIO
#define CONFIG_ALARM_EXPANSOR_SPI_CS6_GPIO ALARM_PIN_EXPANSOR_SPI_CS6
#endif
#ifndef CONFIG_ALARM_EXPANSOR_SPI_CS7_GPIO
#define CONFIG_ALARM_EXPANSOR_SPI_CS7_GPIO ALARM_PIN_EXPANSOR_SPI_CS7
#endif
#ifndef CONFIG_ALARM_RTC_SPI_CS_GPIO
#define CONFIG_ALARM_RTC_SPI_CS_GPIO ALARM_PIN_RTC_SPI_CS
#endif
#ifndef CONFIG_ALARM_RTC_I2C_SDA_GPIO
#define CONFIG_ALARM_RTC_I2C_SDA_GPIO ALARM_PIN_RTC_I2C_SDA
#endif
#ifndef CONFIG_ALARM_RTC_I2C_SCL_GPIO
#define CONFIG_ALARM_RTC_I2C_SCL_GPIO ALARM_PIN_RTC_I2C_SCL
#endif
#ifndef CONFIG_ALARM_POWER_MAINS_GPIO
#define CONFIG_ALARM_POWER_MAINS_GPIO ALARM_PIN_MAINS_DETECT
#endif
#ifndef CONFIG_ALARM_SIREN_GPIO
#define CONFIG_ALARM_SIREN_GPIO ALARM_PIN_SIREN
#endif
#ifndef CONFIG_ALARM_SIREN_PWM_FREQ_HZ
#define CONFIG_ALARM_SIREN_PWM_FREQ_HZ ALARM_SIREN_PWM_FREQ_HZ
#endif

/* Valores numéricos */
#ifndef CONFIG_ALARM_MAX_ZONES
#define CONFIG_ALARM_MAX_ZONES ALARM_MAX_ZONES
#endif
#ifndef CONFIG_ALARM_MAX_EXPANSORS
#define CONFIG_ALARM_MAX_EXPANSORS ALARM_MAX_EXPANSORS
#endif
#ifndef CONFIG_ALARM_MAX_RF_REMOTES
#define CONFIG_ALARM_MAX_RF_REMOTES ALARM_MAX_RF_REMOTES
#endif
#ifndef CONFIG_ALARM_MAX_WIEGAND_CARDS
#define CONFIG_ALARM_MAX_WIEGAND_CARDS ALARM_MAX_WIEGAND_CARDS
#endif
#ifndef CONFIG_ALARM_MAX_USERS
#define CONFIG_ALARM_MAX_USERS ALARM_MAX_USERS
#endif
#ifndef CONFIG_ALARM_ZONE_DEBOUNCE_MIN_MS
#define CONFIG_ALARM_ZONE_DEBOUNCE_MIN_MS ALARM_ZONE_DEBOUNCE_MIN_MS
#endif
#ifndef CONFIG_ALARM_ZONE_DEBOUNCE_MAX_MS
#define CONFIG_ALARM_ZONE_DEBOUNCE_MAX_MS ALARM_ZONE_DEBOUNCE_MAX_MS
#endif
#ifndef CONFIG_ALARM_EXIT_DELAY_MIN
#define CONFIG_ALARM_EXIT_DELAY_MIN ALARM_EXIT_DELAY_MIN
#endif
#ifndef CONFIG_ALARM_EXIT_DELAY_MAX
#define CONFIG_ALARM_EXIT_DELAY_MAX ALARM_EXIT_DELAY_MAX
#endif
#ifndef CONFIG_ALARM_ENTRY_DELAY_MIN
#define CONFIG_ALARM_ENTRY_DELAY_MIN ALARM_ENTRY_DELAY_MIN
#endif
#ifndef CONFIG_ALARM_ENTRY_DELAY_MAX
#define CONFIG_ALARM_ENTRY_DELAY_MAX ALARM_ENTRY_DELAY_MAX
#endif
#ifndef CONFIG_ALARM_SIREN_TIMEOUT_MIN
#define CONFIG_ALARM_SIREN_TIMEOUT_MIN ALARM_SIREN_TIMEOUT_MIN
#endif
#ifndef CONFIG_ALARM_SIREN_TIMEOUT_MAX
#define CONFIG_ALARM_SIREN_TIMEOUT_MAX ALARM_SIREN_TIMEOUT_MAX
#endif
#ifndef CONFIG_ALARM_LOCKOUT_ATTEMPTS
#define CONFIG_ALARM_LOCKOUT_ATTEMPTS ALARM_LOCKOUT_ATTEMPTS
#endif
#ifndef CONFIG_ALARM_LOCKOUT_DURATION_MIN
#define CONFIG_ALARM_LOCKOUT_DURATION_MIN ALARM_LOCKOUT_DURATION_MIN
#endif
#ifndef CONFIG_ALARM_LOCKOUT_DURATION_MAX
#define CONFIG_ALARM_LOCKOUT_DURATION_MAX ALARM_LOCKOUT_DURATION_MAX
#endif
#ifndef CONFIG_ALARM_LOG_SIZE_KB
#define CONFIG_ALARM_LOG_SIZE_KB ALARM_LOG_SIZE_KB
#endif
#ifndef CONFIG_ALARM_LOG_BLOCK_SIZE
#define CONFIG_ALARM_LOG_BLOCK_SIZE ALARM_LOG_BLOCK_SIZE
#endif
#ifndef CONFIG_ALARM_LOG_INDEX_CACHE_SIZE
#define CONFIG_ALARM_LOG_INDEX_CACHE_SIZE ALARM_LOG_INDEX_CACHE_SIZE
#endif
#ifndef CONFIG_ALARM_CONFIG_BACKUP_COUNT
#define CONFIG_ALARM_CONFIG_BACKUP_COUNT ALARM_CONFIG_BACKUP_COUNT
#endif
#ifndef CONFIG_ALARM_PIN_ITERATIONS
#define CONFIG_ALARM_PIN_ITERATIONS ALARM_PIN_ITERATIONS
#endif
#ifndef CONFIG_ALARM_RTC_SYNC_INTERVAL_HOURS
#define CONFIG_ALARM_RTC_SYNC_INTERVAL_HOURS ALARM_RTC_SYNC_INTERVAL_HOURS
#endif
#ifndef CONFIG_ALARM_RTC_32KHZ_OUTPUT
#define CONFIG_ALARM_RTC_32KHZ_OUTPUT ALARM_RTC_32KHZ_OUTPUT
#endif
#ifndef CONFIG_ALARM_EXPANSOR_POLL_INTERVAL_MS
#define CONFIG_ALARM_EXPANSOR_POLL_INTERVAL_MS ALARM_EXPANSOR_POLL_INTERVAL_MS
#endif
#ifndef CONFIG_ALARM_ADC_CALIBRATION
#define CONFIG_ALARM_ADC_CALIBRATION ALARM_ADC_CALIBRATION
#endif
#ifndef CONFIG_ALARM_EOL_SAMPLE_COUNT
#define CONFIG_ALARM_EOL_SAMPLE_COUNT ALARM_EOL_SAMPLE_COUNT
#endif
#ifndef CONFIG_ALARM_DEOL_SAMPLE_COUNT
#define CONFIG_ALARM_DEOL_SAMPLE_COUNT ALARM_DEOL_SAMPLE_COUNT
#endif
#ifndef CONFIG_ALARM_WEB_MAX_URI_HANDLERS
#define CONFIG_ALARM_WEB_MAX_URI_HANDLERS ALARM_WEB_MAX_URI_HANDLERS
#endif
#ifndef CONFIG_ALARM_WEB_SERVER_PORT
#define CONFIG_ALARM_WEB_SERVER_PORT ALARM_WEB_SERVER_PORT
#endif
#ifndef CONFIG_ALARM_WEB_SERVER_SSL_PORT
#define CONFIG_ALARM_WEB_SERVER_SSL_PORT ALARM_WEB_SERVER_SSL_PORT
#endif
#ifndef CONFIG_ALARM_WEB_SESSION_TIMEOUT_MIN
#define CONFIG_ALARM_WEB_SESSION_TIMEOUT_MIN ALARM_WEB_SESSION_TIMEOUT_MIN
#endif
#ifndef CONFIG_ALARM_WEBHOOK_BATCH_SIZE
#define CONFIG_ALARM_WEBHOOK_BATCH_SIZE ALARM_WEBHOOK_BATCH_SIZE
#endif
#ifndef CONFIG_ALARM_WEBHOOK_BATCH_INTERVAL_MS
#define CONFIG_ALARM_WEBHOOK_BATCH_INTERVAL_MS ALARM_WEBHOOK_BATCH_INTERVAL_MS
#endif

/* MQTT */
#ifndef CONFIG_ALARM_MQTT_BROKER_URI
#define CONFIG_ALARM_MQTT_BROKER_URI ALARM_MQTT_BROKER_URI
#endif
#ifndef CONFIG_ALARM_MQTT_CLIENT_ID
#define CONFIG_ALARM_MQTT_CLIENT_ID ALARM_MQTT_CLIENT_ID
#endif
#ifndef CONFIG_ALARM_MQTT_USERNAME
#define CONFIG_ALARM_MQTT_USERNAME ALARM_MQTT_USERNAME
#endif
#ifndef CONFIG_ALARM_MQTT_PASSWORD
#define CONFIG_ALARM_MQTT_PASSWORD ALARM_MQTT_PASSWORD
#endif
#ifndef CONFIG_ALARM_MQTT_KEEPALIVE_S
#define CONFIG_ALARM_MQTT_KEEPALIVE_S ALARM_MQTT_KEEPALIVE_S
#endif
#ifndef CONFIG_ALARM_MQTT_QOS
#define CONFIG_ALARM_MQTT_QOS ALARM_MQTT_QOS
#endif
#ifndef CONFIG_ALARM_MQTT_RETAIN
#define CONFIG_ALARM_MQTT_RETAIN ALARM_MQTT_RETAIN
#endif

/* Home Assistant */
#ifndef CONFIG_ALARM_HA_DISCOVERY_PREFIX
#define CONFIG_ALARM_HA_DISCOVERY_PREFIX ALARM_HA_DISCOVERY_PREFIX
#endif
#ifndef CONFIG_ALARM_HA_DEVICE_NAME
#define CONFIG_ALARM_HA_DEVICE_NAME ALARM_HA_DEVICE_NAME
#endif
#ifndef CONFIG_ALARM_HA_UNIQUE_ID
#define CONFIG_ALARM_HA_UNIQUE_ID ALARM_HA_UNIQUE_ID
#endif

/* RTC Type macros */
#ifndef CONFIG_ALARM_RTC_32KHZ_OUTPUT
#define CONFIG_ALARM_RTC_32KHZ_OUTPUT ALARM_RTC_32KHZ_OUTPUT
#endif
#ifndef CONFIG_ALARM_RTC_DS3234
#define CONFIG_ALARM_RTC_DS3234 ALARM_RTC_DS3234
#endif
#ifndef CONFIG_ALARM_RTC_PCF2129
#define CONFIG_ALARM_RTC_PCF2129 ALARM_RTC_PCF2129
#endif
#ifndef CONFIG_ALARM_RTC_DS1305
#define CONFIG_ALARM_RTC_DS1305 ALARM_RTC_DS1305
#endif
#ifndef CONFIG_ALARM_RTC_DS1302
#define CONFIG_ALARM_RTC_DS1302 ALARM_RTC_DS1302
#endif
#ifndef CONFIG_ALARM_RTC_DS3231
#define CONFIG_ALARM_RTC_DS3231 ALARM_RTC_DS3231
#endif
#ifndef CONFIG_ALARM_RTC_NONE
#define CONFIG_ALARM_RTC_NONE ALARM_RTC_NONE
#endif

/* CAN bitrate */
#ifndef CONFIG_ALARM_CAN_BITRATE
#define CONFIG_ALARM_CAN_BITRATE 250000
#endif
#ifndef CONFIG_ALARM_CAN_STBY_GPIO
#define CONFIG_ALARM_CAN_STBY_GPIO ALARM_PIN_CAN_STBY
#endif

/* RS485 */
#ifndef CONFIG_ALARM_RS485_UART_NUM
#define CONFIG_ALARM_RS485_UART_NUM 1
#endif
#ifndef CONFIG_ALARM_RS485_BAUDRATE
#define CONFIG_ALARM_RS485_BAUDRATE 9600
#endif
#ifndef CONFIG_ALARM_RS485_MODBUS_ADDR
#define CONFIG_ALARM_RS485_MODBUS_ADDR 1
#endif

/* RF */
#ifndef CONFIG_ALARM_RF_CC1101_SPI_HOST
#define CONFIG_ALARM_RF_CC1101_SPI_HOST 2
#endif
#ifndef CONFIG_ALARM_RF_FREQUENCY
#define CONFIG_ALARM_RF_FREQUENCY 433
#endif
#ifndef CONFIG_ALARM_RF_DATA_GPIO
#define CONFIG_ALARM_RF_DATA_GPIO ALARM_PIN_RF_DATA
#endif

/* RF sub-modules (uno activo a la vez) */
#ifndef CONFIG_ALARM_USE_RF_CC1101
#define CONFIG_ALARM_USE_RF_CC1101 ALARM_USE_RF_CC1101
#endif
#ifndef CONFIG_ALARM_USE_RF_CC1101_SMA
#define CONFIG_ALARM_USE_RF_CC1101_SMA ALARM_USE_RF_CC1101_SMA
#endif
#ifndef CONFIG_ALARM_USE_RF_EBYTE_E07
#define CONFIG_ALARM_USE_RF_EBYTE_E07 ALARM_USE_RF_EBYTE_E07
#endif
#ifndef CONFIG_ALARM_USE_RF_WL700
#define CONFIG_ALARM_USE_RF_WL700 ALARM_USE_RF_WL700
#endif
#ifndef CONFIG_ALARM_USE_RF_SYN480R
#define CONFIG_ALARM_USE_RF_SYN480R ALARM_USE_RF_SYN480R
#endif
#ifndef CONFIG_ALARM_USE_RF_RXB6
#define CONFIG_ALARM_USE_RF_RXB6 ALARM_USE_RF_RXB6
#endif
#ifndef CONFIG_ALARM_USE_RF_RXB61
#define CONFIG_ALARM_USE_RF_RXB61 ALARM_USE_RF_RXB61
#endif

/* CAN sub-transceivers */
#ifndef CONFIG_ALARM_USE_CAN_SN65HVD230
#define CONFIG_ALARM_USE_CAN_SN65HVD230 ALARM_USE_CAN_SN65HVD230
#endif
#ifndef CONFIG_ALARM_USE_CAN_TJA1051
#define CONFIG_ALARM_USE_CAN_TJA1051 ALARM_USE_CAN_TJA1051
#endif

/* RS-485 sub-transceivers */
#ifndef CONFIG_ALARM_USE_RS485_SIT3088E
#define CONFIG_ALARM_USE_RS485_SIT3088E ALARM_USE_RS485_SIT3088E
#endif
#ifndef CONFIG_ALARM_USE_RS485_MAX3485
#define CONFIG_ALARM_USE_RS485_MAX3485 ALARM_USE_RS485_MAX3485
#endif
#ifndef CONFIG_ALARM_USE_RS485_SN65HVD75
#define CONFIG_ALARM_USE_RS485_SN65HVD75 ALARM_USE_RS485_SN65HVD75
#endif
#ifndef CONFIG_ALARM_USE_RS485_ADM2483BRWZ
#define CONFIG_ALARM_USE_RS485_ADM2483BRWZ ALARM_USE_RS485_ADM2483BRWZ
#endif
#ifndef CONFIG_ALARM_USE_RS485_TD501D485H
#define CONFIG_ALARM_USE_RS485_TD501D485H ALARM_USE_RS485_TD501D485H
#endif

/* Wiegand */
#ifndef CONFIG_ALARM_WIEGAND_MAX_BITS
#define CONFIG_ALARM_WIEGAND_MAX_BITS 50
#endif
#ifndef CONFIG_ALARM_WIEGAND_GAP_MS
#define CONFIG_ALARM_WIEGAND_GAP_MS 50
#endif

/* Siren tamper */
#ifndef CONFIG_ALARM_SIREN_TAMPER_ADC_CHANNEL
#define CONFIG_ALARM_SIREN_TAMPER_ADC_CHANNEL -1
#endif

/* Power monitor ADC channels */
#ifndef CONFIG_ALARM_POWER_MAINS_ADC_CHANNEL
#define CONFIG_ALARM_POWER_MAINS_ADC_CHANNEL 0
#endif
#ifndef CONFIG_ALARM_POWER_BATTERY_ADC_CHANNEL
#define CONFIG_ALARM_POWER_BATTERY_ADC_CHANNEL 1
#endif
#ifndef CONFIG_ALARM_POWER_BATTERY_NOMINAL_V
#define CONFIG_ALARM_POWER_BATTERY_NOMINAL_V ALARM_POWER_BATTERY_NOMINAL_V
#endif
#ifndef CONFIG_ALARM_POWER_BATTERY_LOW_V
#define CONFIG_ALARM_POWER_BATTERY_LOW_V ALARM_POWER_BATTERY_LOW_V
#endif
#ifndef CONFIG_ALARM_POWER_BATTERY_CRITICAL_V
#define CONFIG_ALARM_POWER_BATTERY_CRITICAL_V ALARM_POWER_BATTERY_CRITICAL_V
#endif
#ifndef CONFIG_ALARM_POWER_BATTERY_CAPACITY_AH
#define CONFIG_ALARM_POWER_BATTERY_CAPACITY_AH ALARM_POWER_BATTERY_CAPACITY_AH
#endif
#ifndef CONFIG_ALARM_POWER_POLL_INTERVAL_MS
#define CONFIG_ALARM_POWER_POLL_INTERVAL_MS ALARM_POWER_POLL_INTERVAL_MS
#endif

/* RTC SPI/I2C host/port */
#ifndef CONFIG_ALARM_RTC_SPI_HOST
#define CONFIG_ALARM_RTC_SPI_HOST 3
#endif
#ifndef CONFIG_ALARM_RTC_SPI_CLK_GPIO
#define CONFIG_ALARM_RTC_SPI_CLK_GPIO ALARM_PIN_EXPANSOR_SPI_CLK
#endif
#ifndef CONFIG_ALARM_RTC_SPI_MOSI_GPIO
#define CONFIG_ALARM_RTC_SPI_MOSI_GPIO ALARM_PIN_EXPANSOR_SPI_MOSI
#endif
#ifndef CONFIG_ALARM_RTC_SPI_MISO_GPIO
#define CONFIG_ALARM_RTC_SPI_MISO_GPIO ALARM_PIN_EXPANSOR_SPI_MISO
#endif
#ifndef CONFIG_ALARM_RTC_I2C_PORT
#define CONFIG_ALARM_RTC_I2C_PORT 0
#endif

/* ============================================================================
 * 5. VALIDACIÓN EN TIEMPO DE COMPILACIÓN (colisiones de pines)
 * ============================================================================

   Si SEMA_PINS_FROM_FILE == 1 (PCB de producción fija), se bloquea la
   reasignación de pines por web/API (REGLAS-MAESTRO §5.3).
 */

#ifndef SEMA_PINS_FROM_FILE
#define SEMA_PINS_FROM_FILE 0
#endif

#if SEMA_PINS_FROM_FILE
#error "SEMA_PINS_FROM_FILE=1: pines fijos de producción. No editar config_master.h para cambiar pines."
#endif

/* Validación directa de colisiones de pines (ignorar -1 = no usado).
   Cada _Static_assert es una declaración válida a nivel de archivo. */

_Static_assert((ALARM_PIN_WIEGAND_D0 == -1) || (ALARM_PIN_WIEGAND_D1 == -1) || (ALARM_PIN_WIEGAND_D0 != ALARM_PIN_WIEGAND_D1),
               "ALARM_PIN_WIEGAND_D0 y ALARM_PIN_WIEGAND_D1 colisionan");
_Static_assert((ALARM_PIN_CAN_TX == -1) || (ALARM_PIN_CAN_RX == -1) || (ALARM_PIN_CAN_TX != ALARM_PIN_CAN_RX),
               "ALARM_PIN_CAN_TX y ALARM_PIN_CAN_RX colisionan");
_Static_assert((ALARM_PIN_RS485_TX == -1) || (ALARM_PIN_RS485_RX == -1) || (ALARM_PIN_RS485_TX != ALARM_PIN_RS485_RX),
               "ALARM_PIN_RS485_TX y ALARM_PIN_RS485_RX colisionan");
_Static_assert((ALARM_PIN_RS485_TX == -1) || (ALARM_PIN_RS485_DE_RE == -1) || (ALARM_PIN_RS485_TX != ALARM_PIN_RS485_DE_RE),
               "ALARM_PIN_RS485_TX y ALARM_PIN_RS485_DE_RE colisionan");
_Static_assert((ALARM_PIN_RS485_RX == -1) || (ALARM_PIN_RS485_DE_RE == -1) || (ALARM_PIN_RS485_RX != ALARM_PIN_RS485_DE_RE),
               "ALARM_PIN_RS485_RX y ALARM_PIN_RS485_DE_RE colisionan");
_Static_assert((ALARM_PIN_RF_CS == -1) || (ALARM_PIN_RF_GDO0 == -1) || (ALARM_PIN_RF_CS != ALARM_PIN_RF_GDO0),
               "ALARM_PIN_RF_CS y ALARM_PIN_RF_GDO0 colisionan");
_Static_assert((ALARM_PIN_EXPANSOR_SPI_CLK == -1) || (ALARM_PIN_EXPANSOR_SPI_MISO == -1) || (ALARM_PIN_EXPANSOR_SPI_CLK != ALARM_PIN_EXPANSOR_SPI_MISO),
               "ALARM_PIN_EXPANSOR_SPI_CLK y ALARM_PIN_EXPANSOR_SPI_MISO colisionan");
_Static_assert((ALARM_PIN_EXPANSOR_SPI_CLK == -1) || (ALARM_PIN_EXPANSOR_SPI_MOSI == -1) || (ALARM_PIN_EXPANSOR_SPI_CLK != ALARM_PIN_EXPANSOR_SPI_MOSI),
               "ALARM_PIN_EXPANSOR_SPI_CLK y ALARM_PIN_EXPANSOR_SPI_MOSI colisionan");
_Static_assert((ALARM_PIN_EXPANSOR_SPI_MISO == -1) || (ALARM_PIN_EXPANSOR_SPI_MOSI == -1) || (ALARM_PIN_EXPANSOR_SPI_MISO != ALARM_PIN_EXPANSOR_SPI_MOSI),
               "ALARM_PIN_EXPANSOR_SPI_MISO y ALARM_PIN_EXPANSOR_SPI_MOSI colisionan");
_Static_assert((ALARM_PIN_RTC_I2C_SDA == -1) || (ALARM_PIN_RTC_I2C_SCL == -1) || (ALARM_PIN_RTC_I2C_SDA != ALARM_PIN_RTC_I2C_SCL),
               "ALARM_PIN_RTC_I2C_SDA y ALARM_PIN_RTC_I2C_SCL colisionan");
_Static_assert((ALARM_PIN_ETH_MDC == -1) || (ALARM_PIN_ETH_MDIO == -1) || (ALARM_PIN_ETH_MDC != ALARM_PIN_ETH_MDIO),
               "ALARM_PIN_ETH_MDC y ALARM_PIN_ETH_MDIO colisionan");
_Static_assert((ALARM_PIN_SIREN == -1) || (ALARM_PIN_EXPANSOR_SPI_CS0 == -1) || (ALARM_PIN_SIREN != ALARM_PIN_EXPANSOR_SPI_CS0),
               "ALARM_PIN_SIREN y ALARM_PIN_EXPANSOR_SPI_CS0 colisionan");
_Static_assert((ALARM_PIN_RF_DATA == -1) || (ALARM_PIN_RF_CS == -1) || (ALARM_PIN_RF_DATA != ALARM_PIN_RF_CS),
               "ALARM_PIN_RF_DATA y ALARM_PIN_RF_CS colisionan");
_Static_assert((ALARM_PIN_RF_DATA == -1) || (ALARM_PIN_RF_GDO0 == -1) || (ALARM_PIN_RF_DATA != ALARM_PIN_RF_GDO0),
               "ALARM_PIN_RF_DATA y ALARM_PIN_RF_GDO0 colisionan");
_Static_assert((ALARM_PIN_CAN_STBY == -1) || (ALARM_PIN_CAN_TX == -1) || (ALARM_PIN_CAN_STBY != ALARM_PIN_CAN_TX),
               "ALARM_PIN_CAN_STBY y ALARM_PIN_CAN_TX colisionan");
_Static_assert((ALARM_PIN_CAN_STBY == -1) || (ALARM_PIN_CAN_RX == -1) || (ALARM_PIN_CAN_STBY != ALARM_PIN_CAN_RX),
               "ALARM_PIN_CAN_STBY y ALARM_PIN_CAN_RX colisionan");
_Static_assert((ALARM_PIN_ETH_MDC == -1) || (ALARM_PIN_ETH_MDIO == -1) || (ALARM_PIN_ETH_MDC != ALARM_PIN_ETH_MDIO),
               "ALARM_PIN_ETH_MDC y ALARM_PIN_ETH_MDIO colisionan");
_Static_assert((ALARM_PIN_ETH_MDC == -1) || (ALARM_PIN_ETH_CLK == -1) || (ALARM_PIN_ETH_MDC != ALARM_PIN_ETH_CLK),
               "ALARM_PIN_ETH_MDC y ALARM_PIN_ETH_CLK colisionan");
_Static_assert((ALARM_PIN_ETH_MDIO == -1) || (ALARM_PIN_ETH_CLK == -1) || (ALARM_PIN_ETH_MDIO != ALARM_PIN_ETH_CLK),
               "ALARM_PIN_ETH_MDIO y ALARM_PIN_ETH_CLK colisionan");
_Static_assert((ALARM_PIN_ETH_SPI_CS == -1) || (ALARM_PIN_ETH_SPI_INT == -1) || (ALARM_PIN_ETH_SPI_CS != ALARM_PIN_ETH_SPI_INT),
               "ALARM_PIN_ETH_SPI_CS y ALARM_PIN_ETH_SPI_INT colisionan");
_Static_assert((ALARM_PIN_ETH_SPI_CS == -1) || (ALARM_PIN_EXPANSOR_SPI_CLK == -1) || (ALARM_PIN_ETH_SPI_CS != ALARM_PIN_EXPANSOR_SPI_CLK),
               "ALARM_PIN_ETH_SPI_CS y ALARM_PIN_EXPANSOR_SPI_CLK colisionan");
_Static_assert((ALARM_PIN_ETH_SPI_CS == -1) || (ALARM_PIN_EXPANSOR_SPI_MISO == -1) || (ALARM_PIN_ETH_SPI_CS != ALARM_PIN_EXPANSOR_SPI_MISO),
               "ALARM_PIN_ETH_SPI_CS y ALARM_PIN_EXPANSOR_SPI_MISO colisionan");
_Static_assert((ALARM_PIN_ETH_SPI_CS == -1) || (ALARM_PIN_EXPANSOR_SPI_MOSI == -1) || (ALARM_PIN_ETH_SPI_CS != ALARM_PIN_EXPANSOR_SPI_MOSI),
               "ALARM_PIN_ETH_SPI_CS y ALARM_PIN_EXPANSOR_SPI_MOSI colisionan");
_Static_assert((ALARM_PIN_ETH_PHY_RESET == -1) || (ALARM_PIN_ETH_SPI_RESET == -1) || (ALARM_PIN_ETH_PHY_RESET != ALARM_PIN_ETH_SPI_RESET),
               "ALARM_PIN_ETH_PHY_RESET y ALARM_PIN_ETH_SPI_RESET colisionan");
_Static_assert((ALARM_PIN_WIEGAND_LEVEL_SHIFTER_D0_IN == -1) || (ALARM_PIN_WIEGAND_D0 == -1) || (ALARM_PIN_WIEGAND_LEVEL_SHIFTER_D0_IN != ALARM_PIN_WIEGAND_D0),
               "ALARM_PIN_WIEGAND_LEVEL_SHIFTER_D0_IN y ALARM_PIN_WIEGAND_D0 colisionan");
_Static_assert((ALARM_PIN_WIEGAND_LEVEL_SHIFTER_D0_OUT == -1) || (ALARM_PIN_WIEGAND_D0 == -1) || (ALARM_PIN_WIEGAND_LEVEL_SHIFTER_D0_OUT != ALARM_PIN_WIEGAND_D0),
               "ALARM_PIN_WIEGAND_LEVEL_SHIFTER_D0_OUT y ALARM_PIN_WIEGAND_D0 colisionan");
_Static_assert((ALARM_PIN_WIEGAND_LEVEL_SHIFTER_D1_IN == -1) || (ALARM_PIN_WIEGAND_D1 == -1) || (ALARM_PIN_WIEGAND_LEVEL_SHIFTER_D1_IN != ALARM_PIN_WIEGAND_D1),
               "ALARM_PIN_WIEGAND_LEVEL_SHIFTER_D1_IN y ALARM_PIN_WIEGAND_D1 colisionan");
_Static_assert((ALARM_PIN_WIEGAND_LEVEL_SHIFTER_D1_OUT == -1) || (ALARM_PIN_WIEGAND_D1 == -1) || (ALARM_PIN_WIEGAND_LEVEL_SHIFTER_D1_OUT != ALARM_PIN_WIEGAND_D1),
               "ALARM_PIN_WIEGAND_LEVEL_SHIFTER_D1_OUT y ALARM_PIN_WIEGAND_D1 colisionan");
_Static_assert((ALARM_PIN_TAMPER_CABINET == -1) || (ALARM_PIN_TAMPER_WALL == -1) || (ALARM_PIN_TAMPER_CABINET != ALARM_PIN_TAMPER_WALL),
               "ALARM_PIN_TAMPER_CABINET y ALARM_PIN_TAMPER_WALL colisionan");
_Static_assert((ALARM_PIN_HW_WATCHDOG_RESET == -1) || (ALARM_PIN_HW_WATCHDOG_WDI == -1) || (ALARM_PIN_HW_WATCHDOG_RESET != ALARM_PIN_HW_WATCHDOG_WDI),
               "ALARM_PIN_HW_WATCHDOG_RESET y ALARM_PIN_HW_WATCHDOG_WDI colisionan");
_Static_assert((ALARM_PIN_CELLULAR_UART_TX == -1) || (ALARM_PIN_CELLULAR_UART_RX == -1) || (ALARM_PIN_CELLULAR_UART_TX != ALARM_PIN_CELLULAR_UART_RX),
               "ALARM_PIN_CELLULAR_UART_TX y ALARM_PIN_CELLULAR_UART_RX colisionan");
_Static_assert((ALARM_PIN_RTC_BATTERY_SDA == -1) || (ALARM_PIN_RTC_BATTERY_SCL == -1) || (ALARM_PIN_RTC_BATTERY_SDA != ALARM_PIN_RTC_BATTERY_SCL),
               "ALARM_PIN_RTC_BATTERY_SDA y ALARM_PIN_RTC_BATTERY_SCL colisionan");
_Static_assert((ALARM_PIN_MOSFET_SIREN_PATTERN == -1) || (ALARM_PIN_MOSFET_LIGHT_PATTERN == -1) || (ALARM_PIN_MOSFET_SIREN_PATTERN != ALARM_PIN_MOSFET_LIGHT_PATTERN),
               "ALARM_PIN_MOSFET_SIREN_PATTERN y ALARM_PIN_MOSFET_LIGHT_PATTERN colisionan");
_Static_assert((ALARM_PIN_MOSFET_SIREN_PATTERN == -1) || (ALARM_PIN_MOSFET_AUX_PATTERN == -1) || (ALARM_PIN_MOSFET_SIREN_PATTERN != ALARM_PIN_MOSFET_AUX_PATTERN),
               "ALARM_PIN_MOSFET_SIREN_PATTERN y ALARM_PIN_MOSFET_AUX_PATTERN colisionan");
_Static_assert((ALARM_PIN_MOSFET_LIGHT_PATTERN == -1) || (ALARM_PIN_MOSFET_AUX_PATTERN == -1) || (ALARM_PIN_MOSFET_LIGHT_PATTERN != ALARM_PIN_MOSFET_AUX_PATTERN),
               "ALARM_PIN_MOSFET_LIGHT_PATTERN y ALARM_PIN_MOSFET_AUX_PATTERN colisionan");

#ifdef __cplusplus
}
#endif

#endif /* CONFIG_MASTER_H */
