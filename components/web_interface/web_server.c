/*
 * ESP32 Alarm System - Embedded Web Server
 * ESP-IDF HTTPD with WebSocket support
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
/* #include "mdns.h" - not available as direct ESP-IDF component */

static const char *TAG = "web_srv";

static httpd_handle_t s_server = NULL;
static httpd_handle_t s_server_ssl = NULL;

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
    
    // API endpoints
    {.uri = "/", .method = HTTP_GET, .handler = api_serve_page, .user_ctx = NULL},
    {.uri = "/*", .method = HTTP_GET, .handler = api_serve_page, .user_ctx = NULL},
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
    config.max_open_sockets = 4;
    config.lru_purge_enable = true;
    config.recv_wait_timeout = 10;
    config.send_wait_timeout = 10;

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
        httpd_stop(s_server);
        s_server = NULL;
    }
    return ESP_OK;
}

httpd_handle_t web_server_get_handle(void)
{
    return s_server;
}

// Simple broadcast - just log for now
void web_server_broadcast(const char *data, size_t len)
{
    ESP_LOGD(TAG, "Broadcast: %.*s", (int)len, len > 0 ? (int)len : 0, data);
}

void web_server_broadcast_json(cJSON *json)
{
    char *str = cJSON_PrintUnformatted(json);
    if (str) {
        web_server_broadcast(str, strlen(str));
        free(str);
    }
}
