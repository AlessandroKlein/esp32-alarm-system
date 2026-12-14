/*
 * ESP32 Alarm System - Home Assistant Direct API Integration
 * Direct integration with Home Assistant via REST API / WebSocket
 */

#include "ha_direct.h"
#include "alarm_state_machine.h"
#include "zone_manager.h"
#include "esp_log.h"
#include "esp_http_client.h"
#include "cJSON.h"
#include <string.h>

static const char *TAG = "ha_direct";

static char s_ha_url[256] = {0};
static char s_ha_token[256] = {0};
static bool s_configured = false;

esp_err_t ha_direct_init(const char *ha_url, const char *access_token)
{
    if (!ha_url || !access_token) return ESP_ERR_INVALID_ARG;
    
    strncpy(s_ha_url, ha_url, sizeof(s_ha_url) - 1);
    strncpy(s_ha_token, access_token, sizeof(s_ha_token) - 1);
    s_configured = true;
    
    ESP_LOGI(TAG, "Home Assistant Direct API initialized: %s", ha_url);
    return ESP_OK;
}

esp_err_t ha_direct_register_entity(void)
{
    if (!s_configured) return ESP_ERR_INVALID_STATE;
    
    // Create entity in Home Assistant via REST API
    // POST /api/states/alarm_control_panel.esp32_alarm
    char url[512];
    snprintf(url, sizeof(url), "%s/api/states/alarm_control_panel.esp32_alarm", s_ha_url);
    
    cJSON *json = cJSON_CreateObject();
    cJSON_AddStringToObject(json, "state", "disarmed");
    cJSON *attrs = cJSON_CreateObject();
    cJSON_AddStringToObject(attrs, "friendly_name", "ESP32 Alarm");
    cJSON_AddStringToObject(attrs, "supported_features", "7"); // arm_away, arm_stay, trigger
    cJSON_AddStringToObject(attrs, "code_format", "number");
    cJSON_AddStringToObject(attrs, "code_arm_required", "false");
    cJSON_AddItemToObject(json, "attributes", attrs);
    
    char *payload = cJSON_PrintUnformatted(json);
    cJSON_Delete(json);
    
    if (!payload) return ESP_ERR_NO_MEM;
    
    esp_http_client_config_t config = {
        .url = url,
        .method = HTTP_METHOD_POST,
        .timeout_ms = 5000,
    };
    
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (!client) {
        free(payload);
        return ESP_FAIL;
    }
    
    char auth_header[320];
    snprintf(auth_header, sizeof(auth_header), "Bearer %s", s_ha_token);
    esp_http_client_set_header(client, "Authorization", auth_header);
    esp_http_client_set_header(client, "Content-Type", "application/json");
    esp_http_client_set_post_field(client, payload, strlen(payload));
    
    esp_err_t ret = esp_http_client_perform(client);
    
    free(payload);
    esp_http_client_cleanup(client);
    
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to register HA entity: %s", esp_err_to_name(ret));
        return ret;
    }
    
    ESP_LOGI(TAG, "Home Assistant entity registered");
    return ESP_OK;
}

esp_err_t ha_direct_update_state(alarm_state_t state)
{
    if (!s_configured) return ESP_ERR_INVALID_STATE;
    
    const char *state_str;
    switch (state) {
        case STATE_DISARMED: state_str = "disarmed"; break;
        case STATE_EXIT_DELAY: state_str = "arming"; break;
        case STATE_ARMED_AWAY: state_str = "armed_away"; break;
        case STATE_ARMED_STAY: state_str = "armed_home"; break;  // HA uses armed_home for stay
        case STATE_ENTRY_DELAY: state_str = "pending"; break;
        case STATE_TRIGGERED: state_str = "triggered"; break;
        case STATE_LOCKOUT: state_str = "disarmed"; break;  // No lockout state in HA
        default: state_str = "unknown"; break;
    }
    
    char url[512];
    snprintf(url, sizeof(url), "%s/api/states/alarm_control_panel.esp32_alarm", s_ha_url);
    
    cJSON *json = cJSON_CreateObject();
    cJSON_AddStringToObject(json, "state", state_str);
    cJSON *attrs = cJSON_CreateObject();
    cJSON_AddStringToObject(attrs, "friendly_name", "ESP32 Alarm");
    cJSON_AddNumberToObject(attrs, "supported_features", 7);
    cJSON_AddItemToObject(json, "attributes", attrs);
    
    char *payload = cJSON_PrintUnformatted(json);
    cJSON_Delete(json);
    
    if (!payload) return ESP_ERR_NO_MEM;
    
    esp_http_client_config_t config = {
        .url = url,
        .method = HTTP_METHOD_POST,
        .timeout_ms = 5000,
    };
    
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (!client) {
        free(payload);
        return ESP_FAIL;
    }
    
    char auth_header[320];
    snprintf(auth_header, sizeof(auth_header), "Bearer %s", s_ha_token);
    esp_http_client_set_header(client, "Authorization", auth_header);
    esp_http_client_set_header(client, "Content-Type", "application/json");
    esp_http_client_set_post_field(client, payload, strlen(payload));
    
    esp_err_t ret = esp_http_client_perform(client);
    
    free(payload);
    esp_http_client_cleanup(client);
    
    return ret;
}

