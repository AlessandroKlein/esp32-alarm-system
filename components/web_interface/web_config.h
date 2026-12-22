/*
 * ESP32 Alarm System - Web Configuration Header
 * Endpoints de configuración desde página web (zonas, usuarios, Wi-Fi, teclados, etc.)
 * Controlado desde flags de config_master.h
 */

#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* --- Modo de acceso web --- */
typedef enum {
    WEB_ACCESS_AP_ONLY    = 1,  /* Solo desde punto de acceso (AP) */
    WEB_ACCESS_ETH_ONLY   = 2,  /* Solo desde Ethernet */
    WEB_ACCESS_BOTH       = 3,  /* Desde ambos (por defecto) */
} web_access_mode_t;

/* --- Modo Wi-Fi --- */
typedef enum {
    WIFI_MODE_STA       = 1,  /* Solo estación (conectar a router existente) */
    WIFI_MODE_AP        = 2,  /* Solo punto de acceso */
    WIFI_MODE_AP_STA    = 3,  /* Ambos simultáneamente */
} wifi_mode_t;

/* Inicializar módulo de configuración web */
esp_err_t web_config_init(void);

/* Deinitializar módulo de configuración web */
esp_err_t web_config_deinit(void);

/* Obtener modo de acceso web configurado */
web_access_mode_t web_config_get_access_mode(void);

/* Obtener modo Wi-Fi configurado */
wifi_mode_t web_config_get_wifi_mode(void);

/* Verificar si se permite acceso desde la interfaz dada */
bool web_config_is_access_allowed(bool from_ap, bool from_ethernet);

/* Iniciar punto de acceso Wi-Fi para configuración */
esp_err_t web_config_start_ap(const char *ssid, const char *password, uint8_t channel);

/* Detener punto de acceso Wi-Fi */
esp_err_t web_config_stop_ap(void);

/* Obtener SSID del punto de acceso */
const char *web_config_get_ap_ssid(void);

/* Obtener password del punto de acceso */
const char *web_config_get_ap_password(void);

#ifdef __cplusplus
}
#endif
