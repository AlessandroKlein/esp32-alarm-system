/*
 * ESP32 Alarm System - Embedded Web Server
 * ESP-IDF HTTPD with Server-Sent Events support for real-time updates
 */

#include "web_server.h"
#include "api_handlers.h"
#include "auth_jwt.h"
#include "esp_log.h"
#include "esp_http_server.h"
#include "esp_https_server.h"
#include "cJSON.h"
#include "config_master.h"
#include <string.h>

/* Embedded, gzipped web pages (one .h per page, generated with gzip + xxd -i) */
#include "login_html.h"
#include "dashboard_html.h"
#include "zones_html.h"
#include "sensors_html.h"
#include "remotes_html.h"
#include "keypads_html.h"
#include "users_html.h"
#include "wifi_html.h"
#include "access_html.h"
#include "config_html.h"

/* Serve a gzipped HTML page with the correct Content-Encoding header */
static esp_err_t serve_gzip_page(httpd_req_t *req, const unsigned char *data, unsigned int len)
{
    if (!data || len == 0) {
        httpd_resp_set_status(req, "404 Not Found");
        return httpd_resp_send(req, NULL, 0);
    }
    httpd_resp_set_type(req, "text/html");
    httpd_resp_set_hdr(req, "Content-Encoding", "gzip");
    return httpd_resp_send(req, (const char *)data, (ssize_t)len);
}

static esp_err_t api_serve_login(httpd_req_t *req)    { return serve_gzip_page(req, login_min_html_gz,    login_min_html_gz_len);    }
static esp_err_t api_serve_dashboard(httpd_req_t *req){ return serve_gzip_page(req, dashboard_min_html_gz, dashboard_min_html_gz_len); }
static esp_err_t api_serve_zones(httpd_req_t *req)    { return serve_gzip_page(req, zones_min_html_gz,    zones_min_html_gz_len);    }
static esp_err_t api_serve_sensors(httpd_req_t *req)  { return serve_gzip_page(req, sensors_min_html_gz,  sensors_min_html_gz_len);  }
static esp_err_t api_serve_remotes(httpd_req_t *req)  { return serve_gzip_page(req, remotes_min_html_gz,  remotes_min_html_gz_len);  }
static esp_err_t api_serve_keypads(httpd_req_t *req)  { return serve_gzip_page(req, keypads_min_html_gz,  keypads_min_html_gz_len);  }
static esp_err_t api_serve_users(httpd_req_t *req)    { return serve_gzip_page(req, users_min_html_gz,    users_min_html_gz_len);    }
static esp_err_t api_serve_wifi(httpd_req_t *req)     { return serve_gzip_page(req, wifi_min_html_gz,     wifi_min_html_gz_len);     }
static esp_err_t api_serve_access(httpd_req_t *req)   { return serve_gzip_page(req, access_min_html_gz,   access_min_html_gz_len);   }
static esp_err_t api_serve_config(httpd_req_t *req)   { return serve_gzip_page(req, config_min_html_gz,   config_min_html_gz_len);   }
/* #include "mdns.h" - not available as direct ESP-IDF component */

static const char *TAG = "web_srv";

static httpd_handle_t s_server = NULL;
static httpd_handle_t s_server_ssl = NULL;

/* SSE clients: array of request handles for server-sent events */
#define MAX_SSE_CLIENTS 8
static httpd_req_t *s_sse_clients[MAX_SSE_CLIENTS] = {NULL};

static void sse_add_client_locked(httpd_req_t *req)
{
    for (int i = 0; i < MAX_SSE_CLIENTS; i++) {
        if (!s_sse_clients[i]) {
            s_sse_clients[i] = req;
            ESP_LOGD(TAG, "SSE client added slot=%d", i);
            return;
        }
    }
    ESP_LOGW(TAG, "SSE client limit reached");
}

static void sse_remove_client_locked(httpd_req_t *req)
{
    for (int i = 0; i < MAX_SSE_CLIENTS; i++) {
        if (s_sse_clients[i] == req) {
            s_sse_clients[i] = NULL;
            ESP_LOGD(TAG, "SSE client removed slot=%d", i);
            return;
        }
    }
}

/* web_server_ws_add_client kept for API compatibility (called by api_handlers.c) */
void web_server_ws_add_client(httpd_req_t *req)
{
    sse_add_client_locked(req);
}

void web_server_ws_remove_client(httpd_req_t *req)
{
    sse_remove_client_locked(req);
}

