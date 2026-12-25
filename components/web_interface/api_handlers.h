/*
 * ESP32 Alarm System - API Handlers Header
 */

#pragma once

#include "esp_err.h"
#include "esp_http_server.h"

#ifdef __cplusplus
extern "C" {
#endif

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

#ifdef __cplusplus
}
#endif