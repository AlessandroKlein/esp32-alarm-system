/*
 * ESP32 Alarm System - Web Server Header
 */

#pragma once

#include "esp_err.h"
#include "cJSON.h"
#include "esp_http_server.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t web_server_start(const char *bind_ip);
esp_err_t web_server_stop(void);
esp_err_t web_server_start_ssl(void);

/* SSE client management (server-sent events for real-time updates) */
void web_server_ws_add_client(httpd_req_t *req);
void web_server_ws_remove_client(httpd_req_t *req);
void web_server_broadcast(const char *data, size_t len);
void web_server_broadcast_json(cJSON *json);

#ifdef __cplusplus
}
#endif