esp_err_t ha_direct_update_zone(uint8_t zone_id, zone_state_t state)
{
    if (!s_configured) return ESP_ERR_INVALID_STATE;
    
    zone_config_t config;
    if (zone_manager_get_config(zone_id, &config) != ESP_OK) {
        return ESP_ERR_NOT_FOUND;
    }
    
    const char *state_str;
    switch (state) {
        case ZONE_STATE_NORMAL: state_str = "off"; break;
        case ZONE_STATE_ALARM: state_str = "on"; break;
        case ZONE_STATE_TAMPER: state_str = "on"; break;
        case ZONE_STATE_FAULT: state_str = "on"; break;
        default: state_str = "unknown"; break;
    }
    
    char entity_id[64];
    snprintf(entity_id, sizeof(entity_id), "binary_sensor.esp32_alarm_zone_%d", zone_id);
    
    char url[512];
    snprintf(url, sizeof(url), "%s/api/states/%s", s_ha_url, entity_id);
    
    cJSON *json = cJSON_CreateObject();
    cJSON_AddStringToObject(json, "state", state_str);
    cJSON *attrs = cJSON_CreateObject();
    cJSON_AddStringToObject(attrs, "friendly_name", config.name);
    cJSON_AddStringToObject(attrs, "device_class", "opening");
    cJSON_AddItemToObject(json, "attributes", attrs);
    
    char *payload = cJSON_PrintUnformatted(json);
    cJSON_Delete(json);
    
    if (!payload) return ESP_ERR_NO_MEM;
    
    esp_http_client_config_t config_http = {
        .url = url,
        .method = HTTP_METHOD_POST,
        .timeout_ms = 5000,
    };
    
    esp_http_client_handle_t client = esp_http_client_init(&config_http);
    if (!client) {
        free(payload);
        return ESP_FAIL;
    }
    
    char auth_header[320];
    snprintf(auth_header, sizeof(auth_header), "Bearer %s", s_ha_token);
    esp_http_client_set_header(client, "Authorization", auth_header);
    esp_http_client_set_header(client, "Content-Type", "application/json");
    esp_http_client_set_post_field(client, payload, strlen(payload));
    
    esp_err_t ret = esp_http_client_perform(client);
    
    free(payload);
    esp_http_client_cleanup(client);
    
    return ret;
}

esp_err_t ha_direct_fire_event(const char *event_type, cJSON *event_data)
{
    if (!s_configured) return ESP_ERR_INVALID_STATE;
    
    char url[512];
    snprintf(url, sizeof(url), "%s/api/events/%s", s_ha_url, event_type);
    
    char *payload = cJSON_PrintUnformatted(event_data);
    if (!payload) return ESP_ERR_NO_MEM;
    
    esp_http_client_config_t config = {
        .url = url,
        .method = HTTP_METHOD_POST,
        .timeout_ms = 5000,
    };
    
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (!client) {
        free(payload);
        return ESP_FAIL;
    }
    
    char auth_header[320];
    snprintf(auth_header, sizeof(auth_header), "Bearer %s", s_ha_token);
    esp_http_client_set_header(client, "Authorization", auth_header);
    esp_http_client_set_header(client, "Content-Type", "application/json");
    esp_http_client_set_post_field(client, payload, strlen(payload));
    
    esp_err_t ret = esp_http_client_perform(client);
    
    free(payload);
    esp_http_client_cleanup(client);
    
    return ret;
}

esp_err_t ha_direct_call_service(const char *domain, const char *service, cJSON *service_data)
{
    if (!s_configured) return ESP_ERR_INVALID_STATE;
    
    char url[512];
    snprintf(url, sizeof(url), "%s/api/services/%s/%s", s_ha_url, domain, service);
    
    char *payload = cJSON_PrintUnformatted(service_data);
    if (!payload) return ESP_ERR_NO_MEM;
    
    esp_http_client_config_t config = {
        .url = url,
        .method = HTTP_METHOD_POST,
        .timeout_ms = 5000,
    };
    
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (!client) {
        free(payload);
        return ESP_FAIL;
    }
    
    char auth_header[320];
    snprintf(auth_header, sizeof(auth_header), "Bearer %s", s_ha_token);
    esp_http_client_set_header(client, "Authorization", auth_header);
    esp_http_client_set_header(client, "Content-Type", "application/json");
    esp_http_client_set_post_field(client, payload, strlen(payload));
    
    esp_err_t ret = esp_http_client_perform(client);
    
    free(payload);
    esp_http_client_cleanup(client);
    
    return ret;
}

// WebSocket connection for real-time events (simplified)
typedef struct {
    bool connected;
    TaskHandle_t task;
} ha_ws_ctx_t;

static ha_ws_ctx_t s_ws_ctx = {0};

esp_err_t ha_direct_ws_connect(void)
{
    if (!s_configured) return ESP_ERR_INVALID_STATE;
    // WebSocket implementation would go here
    // For now, return not implemented
    return ESP_ERR_NOT_SUPPORTED;
}

void ha_direct_ws_disconnect(void)
{
    if (s_ws_ctx.task) {
        vTaskDelete(s_ws_ctx.task);
        s_ws_ctx.task = NULL;
    }
    s_ws_ctx.connected = false;
}

bool ha_direct_is_configured(void)
{
    return s_configured;
}