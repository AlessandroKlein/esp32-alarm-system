/*
 * ESP32 Alarm System - Embedded Web Server
 * ESP-IDF HTTPD with WebSocket support
 */

#include "web_server.h"
#include "api_handlers.h"
#include "auth_jwt.h"
#include "esp_log.h"
#include "esp_http_server.h"
#include "esp_vfs.h"
#include "cJSON.h"
#include "config_master.h"
#include <string.h>

static const char *TAG = "web_srv";

static httpd_handle_t s_server = NULL;
static httpd_handle_t s_server_ssl = NULL;

static const httpd_uri_t s_uri_handlers[] = {
    // API endpoints
    {.uri = "/api/state", .method = HTTP_GET, .handler = api_get_state, .user_ctx = NULL},
    {.uri = "/api/arm", .method = HTTP_POST, .handler = api_arm, .user_ctx = NULL},
    {.uri = "/api/disarm", .method = HTTP_POST, .handler = api_disarm, .user_ctx = NULL},
    {.uri = "/api/trigger", .method = HTTP_POST, .handler = api_trigger, .user_ctx = NULL},
    {.uri = "/api/zones", .method = HTTP_GET, .handler = api_get_zones, .user_ctx = NULL},
    {.uri = "/api/zones", .method = HTTP_POST, .handler = api_post_zone, .user_ctx = NULL},
    {.uri = "/api/zones/*", .method = HTTP_PUT, .handler = api_put_zone, .user_ctx = NULL},
    {.uri = "/api/zones/*", .method = HTTP_DELETE, .handler = api_delete_zone, .user_ctx = NULL},
    {.uri = "/api/events", .method = HTTP_GET, .handler = api_get_events, .user_ctx = NULL},
    {.uri = "/api/config", .method = HTTP_GET, .handler = api_get_config, .user_ctx = NULL},
    {.uri = "/api/config", .method = HTTP_POST, .handler = api_post_config, .user_ctx = NULL},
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
    
    // WebSocket for real-time updates
    {.uri = "/ws", .method = HTTP_GET, .handler = api_websocket_handler, .user_ctx = NULL, .is_websocket = true},
    
    // OTA update
    {.uri = "/api/ota", .method = HTTP_POST, .handler = api_ota_update, .user_ctx = NULL},
    
    // Static file serving (embedded)
    {.uri = "/*", .method = HTTP_GET, .handler = api_serve_static, .user_ctx = NULL},
};

esp_err_t web_server_start(void)
{
    ESP_LOGI(TAG, "Starting web server");

    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.server_port = CONFIG_ALARM_WEB_SERVER_PORT;
    config.max_uri_handlers = CONFIG_ALARM_WEB_MAX_URI_HANDLERS;
    config.max_open_sockets = 16;
    config.lru_purge_enable = true;
    config.recv_wait_timeout = 10;
    config.send_wait_timeout = 10;

    esp_err_t ret = httpd_start(&s_server, &config);
    if (ret != ESP_OK) {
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

#if CONFIG_ALARM_HTTPS_ENABLE
    // Start HTTPS server
    httpd_ssl_config_t ssl_config = HTTPD_SSL_CONFIG_DEFAULT();
    ssl_config.httpd.server_port = CONFIG_ALARM_WEB_SERVER_SSL_PORT;
    ssl_config.httpd.max_uri_handlers = CONFIG_ALARM_WEB_MAX_URI_HANDLERS;
    
    // Load certificate and key (would be from NVS or embedded)
    extern const uint8_t server_cert_pem_start[] asm("_binary_server_cert_pem_start");
    extern const uint8_t server_cert_pem_end[] asm("_binary_server_cert_pem_end");
    extern const uint8_t server_key_pem_start[] asm("_binary_server_key_pem_start");
    extern const uint8_t server_key_pem_end[] asm("_binary_server_key_pem_end");
    
    ssl_config.servercert = server_cert_pem_start;
    ssl_config.servercert_len = server_cert_pem_end - server_cert_pem_start;
    ssl_config.prvtkey_pem = server_key_pem_start;
    ssl_config.prvtkey_len = server_key_pem_end - server_key_pem_start;

    ret = httpd_ssl_start(&s_server_ssl, &ssl_config);
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "Failed to start HTTPS server: %s", esp_err_to_name(ret));
    } else {
        // Register same handlers on HTTPS
        for (size_t i = 0; i < sizeof(s_uri_handlers) / sizeof(s_uri_handlers[0]); i++) {
            httpd_register_uri_handler(s_server_ssl, &s_uri_handlers[i]);
        }
        ESP_LOGI(TAG, "HTTPS server started on port %d", CONFIG_ALARM_WEB_SERVER_SSL_PORT);
    }
#endif

    ESP_LOGI(TAG, "HTTP server started on port %d", CONFIG_ALARM_WEB_SERVER_PORT);
    return ESP_OK;
}

esp_err_t web_server_stop(void)
{
    esp_err_t ret = ESP_OK;
    
    if (s_server) {
        ret = httpd_stop(s_server);
        s_server = NULL;
    }
    
#if CONFIG_ALARM_HTTPS_ENABLE
    if (s_server_ssl) {
        ret = httpd_ssl_stop(s_server_ssl);
        s_server_ssl = NULL;
    }
#endif
    
    return ret;
}

httpd_handle_t web_server_get_handle(void)
{
    return s_server;
}

#if CONFIG_ALARM_HTTPS_ENABLE
httpd_handle_t web_server_get_ssl_handle(void)
{
    return s_server_ssl;
}
#endif

// WebSocket broadcast to all connected clients
void web_server_broadcast(const char *data, size_t len)
{
    if (!s_server) return;
    
    // Get all active session sockets
    int fds[16];
    int count = httpd_get_client_list(s_server, fds, 16);
    
    for (int i = 0; i < count; i++) {
        httpd_ws_frame_t ws_pkt = {
            .type = HTTPD_WS_TYPE_TEXT,
            .payload = (uint8_t*)data,
            .len = len,
        };
        httpd_ws_send_frame_async(s_server, fds[i], &ws_pkt);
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