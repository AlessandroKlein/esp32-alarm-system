/*
 * ESP32 Alarm System - Security & Resilience Header
 * Tamper switch, hardware watchdog, cellular 4G LTE, RTC battery backup
 */

#pragma once

#include "esp_err.h"
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * Tamper Switch (gabinete/pared)
 * ============================================================================ */

typedef enum {
    TAMPER_NONE          = 0,
    TAMPER_CABINET       = 1,  // Gabinete abierto
    TAMPER_WALL          = 2,  // Pared/sensor movido
    TAMPER_BOTH          = 3,
} tamper_event_t;

esp_err_t tamper_switch_init(void);
esp_err_t tamper_switch_deinit(void);
bool tamper_switch_is_triggered(void);
tamper_event_t tamper_switch_get_event(void);

/* ============================================================================
 * Hardware Watchdog externo (TPS3823, MAX706, etc.)
 * ============================================================================ */

esp_err_t hw_watchdog_init(void);
esp_err_t hw_watchdog_deinit(void);
void hw_watchdog_feed(void);  // "pat the dog" - reiniciar contador del watchdog

/* ============================================================================
 * Celular 4G LTE / GSM (SIM7600, A7670 por UART)
 * ============================================================================ */

typedef enum {
    CELLULAR_STATE_OFF       = 0,
    CELLULAR_STATE_INIT      = 1,
    CELLULAR_STATE_READY     = 2,
    CELLULAR_STATE_NETWORK   = 3,  // Registrado en red
    CELLULAR_STATE_ERROR     = 4,
} cellular_state_t;

esp_err_t cellular_init(void);
esp_err_t cellular_deinit(void);
cellular_state_t cellular_get_state(void);

/* Enviar SMS de alerta */
esp_err_t cellular_send_sms(const char *phone_number, const char *message);

/* Hacer llamada de alerta */
esp_err_t cellular_call_alert(const char *phone_number);

/* Procesar comandos SMS entrantes (armar/desarmar) */
esp_err_t cellular_process_incoming(void);

/* ============================================================================
 * RTC con batería de botón (DS3231)
 * ============================================================================ */

esp_err_t rtc_battery_backup_init(void);
esp_err_t rtc_battery_backup_deinit(void);

/* Obtener tiempo desde RTC con batería */
esp_err_t rtc_battery_backup_get_time(uint32_t *unix_time);

/* Sincronizar RTC con tiempo del sistema (desde NTP) */
esp_err_t rtc_battery_backup_set_time(uint32_t unix_time);

/* ============================================================================
 * Persistencia de estado de alarma
 * ============================================================================ */

esp_err_t alarm_state_persist_save(void);
esp_err_t alarm_state_persist_load(void);
bool alarm_state_persist_is_valid(void);

#ifdef __cplusplus
}
#endif