void web_server_broadcast(const char *data, size_t len)
{
    if (!data || len == 0) return;
    char frame[512];
    int flen = snprintf(frame, sizeof(frame), "data: %.*s\n\n", (int)len, data);
    if (flen < 0) flen = 0;
    for (int i = 0; i < MAX_SSE_CLIENTS; i++) {
        if (!s_sse_clients[i]) continue;
        esp_err_t ret = httpd_resp_send_chunk(s_sse_clients[i], frame, (size_t)flen);
        if (ret != ESP_OK) {
            ESP_LOGD(TAG, "SSE send failed: %s", esp_err_to_name(ret));
            sse_remove_client_locked(s_sse_clients[i]);
        }
    }
}

void web_server_broadcast_json(cJSON *json)
{
    char *str = cJSON_PrintUnformatted(json);
    if (str) {
        web_server_broadcast(str, strlen(str));
        free(str);
    }
}

static const httpd_uri_t s_uri_handlers[] = {
    // API endpoints
    {.uri = "/api/state", .method = HTTP_GET, .handler = api_get_state, .user_ctx = NULL},
    {.uri = "/api/arm", .method = HTTP_POST, .handler = api_arm, .user_ctx = NULL},
    {.uri = "/api/disarm", .method = HTTP_POST, .handler = api_disarm, .user_ctx = NULL},
    {.uri = "/api/zones", .method = HTTP_GET, .handler = api_get_zones, .user_ctx = NULL},
    {.uri = "/api/zones", .method = HTTP_POST, .handler = api_post_zone, .user_ctx = NULL},
    {.uri = "/api/zones/*", .method = HTTP_PUT, .handler = api_put_zone, .user_ctx = NULL},
    {.uri = "/api/zones/*", .method = HTTP_DELETE, .handler = api_delete_zone, .user_ctx = NULL},
    {.uri = "/api/events", .method = HTTP_GET, .handler = api_get_events, .user_ctx = NULL},
    {.uri = "/api/config", .method = HTTP_GET, .handler = api_get_config, .user_ctx = NULL},
    {.uri = "/api/config", .method = HTTP_POST, .handler = api_post_config, .user_ctx = NULL},
    {.uri = "/api/config/wifi", .method = HTTP_GET, .handler = api_get_wifi, .user_ctx = NULL},
    {.uri = "/api/config/wifi/ap", .method = HTTP_POST, .handler = api_post_wifi_ap, .user_ctx = NULL},
    {.uri = "/api/config/wifi/sta", .method = HTTP_POST, .handler = api_post_wifi_sta, .user_ctx = NULL},
    {.uri = "/api/config/access", .method = HTTP_GET, .handler = api_get_access, .user_ctx = NULL},
    {.uri = "/api/expansors", .method = HTTP_GET, .handler = api_get_expansors, .user_ctx = NULL},
    {.uri = "/api/expansors", .method = HTTP_POST, .handler = api_post_expansor, .user_ctx = NULL},
    {.uri = "/api/rf/enroll", .method = HTTP_POST, .handler = api_rf_enroll, .user_ctx = NULL},
    {.uri = "/api/wiegand/enroll", .method = HTTP_POST, .handler = api_wiegand_enroll, .user_ctx = NULL},
    {.uri = "/api/users", .method = HTTP_GET, .handler = api_get_users, .user_ctx = NULL},
    {.uri = "/api/users", .method = HTTP_POST, .handler = api_post_user, .user_ctx = NULL},
    {.uri = "/api/users/*", .method = HTTP_DELETE, .handler = api_delete_user, .user_ctx = NULL},
    {.uri = "/api/auth/login", .method = HTTP_POST, .handler = api_auth_login, .user_ctx = NULL},
    {.uri = "/api/auth/refresh", .method = HTTP_POST, .handler = api_auth_refresh, .user_ctx = NULL},
    {.uri = "/api/logs", .method = HTTP_GET, .handler = api_get_logs, .user_ctx = NULL},
    {.uri = "/api/system/reboot", .method = HTTP_POST, .handler = api_reboot, .user_ctx = NULL},
    {.uri = "/api/system/factory_reset", .method = HTTP_POST, .handler = api_factory_reset, .user_ctx = NULL},
    {.uri = "/api/ota", .method = HTTP_POST, .handler = api_ota_update, .user_ctx = NULL},
    // Config access/backup/restore
    {.uri = "/api/config/access", .method = HTTP_POST, .handler = api_post_access, .user_ctx = NULL},
    {.uri = "/api/config/backup", .method = HTTP_GET, .handler = api_get_config_backup, .user_ctx = NULL},
    {.uri = "/api/config/restore", .method = HTTP_POST, .handler = api_post_config_restore, .user_ctx = NULL},
    // SSE stream for real-time updates
    {.uri = "/api/stream", .method = HTTP_GET, .handler = api_websocket_handler, .user_ctx = NULL},
    // Per-page routes (each serves its own gzipped .html.h asset)
    {.uri = "/",        .method = HTTP_GET, .handler = api_serve_dashboard, .user_ctx = NULL},
    {.uri = "/login",   .method = HTTP_GET, .handler = api_serve_login,     .user_ctx = NULL},
    {.uri = "/zones",   .method = HTTP_GET, .handler = api_serve_zones,     .user_ctx = NULL},
    {.uri = "/sensors", .method = HTTP_GET, .handler = api_serve_sensors,   .user_ctx = NULL},
    {.uri = "/remotes", .method = HTTP_GET, .handler = api_serve_remotes,   .user_ctx = NULL},
    {.uri = "/keypads", .method = HTTP_GET, .handler = api_serve_keypads,   .user_ctx = NULL},
    {.uri = "/users",   .method = HTTP_GET, .handler = api_serve_users,     .user_ctx = NULL},
    {.uri = "/wifi",    .method = HTTP_GET, .handler = api_serve_wifi,      .user_ctx = NULL},
    {.uri = "/access",  .method = HTTP_GET, .handler = api_serve_access,    .user_ctx = NULL},
    {.uri = "/config",  .method = HTTP_GET, .handler = api_serve_config,    .user_ctx = NULL},
};

