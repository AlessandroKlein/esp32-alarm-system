/*
 * ESP32 Alarm System - Web Configuration Header
 */

#pragma once

#include "esp_err.h"
#include <stdbool.h>
#include "esp_wifi.h"
#include "esp_http_server.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    WEB_ACCESS_AP_ONLY    = 0,
    WEB_ACCESS_ETH_ONLY   = 1,
    WEB_ACCESS_BOTH       = 2,
} web_access_mode_t;

esp_err_t web_config_init(void);
esp_err_t web_config_deinit(void);
web_access_mode_t web_config_get_access_mode(void);
wifi_mode_t web_config_get_wifi_mode(void);
bool web_config_is_access_allowed(bool from_ap, bool from_ethernet);
esp_err_t web_config_start_ap(const char *ssid, const char *password, uint8_t channel);
esp_err_t web_config_stop_ap(void);
esp_err_t web_config_load_wifi_from_env(void);
const char *web_config_get_ap_ssid(void);
const char *web_config_get_ap_password(void);

#ifdef __cplusplus
}
#endif