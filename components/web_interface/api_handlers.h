/*
 * ESP32 Alarm System - API Handlers Header
 */

#pragma once

#include "esp_err.h"
#include "esp_http_server.h"
#include "esp_wifi.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    WEB_ACCESS_AP_ONLY    = 0,
    WEB_ACCESS_ETH_ONLY   = 1,
    WEB_ACCESS_BOTH       = 2,
} web_access_mode_t;

// State
esp_err_t api_get_state(httpd_req_t *req);

// Arm/Disarm
esp_err_t api_arm(httpd_req_t *req);
esp_err_t api_disarm(httpd_req_t *req);

// Zones
esp_err_t api_get_zones(httpd_req_t *req);
esp_err_t api_post_zone(httpd_req_t *req);
esp_err_t api_put_zone(httpd_req_t *req);
esp_err_t api_delete_zone(httpd_req_t *req);

// Events/Logs
esp_err_t api_get_events(httpd_req_t *req);
esp_err_t api_get_logs(httpd_req_t *req);

// Config
esp_err_t api_get_config(httpd_req_t *req);
esp_err_t api_post_config(httpd_req_t *req);
esp_err_t api_post_access(httpd_req_t *req);
esp_err_t api_get_config_backup(httpd_req_t *req);
esp_err_t api_post_config_restore(httpd_req_t *req);
esp_err_t api_get_wifi(httpd_req_t *req);
esp_err_t api_post_wifi_ap(httpd_req_t *req);
esp_err_t api_post_wifi_sta(httpd_req_t *req);
esp_err_t api_get_access(httpd_req_t *req);

// Expansors
esp_err_t api_get_expansors(httpd_req_t *req);
esp_err_t api_post_expansor(httpd_req_t *req);

// RF/Wiegand enrollment
esp_err_t api_rf_enroll(httpd_req_t *req);
esp_err_t api_wiegand_enroll(httpd_req_t *req);

// Users
esp_err_t api_get_users(httpd_req_t *req);
esp_err_t api_post_user(httpd_req_t *req);
esp_err_t api_delete_user(httpd_req_t *req);

// Auth
esp_err_t api_auth_login(httpd_req_t *req);
esp_err_t api_auth_refresh(httpd_req_t *req);

// System
esp_err_t api_reboot(httpd_req_t *req);
esp_err_t api_factory_reset(httpd_req_t *req);

// WebSocket
esp_err_t api_websocket_handler(httpd_req_t *req);

// OTA
esp_err_t api_ota_update(httpd_req_t *req);

// Embedded HTML page
esp_err_t api_serve_page(httpd_req_t *req);

void api_set_boot_time(uint32_t time);

// Web Config functions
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