esp_err_t web_server_start(const char *bind_ip)
{
    if (s_server) {
        ESP_LOGD(TAG, "Web server already running");
        return ESP_OK;
    }

    ESP_LOGI(TAG, "Starting web server%s", bind_ip ? bind_ip : "");

    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.server_port = CONFIG_ALARM_WEB_SERVER_PORT;
    ESP_LOGI(TAG, "Web server will listen on all interfaces");
    config.max_uri_handlers = CONFIG_ALARM_WEB_MAX_URI_HANDLERS;
    config.max_open_sockets = 7;
    config.lru_purge_enable = true;
    config.recv_wait_timeout = 10;
    config.send_wait_timeout = 10;
    config.backlog_conn = 7;
    config.core_id = 0;

    esp_err_t ret = httpd_start(&s_server, &config);
    if (ret != ESP_OK) {
        if (ret == ESP_ERR_HTTPD_ALLOC_MEM || ret == ESP_FAIL) {
            ESP_LOGW(TAG, "HTTP server may already be running (port in use)");
            return ESP_OK;
        }
        ESP_LOGE(TAG, "Failed to start HTTP server: %s", esp_err_to_name(ret));
        return ret;
    }

    // Register URI handlers
    for (size_t i = 0; i < sizeof(s_uri_handlers) / sizeof(s_uri_handlers[0]); i++) {
        ret = httpd_register_uri_handler(s_server, &s_uri_handlers[i]);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "Failed to register handler for %s: %s", s_uri_handlers[i].uri, esp_err_to_name(ret));
        }
    }

    /* mDNS temporarily disabled - needs proper ESP-IDF component setup */
    /* mdns_init(); */
    /* mdns_hostname_set("esp32-alarm"); */
    /* mdns_instance_name_set("ESP32 Alarm System"); */
    /* mdns_service_add(NULL, "_http", "_tcp", 80, NULL, 0); */
    /* mdns_service_instance_name_set("ESP32 Alarm Web", "_http", "_tcp"); */
    /* ESP_LOGI(TAG, "mDNS started: esp32-alarm.local"); */

    ESP_LOGI(TAG, "HTTP server started on port %d", CONFIG_ALARM_WEB_SERVER_PORT);
    return ESP_OK;
}

esp_err_t web_server_stop(void)
{
    if (s_server) {
        for (int i = 0; i < MAX_SSE_CLIENTS; i++) {
            s_sse_clients[i] = NULL;
        }
        httpd_stop(s_server);
        s_server = NULL;
    }
    return ESP_OK;
}

httpd_handle_t web_server_get_handle(void)
{
    return s_server;
}
