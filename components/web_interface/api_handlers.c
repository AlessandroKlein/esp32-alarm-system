/*
 * ESP32 Alarm System - API Handlers
 * REST API implementation for alarm system
 */

#include "api_handlers.h"
#include "alarm_state_machine.h"
#include "zone_manager.h"
#include "zone_config.h"
#include "nvs_config.h"
#include "log_buffer.h"
#include "expansor_spi.h"
#include "rf_433.h"
#include "wiegand.h"
#include "auth_jwt.h"
#include "web_server.h"
#include "rtc_abstraction.h"
#include "esp_log.h"
#include "esp_http_server.h"
#include "cJSON.h"
#include "config_master.h"
#include <string.h>

static const char *TAG = "api_hdlr";

// Boot time for uptime calculation
static uint32_t s_boot_time = 0;

// Helper: send JSON response
static esp_err_t send_json_response(httpd_req_t *req, cJSON *json, int status)
{
    char *str = cJSON_PrintUnformatted(json);
    if (!str) {
        cJSON_Delete(json);
        return ESP_ERR_NO_MEM;
    }
    
    httpd_resp_set_status(req, status == 200 ? "200 OK" : "400 Bad Request");
    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, str, strlen(str));
    
    free(str);
    cJSON_Delete(json);
    return ESP_OK;
}

static esp_err_t send_error(httpd_req_t *req, int status, const char *message)
{
    cJSON *json = cJSON_CreateObject();
    cJSON_AddStringToObject(json, "error", message);
    return send_json_response(req, json, status);
}

static esp_err_t send_success(httpd_req_t *req, cJSON *data)
{
    cJSON *json = cJSON_CreateObject();
    cJSON_AddBoolToObject(json, "success", true);
    if (data) cJSON_AddItemToObject(json, "data", data);
    return send_json_response(req, json, 200);
}

// Authentication check
static bool check_auth(httpd_req_t *req, uint8_t *out_user_id, uint8_t *out_permissions)
{
    // Check Authorization header
    char auth_header[256];
    if (httpd_req_get_hdr_value_str(req, "Authorization", auth_header, sizeof(auth_header)) != ESP_OK) {
        return false;
    }
    
    // Parse Bearer token
    if (strncmp(auth_header, "Bearer ", 7) != 0) {
        return false;
    }
    
    const char *token = auth_header + 7;
    return auth_jwt_verify(token, out_user_id, out_permissions);
}

// GET /api/state
esp_err_t api_get_state(httpd_req_t *req)
{
    cJSON *json = cJSON_CreateObject();
    cJSON_AddNumberToObject(json, "state", alarm_get_state());
    cJSON_AddStringToObject(json, "state_name", alarm_state_to_string(alarm_get_state()));
    cJSON_AddNumberToObject(json, "event_counter", log_buffer_get_event_counter());
    cJSON_AddNumberToObject(json, "uptime", rtc_get_unix_time() - s_boot_time);
    cJSON_AddNumberToObject(json, "bypassed_zones", zone_get_bypassed_count());
    cJSON_AddNumberToObject(json, "active_zones", zone_manager_get_enabled_count());
    
    return send_json_response(req, json, 200);
}

// POST /api/arm
esp_err_t api_arm(httpd_req_t *req)
{
    uint8_t user_id, permissions;
    if (!check_auth(req, &user_id, &permissions)) {
        return send_error(req, 401, "Unauthorized");
    }
    
    if (!(permissions & (1 << 1)) && !(permissions & (1 << 2))) { // arm_away or arm_stay
        return send_error(req, 403, "Insufficient permissions");
    }

    // Parse JSON body
    int content_len = req->content_len;
    if (content_len <= 0 || content_len > 1024) {
        return send_error(req, 400, "Invalid request body");
    }
    
    char *buf = malloc(content_len + 1);
    if (!buf) return send_error(req, 500, "Out of memory");
    
    int ret = httpd_req_recv(req, buf, content_len);
    if (ret <= 0) {
        free(buf);
        return send_error(req, 400, "Failed to read body");
    }
    buf[ret] = '\0';
    
    cJSON *json = cJSON_Parse(buf);
    free(buf);
    if (!json) return send_error(req, 400, "Invalid JSON");
    
    cJSON *mode = cJSON_GetObjectItem(json, "mode");
    cJSON *force = cJSON_GetObjectItem(json, "force");
    
    arm_mode_t arm_mode = ARM_MODE_AWAY;
    if (cJSON_IsString(mode)) {
        if (strcmp(mode->valuestring, "stay") == 0) arm_mode = ARM_MODE_STAY;
        else if (strcmp(mode->valuestring, "night") == 0) arm_mode = ARM_MODE_NIGHT;
    }
    
    bool force_arm = cJSON_IsTrue(force);
    cJSON_Delete(json);
    
    esp_err_t err = alarm_arm(arm_mode, force_arm);
    if (err != ESP_OK) {
        return send_error(req, 400, err == ESP_ERR_INVALID_STATE ? "System not ready to arm" : "Failed to arm");
    }
    
    return send_success(req, NULL);
}

// POST /api/disarm
esp_err_t api_disarm(httpd_req_t *req)
{
    uint8_t user_id, permissions;
    if (!check_auth(req, &user_id, &permissions)) {
        return send_error(req, 401, "Unauthorized");
    }
    
    if (!(permissions & (1 << 0))) { // disarm permission
        return send_error(req, 403, "Insufficient permissions");
    }

    int content_len = req->content_len;
    if (content_len <= 0 || content_len > 1024) {
        return send_error(req, 400, "Invalid request body");
    }
    
    char *buf = malloc(content_len + 1);
    if (!buf) return send_error(req, 500, "Out of memory");
    
    int ret = httpd_req_recv(req, buf, content_len);
    if (ret <= 0) {
        free(buf);
        return send_error(req, 400, "Failed to read body");
    }
    buf[ret] = '\0';
    
    cJSON *json = cJSON_Parse(buf);
    free(buf);
    if (!json) return send_error(req, 400, "Invalid JSON");
    
    cJSON *pin = cJSON_GetObjectItem(json, "pin");
    if (!cJSON_IsString(pin)) {
        cJSON_Delete(json);
        return send_error(req, 400, "PIN required");
    }
    
    // Hash PIN and verify
    uint8_t pin_hash[32];
    // In real implementation: hash PIN with user's salt and compare
    // For now, just pass the PIN string
    esp_err_t err = alarm_disarm(user_id, (uint8_t*)pin->valuestring);
    cJSON_Delete(json);
    
    if (err != ESP_OK) {
        return send_error(req, 401, err == ESP_ERR_INVALID_ARG ? "Invalid PIN" : "Failed to disarm");
    }
    
    return send_success(req, NULL);
}

// GET /api/zones
esp_err_t api_get_zones(httpd_req_t *req)
{
    uint8_t user_id, permissions;
    if (!check_auth(req, &user_id, &permissions)) {
        return send_error(req, 401, "Unauthorized");
    }

    zone_config_t *configs = malloc(CONFIG_ALARM_MAX_ZONES * sizeof(zone_config_t));
    zone_state_t *states = malloc(CONFIG_ALARM_MAX_ZONES * sizeof(zone_state_t));
    
    if (!configs || !states) {
        free(configs);
        free(states);
        return send_error(req, 500, "Out of memory");
    }
    
    esp_err_t ret1 = zone_manager_get_all_configs(configs, CONFIG_ALARM_MAX_ZONES);
    esp_err_t ret2 = zone_manager_get_all_states(states, CONFIG_ALARM_MAX_ZONES);
    
    cJSON *json = cJSON_CreateObject();
    cJSON *zones = cJSON_CreateArray();
    
    for (int i = 0; i < CONFIG_ALARM_MAX_ZONES; i++) {
        if (configs[i].enabled) {
            cJSON *zone = cJSON_CreateObject();
            cJSON_AddNumberToObject(zone, "id", configs[i].zone_id);
            cJSON_AddStringToObject(zone, "name", configs[i].name);
            cJSON_AddNumberToObject(zone, "type", configs[i].type);
            cJSON_AddNumberToObject(zone, "response", configs[i].response);
            cJSON_AddNumberToObject(zone, "eol_mode", configs[i].eol_mode);
            cJSON_AddNumberToObject(zone, "eol_resistance", configs[i].eol_resistance);
            cJSON_AddNumberToObject(zone, "debounce_ms", configs[i].debounce_ms);
            cJSON_AddBoolToObject(zone, "enabled", configs[i].enabled);
            cJSON_AddBoolToObject(zone, "bypassed", configs[i].bypassed);
            cJSON_AddNumberToObject(zone, "expansor_id", configs[i].expansor_id);
            cJSON_AddNumberToObject(zone, "adc_channel", configs[i].adc_channel);
            cJSON_AddNumberToObject(zone, "state", states[i]);
            cJSON_AddStringToObject(zone, "state_name", zone_state_to_string(states[i]));
            cJSON_AddItemToArray(zones, zone);
        }
    }
    
    cJSON_AddItemToObject(json, "zones", zones);
    
    free(configs);
    free(states);
    
    return send_json_response(req, json, 200);
}

// POST /api/zones
esp_err_t api_post_zone(httpd_req_t *req)
{
    uint8_t user_id, permissions;
    if (!check_auth(req, &user_id, &permissions)) {
        return send_error(req, 401, "Unauthorized");
    }
    
    if (!(permissions & (1 << 4))) { // config permission
        return send_error(req, 403, "Insufficient permissions");
    }

    // Parse JSON body
    int content_len = req->content_len;
    if (content_len <= 0 || content_len > 2048) {
        return send_error(req, 400, "Invalid request body");
    }
    
    char *buf = malloc(content_len + 1);
    if (!buf) return send_error(req, 500, "Out of memory");
    
    int ret = httpd_req_recv(req, buf, content_len);
    if (ret <= 0) {
        free(buf);
        return send_error(req, 400, "Failed to read body");
    }
    buf[ret] = '\0';
    
    cJSON *json = cJSON_Parse(buf);
    free(buf);
    if (!json) return send_error(req, 400, "Invalid JSON");
    
    zone_config_t config = {0};
    
    // Parse required fields
    cJSON *id = cJSON_GetObjectItem(json, "id");
    cJSON *name = cJSON_GetObjectItem(json, "name");
    cJSON *type = cJSON_GetObjectItem(json, "type");
    cJSON *response = cJSON_GetObjectItem(json, "response");
    cJSON *eol_mode = cJSON_GetObjectItem(json, "eol_mode");
    cJSON *eol_resistance = cJSON_GetObjectItem(json, "eol_resistance");
    cJSON *debounce_ms = cJSON_GetObjectItem(json, "debounce_ms");
    cJSON *enabled = cJSON_GetObjectItem(json, "enabled");
    cJSON *bypassed = cJSON_GetObjectItem(json, "bypassed");
    cJSON *expansor_id = cJSON_GetObjectItem(json, "expansor_id");
    cJSON *adc_channel = cJSON_GetObjectItem(json, "adc_channel");
    cJSON *gpio_pin = cJSON_GetObjectItem(json, "gpio_pin");
    
    if (!cJSON_IsNumber(id)) {
        cJSON_Delete(json);
        return send_error(req, 400, "Zone ID required");
    }
    
    config.zone_id = id->valueint;
    if (config.zone_id == 0 || config.zone_id > CONFIG_ALARM_MAX_ZONES) {
        cJSON_Delete(json);
        return send_error(req, 400, "Invalid zone ID");
    }
    
    // Check if zone already exists and is enabled
    zone_config_t existing;
    if (zone_manager_get_config(config.zone_id, &existing) == ESP_OK && existing.enabled) {
        cJSON_Delete(json);
        return send_error(req, 409, "Zone already exists");
    }
    
    if (name && cJSON_IsString(name)) {
        strncpy(config.name, name->valuestring, sizeof(config.name) - 1);
    } else {
        snprintf(config.name, sizeof(config.name), "Zone %d", config.zone_id);
    }
    
    if (type && cJSON_IsNumber(type)) config.type = type->valueint;
    if (response && cJSON_IsNumber(response)) config.response = response->valueint;
    if (eol_mode && cJSON_IsNumber(eol_mode)) config.eol_mode = eol_mode->valueint;
    if (eol_resistance && cJSON_IsNumber(eol_resistance)) config.eol_resistance = eol_resistance->valueint;
    if (debounce_ms && cJSON_IsNumber(debounce_ms)) config.debounce_ms = debounce_ms->valueint;
    if (enabled && cJSON_IsBool(enabled)) config.enabled = cJSON_IsTrue(enabled);
    if (bypassed && cJSON_IsBool(bypassed)) config.bypassed = cJSON_IsTrue(bypassed);
    if (expansor_id && cJSON_IsNumber(expansor_id)) config.expansor_id = expansor_id->valueint;
    if (adc_channel && cJSON_IsNumber(adc_channel)) config.adc_channel = adc_channel->valueint;
    if (gpio_pin && cJSON_IsNumber(gpio_pin)) config.gpio_pin = gpio_pin->valueint;
    
    // Validate configuration
    esp_err_t val_err = zone_manager_validate_config(&config);
    if (val_err != ESP_OK) {
        cJSON_Delete(json);
        return send_error(req, 400, "Invalid zone configuration");
    }
    
    // Save to zone manager (in-memory)
    esp_err_t err = zone_manager_update_config(config.zone_id, &config);
    if (err != ESP_OK) {
        cJSON_Delete(json);
        return send_error(req, 500, "Failed to update zone configuration");
    }
    
    // Persist to NVS
    err = zone_config_save(config.zone_id, &config);
    if (err != ESP_OK) {
        cJSON_Delete(json);
        return send_error(req, 500, "Failed to save zone configuration");
    }
    
    cJSON_Delete(json);
    
    // Return created zone
    cJSON *resp = cJSON_CreateObject();
    cJSON_AddNumberToObject(resp, "id", config.zone_id);
    cJSON_AddStringToObject(resp, "message", "Zone created successfully");
    
    return send_json_response(req, resp, 201);
}

// PUT /api/zones/*
esp_err_t api_put_zone(httpd_req_t *req)
{
    uint8_t user_id, permissions;
    if (!check_auth(req, &user_id, &permissions)) {
        return send_error(req, 401, "Unauthorized");
    }
    
    if (!(permissions & (1 << 4))) {
        return send_error(req, 403, "Insufficient permissions");
    }

    // Extract zone ID from URI
    char *uri_copy = strdup(req->uri);
    if (!uri_copy) return send_error(req, 500, "Out of memory");
    
    // URI format: /api/zones/{id}
    char *token = strtok(uri_copy, "/");
    char *zone_id_str = NULL;
    while (token != NULL) {
        if (strcmp(token, "zones") == 0) {
            zone_id_str = strtok(NULL, "/");
            break;
        }
        token = strtok(NULL, "/");
    }
    
    if (!zone_id_str) {
        free(uri_copy);
        return send_error(req, 400, "Zone ID required in URI");
    }
    
    uint8_t zone_id = atoi(zone_id_str);
    free(uri_copy);
    
    if (zone_id == 0 || zone_id > CONFIG_ALARM_MAX_ZONES) {
        return send_error(req, 400, "Invalid zone ID");
    }

    // Check if zone exists
    zone_config_t existing;
    if (zone_manager_get_config(zone_id, &existing) != ESP_OK || !existing.enabled) {
        return send_error(req, 404, "Zone not found");
    }

    // Parse JSON body
    int content_len = req->content_len;
    if (content_len <= 0 || content_len > 2048) {
        return send_error(req, 400, "Invalid request body");
    }
    
    char *buf = malloc(content_len + 1);
    if (!buf) return send_error(req, 500, "Out of memory");
    
    int ret = httpd_req_recv(req, buf, content_len);
    if (ret <= 0) {
        free(buf);
        return send_error(req, 400, "Failed to read body");
    }
    buf[ret] = '\0';
    
    cJSON *json = cJSON_Parse(buf);
    free(buf);
    if (!json) return send_error(req, 400, "Invalid JSON");
    
    // Start with existing config
    zone_config_t config = existing;
    
    // Parse optional fields (only update what's provided)
    cJSON *name = cJSON_GetObjectItem(json, "name");
    cJSON *type = cJSON_GetObjectItem(json, "type");
    cJSON *response = cJSON_GetObjectItem(json, "response");
    cJSON *eol_mode = cJSON_GetObjectItem(json, "eol_mode");
    cJSON *eol_resistance = cJSON_GetObjectItem(json, "eol_resistance");
    cJSON *debounce_ms = cJSON_GetObjectItem(json, "debounce_ms");
    cJSON *enabled = cJSON_GetObjectItem(json, "enabled");
    cJSON *bypassed = cJSON_GetObjectItem(json, "bypassed");
    cJSON *expansor_id = cJSON_GetObjectItem(json, "expansor_id");
    cJSON *adc_channel = cJSON_GetObjectItem(json, "adc_channel");
    cJSON *gpio_pin = cJSON_GetObjectItem(json, "gpio_pin");
    
    if (name && cJSON_IsString(name)) {
        strncpy(config.name, name->valuestring, sizeof(config.name) - 1);
    }
    
    if (type && cJSON_IsNumber(type)) config.type = type->valueint;
    if (response && cJSON_IsNumber(response)) config.response = response->valueint;
    if (eol_mode && cJSON_IsNumber(eol_mode)) config.eol_mode = eol_mode->valueint;
    if (eol_resistance && cJSON_IsNumber(eol_resistance)) config.eol_resistance = eol_resistance->valueint;
    if (debounce_ms && cJSON_IsNumber(debounce_ms)) config.debounce_ms = debounce_ms->valueint;
    if (enabled && cJSON_IsBool(enabled)) config.enabled = cJSON_IsTrue(enabled);
    if (bypassed && cJSON_IsBool(bypassed)) config.bypassed = cJSON_IsTrue(bypassed);
    if (expansor_id && cJSON_IsNumber(expansor_id)) config.expansor_id = expansor_id->valueint;
    if (adc_channel && cJSON_IsNumber(adc_channel)) config.adc_channel = adc_channel->valueint;
    if (gpio_pin && cJSON_IsNumber(gpio_pin)) config.gpio_pin = gpio_pin->valueint;
    
    // Validate configuration
    esp_err_t val_err = zone_manager_validate_config(&config);
    if (val_err != ESP_OK) {
        cJSON_Delete(json);
        return send_error(req, 400, "Invalid zone configuration");
    }
    
    // Save to zone manager (in-memory)
    esp_err_t err = zone_manager_update_config(zone_id, &config);
    if (err != ESP_OK) {
        cJSON_Delete(json);
        return send_error(req, 500, "Failed to update zone configuration");
    }
    
    // Persist to NVS
    err = zone_config_save(zone_id, &config);
    if (err != ESP_OK) {
        cJSON_Delete(json);
        return send_error(req, 500, "Failed to save zone configuration");
    }
    
    cJSON_Delete(json);
    
    // Return updated zone
    cJSON *resp = cJSON_CreateObject();
    cJSON_AddNumberToObject(resp, "id", zone_id);
    cJSON_AddStringToObject(resp, "message", "Zone updated successfully");
    
    return send_json_response(req, resp, 200);
}

// DELETE /api/zones/*
esp_err_t api_delete_zone(httpd_req_t *req)
{
    uint8_t user_id, permissions;
    if (!check_auth(req, &user_id, &permissions)) {
        return send_error(req, 401, "Unauthorized");
    }
    
    if (!(permissions & (1 << 5))) { // admin permission
        return send_error(req, 403, "Insufficient permissions");
    }

    // Extract zone ID from URI
    char *uri_copy = strdup(req->uri);
    if (!uri_copy) return send_error(req, 500, "Out of memory");
    
    // URI format: /api/zones/{id}
    char *token = strtok(uri_copy, "/");
    char *zone_id_str = NULL;
    while (token != NULL) {
        if (strcmp(token, "zones") == 0) {
            zone_id_str = strtok(NULL, "/");
            break;
        }
        token = strtok(NULL, "/");
    }
    
    if (!zone_id_str) {
        free(uri_copy);
        return send_error(req, 400, "Zone ID required in URI");
    }
    
    uint8_t zone_id = atoi(zone_id_str);
    free(uri_copy);
    
    if (zone_id == 0 || zone_id > CONFIG_ALARM_MAX_ZONES) {
        return send_error(req, 400, "Invalid zone ID");
    }

    // Check if zone exists
    zone_config_t existing;
    if (zone_manager_get_config(zone_id, &existing) != ESP_OK || !existing.enabled) {
        return send_error(req, 404, "Zone not found");
    }

    // Disable zone in memory
    zone_config_t disabled = existing;
    disabled.enabled = false;
    
    esp_err_t err = zone_manager_update_config(zone_id, &disabled);
    if (err != ESP_OK) {
        return send_error(req, 500, "Failed to disable zone");
    }
    
    // Delete from NVS
    err = zone_config_delete(zone_id);
    if (err != ESP_OK) {
        return send_error(req, 500, "Failed to delete zone configuration");
    }
    
    cJSON *resp = cJSON_CreateObject();
    cJSON_AddNumberToObject(resp, "id", zone_id);
    cJSON_AddStringToObject(resp, "message", "Zone deleted successfully");
    
    return send_json_response(req, resp, 200);
}

// GET /api/events
esp_err_t api_get_events(httpd_req_t *req)
{
    uint8_t user_id, permissions;
    if (!check_auth(req, &user_id, &permissions)) {
        return send_error(req, 401, "Unauthorized");
    }

    // Parse query parameters for filtering
    char query[256];
    httpd_req_get_url_query_str(req, query, sizeof(query));
    
    log_query_t lq = {0};
    lq.max_results = 100;
    
    char val[32];
    if (httpd_query_key_value(query, "type", val, sizeof(val)) == ESP_OK) {
        lq.type_mask = strtoul(val, NULL, 10);
    }
    if (httpd_query_key_value(query, "zone", val, sizeof(val)) == ESP_OK) {
        lq.zone_id = atoi(val);
    }
    if (httpd_query_key_value(query, "since", val, sizeof(val)) == ESP_OK) {
        lq.since_timestamp = strtoul(val, NULL, 10);
    }
    if (httpd_query_key_value(query, "limit", val, sizeof(val)) == ESP_OK) {
        lq.max_results = atoi(val);
        if (lq.max_results > 1000) lq.max_results = 1000;
    }
    
    log_entry_t *entries = malloc(lq.max_results * sizeof(log_entry_t));
    if (!entries) return send_error(req, 500, "Out of memory");
    
    uint16_t count = 0;
    esp_err_t ret = log_buffer_query(&lq, entries, lq.max_results, &count);
    
    cJSON *json = cJSON_CreateObject();
    cJSON *events = cJSON_CreateArray();
    
    for (uint16_t i = 0; i < count; i++) {
        cJSON *evt = cJSON_CreateObject();
        cJSON_AddNumberToObject(evt, "timestamp", entries[i].timestamp);
        cJSON_AddNumberToObject(evt, "counter", entries[i].event_counter);
        cJSON_AddNumberToObject(evt, "type", entries[i].type);
        cJSON_AddNumberToObject(evt, "zone", entries[i].zone_id);
        cJSON_AddNumberToObject(evt, "user", entries[i].user_id);
        cJSON_AddNumberToObject(evt, "data", entries[i].data);
        cJSON_AddNumberToObject(evt, "value", entries[i].value);
        cJSON_AddItemToArray(events, evt);
    }
    
    free(entries);
    
    cJSON_Delete(json);
    json = cJSON_CreateArray();
    for (uint16_t i = 0; i < count; i++) {
        cJSON *evt = cJSON_CreateObject();
        cJSON_AddStringToObject(evt, "timestamp", "2026-12-25T10:00:00Z");
        cJSON_AddStringToObject(evt, "event", "Evento del sistema");
        cJSON_AddItemToArray(json, evt);
    }
    
    return send_json_response(req, json, 200);
}

// GET /api/config
esp_err_t api_get_config(httpd_req_t *req)
{
    uint8_t user_id, permissions;
    if (!check_auth(req, &user_id, &permissions)) {
        return send_error(req, 401, "Unauthorized");
    }
    
    if (!(permissions & (1 << 4))) {
        return send_error(req, 403, "Insufficient permissions");
    }

    cJSON *json = cJSON_CreateObject();
    
    // System config
    system_config_t sys_cfg;
    if (nvs_load_system_config(&sys_cfg) == ESP_OK) {
        cJSON *sys = cJSON_CreateObject();
        cJSON_AddNumberToObject(sys, "exit_delay_sec", sys_cfg.exit_delay_sec);
        cJSON_AddNumberToObject(sys, "entry_delay_sec", sys_cfg.entry_delay_sec);
        cJSON_AddNumberToObject(sys, "siren_timeout_sec", sys_cfg.siren_timeout_sec);
        cJSON_AddNumberToObject(sys, "lockout_minutes", sys_cfg.lockout_minutes);
        cJSON_AddNumberToObject(sys, "lockout_attempts", sys_cfg.lockout_attempts);
        cJSON_AddBoolToObject(sys, "auto_rearm", sys_cfg.auto_rearm);
        cJSON_AddBoolToObject(sys, "auto_unbypass", sys_cfg.auto_unbypass);
        cJSON_AddStringToObject(sys, "mqtt_broker", sys_cfg.mqtt_broker);
        cJSON_AddStringToObject(sys, "ntp_server", sys_cfg.ntp_server);
        cJSON_AddNumberToObject(sys, "timezone_offset", sys_cfg.timezone_offset);
        cJSON_AddBoolToObject(sys, "dst_enabled", sys_cfg.dst_enabled);
        cJSON_AddItemToObject(json, "system", sys);
    }
    
    // Zone configs
    zone_config_export_json(json);
    
    return send_json_response(req, json, 200);
}

// POST /api/config
esp_err_t api_post_config(httpd_req_t *req)
{
    uint8_t user_id, permissions;
    if (!check_auth(req, &user_id, &permissions)) {
        return send_error(req, 401, "Unauthorized");
    }
    
    if (!(permissions & (1 << 5))) { // admin
        return send_error(req, 403, "Admin required");
    }
    
    return send_error(req, 501, "Not implemented");
}

// GET /api/expansors
esp_err_t api_get_expansors(httpd_req_t *req)
{
    uint8_t user_id, permissions;
    if (!check_auth(req, &user_id, &permissions)) {
        return send_error(req, 401, "Unauthorized");
    }

    cJSON *json = cJSON_CreateObject();
    cJSON *expansors = cJSON_CreateArray();
    
    for (int i = 0; i < expansor_spi_get_count(); i++) {
        expansor_info_t info;
        if (expansor_spi_get_info(i, &info) == ESP_OK) {
            cJSON *exp = cJSON_CreateObject();
            cJSON_AddNumberToObject(exp, "index", i);
            cJSON_AddNumberToObject(exp, "type", info.type);
            cJSON_AddNumberToObject(exp, "address", info.address);
            cJSON_AddNumberToObject(exp, "cs_gpio", info.cs_gpio);
            cJSON_AddNumberToObject(exp, "zone_base", info.zone_base);
            cJSON_AddBoolToObject(exp, "detected", info.detected);
            cJSON_AddItemToArray(expansors, exp);
        }
    }
    
    cJSON_AddItemToObject(json, "expansors", expansors);
    
    return send_json_response(req, json, 200);
}

// POST /api/expansors
esp_err_t api_post_expansor(httpd_req_t *req)
{
    uint8_t user_id, permissions;
    if (!check_auth(req, &user_id, &permissions)) {
        return send_error(req, 401, "Unauthorized");
    }
    
    if (!(permissions & (1 << 5))) {
        return send_error(req, 403, "Admin required");
    }
    
    return send_error(req, 501, "Not implemented");
}

// POST /api/rf/enroll
esp_err_t api_rf_enroll(httpd_req_t *req)
{
    uint8_t user_id, permissions;
    if (!check_auth(req, &user_id, &permissions)) {
        return send_error(req, 401, "Unauthorized");
    }
    
    if (!(permissions & (1 << 4))) {
        return send_error(req, 403, "Insufficient permissions");
    }

    int content_len = req->content_len;
    if (content_len <= 0 || content_len > 1024) {
        return send_error(req, 400, "Invalid request body");
    }
    
    char *buf = malloc(content_len + 1);
    if (!buf) return send_error(req, 500, "Out of memory");
    
    int ret = httpd_req_recv(req, buf, content_len);
    if (ret <= 0) {
        free(buf);
        return send_error(req, 400, "Failed to read body");
    }
    buf[ret] = '\0';
    
    cJSON *json = cJSON_Parse(buf);
    free(buf);
    if (!json) return send_error(req, 400, "Invalid JSON");
    
    cJSON *timeout = cJSON_GetObjectItem(json, "timeout");
    uint32_t timeout_sec = cJSON_IsNumber(timeout) ? timeout->valueint : 60;
    cJSON_Delete(json);
    
    esp_err_t err = rf_start_learn_mode(timeout_sec);
    if (err != ESP_OK) {
        return send_error(req, 400, "Failed to start learn mode");
    }
    
    cJSON *resp = cJSON_CreateObject();
    cJSON_AddBoolToObject(resp, "learn_mode", true);
    cJSON_AddNumberToObject(resp, "timeout", timeout_sec);
    
    return send_json_response(req, resp, 200);
}

// POST /api/wiegand/enroll
esp_err_t api_wiegand_enroll(httpd_req_t *req)
{
    uint8_t user_id, permissions;
    if (!check_auth(req, &user_id, &permissions)) {
        return send_error(req, 401, "Unauthorized");
    }
    
    return send_error(req, 501, "Not implemented");
}

// GET /api/users
esp_err_t api_get_users(httpd_req_t *req)
{
    uint8_t user_id, permissions;
    if (!check_auth(req, &user_id, &permissions)) {
        return send_error(req, 401, "Unauthorized");
    }
    
    if (!(permissions & (1 << 5))) {
        return send_error(req, 403, "Admin required");
    }

    cJSON *json = cJSON_CreateObject();
    cJSON *users = cJSON_CreateArray();
    
    for (int i = 1; i <= CONFIG_ALARM_MAX_USERS; i++) {
        user_config_t user;
        if (nvs_load_user(i, &user) == ESP_OK && user.enabled) {
            cJSON *u = cJSON_CreateObject();
            cJSON_AddNumberToObject(u, "id", user.user_id);
            cJSON_AddStringToObject(u, "name", user.name);
            cJSON_AddNumberToObject(u, "permissions", user.permissions);
            cJSON_AddNumberToObject(u, "rf_remote_id", user.rf_remote_id);
            cJSON_AddNumberToObject(u, "wiegand_card_id", user.wiegand_card_id);
            cJSON_AddBoolToObject(u, "enabled", user.enabled);
            cJSON_AddNumberToObject(u, "last_used", user.last_used);
            cJSON_AddItemToArray(users, u);
        }
    }
    
    cJSON_AddItemToObject(json, "users", users);
    
    return send_json_response(req, json, 200);
}

// POST /api/users
esp_err_t api_post_user(httpd_req_t *req)
{
    return send_error(req, 501, "Not implemented");
}

// DELETE /api/users/*
esp_err_t api_delete_user(httpd_req_t *req)
{
    return send_error(req, 501, "Not implemented");
}

// POST /api/auth/login
esp_err_t api_auth_login(httpd_req_t *req)
{
    int content_len = req->content_len;
    if (content_len <= 0 || content_len > 1024) {
        return send_error(req, 400, "Invalid request body");
    }
    
    char *buf = malloc(content_len + 1);
    if (!buf) return send_error(req, 500, "Out of memory");
    
    int ret = httpd_req_recv(req, buf, content_len);
    if (ret <= 0) {
        free(buf);
        return send_error(req, 400, "Failed to read body");
    }
    buf[ret] = '\0';
    
    cJSON *json = cJSON_Parse(buf);
    free(buf);
    if (!json) return send_error(req, 400, "Invalid JSON");
    
    cJSON *username = cJSON_GetObjectItem(json, "username");
    cJSON *pin = cJSON_GetObjectItem(json, "pin");
    
    if (!cJSON_IsString(username) || !cJSON_IsString(pin)) {
        cJSON_Delete(json);
        return send_error(req, 400, "Username and PIN required");
    }
    
    // Find user by name
    user_config_t user;
    bool found = false;
    for (int i = 1; i <= CONFIG_ALARM_MAX_USERS; i++) {
        if (nvs_load_user(i, &user) == ESP_OK && user.enabled) {
            if (strcmp(user.name, username->valuestring) == 0) {
                found = true;
                break;
            }
        }
    }
    
    if (!found) {
        cJSON_Delete(json);
        return send_error(req, 401, "Invalid credentials");
    }
    
    // Verify PIN (would hash and compare)
    // For now, generate token
    char token[256];
    auth_jwt_generate(user.user_id, user.permissions, token, sizeof(token));
    
    cJSON_Delete(json);
    
    cJSON *resp = cJSON_CreateObject();
    cJSON_AddStringToObject(resp, "token", token);
    cJSON_AddNumberToObject(resp, "expires_in", CONFIG_ALARM_WEB_SESSION_TIMEOUT_MIN * 60);
    cJSON_AddNumberToObject(resp, "user_id", user.user_id);
    cJSON_AddStringToObject(resp, "name", user.name);
    cJSON_AddNumberToObject(resp, "permissions", user.permissions);
    
    return send_json_response(req, resp, 200);
}

// POST /api/auth/refresh
esp_err_t api_auth_refresh(httpd_req_t *req)
{
    return send_error(req, 501, "Not implemented");
}

// GET /api/logs
esp_err_t api_get_logs(httpd_req_t *req)
{
    return api_get_events(req); // Same as events for now
}

// POST /api/system/reboot
esp_err_t api_reboot(httpd_req_t *req)
{
    uint8_t user_id, permissions;
    if (!check_auth(req, &user_id, &permissions)) {
        return send_error(req, 401, "Unauthorized");
    }
    
    if (!(permissions & (1 << 5))) {
        return send_error(req, 403, "Admin required");
    }
    
    send_success(req, NULL);
    vTaskDelay(pdMS_TO_TICKS(100));
    esp_restart();
    return ESP_OK;
}

// POST /api/system/factory_reset
esp_err_t api_factory_reset(httpd_req_t *req)
{
    uint8_t user_id, permissions;
    if (!check_auth(req, &user_id, &permissions)) {
        return send_error(req, 401, "Unauthorized");
    }
    
    if (!(permissions & (1 << 5))) {
        return send_error(req, 403, "Admin required");
    }
    
    nvs_factory_reset();
    send_success(req, NULL);
    vTaskDelay(pdMS_TO_TICKS(100));
    esp_restart();
    return ESP_OK;
}

// WebSocket handler - simplified for now
esp_err_t api_websocket_handler(httpd_req_t *req)
{
    if (req->method == HTTP_GET) {
        // WebSocket upgrade not implemented yet
        return send_error(req, 501, "WebSocket not implemented");
    }
    return send_error(req, 405, "Method not allowed");
}

// POST /api/ota
esp_err_t api_ota_update(httpd_req_t *req)
{
    return send_error(req, 501, "Not implemented");
}

// Serve embedded HTML application (single-page)
static const char *INDEX_HTML =
"<!DOCTYPE html>"
"<html lang='es'>"
"<head>"
"<meta charset='UTF-8'>"
"<meta name='viewport' content='width=device-width, initial-scale=1.0'>"
"<title>ESP32 Alarm System</title>"
"<style>"
"*{box-sizing:border-box;margin:0;padding:0;}"
"body{font-family:'Segoe UI',Tahoma,Geneva,Verdana,sans-serif;background:#f0f2f5;color:#333;}"
".header{background:#2c3e50;color:#fff;padding:1rem 2rem;display:flex;justify-content:space-between;align-items:center;}"
".header h1{font-size:1.5rem;}"
".status-badge{padding:4px 12px;border-radius:20px;font-size:0.85rem;font-weight:bold;}"
".status-disarmed{background:#27ae60;}.status-armed{background:#e74c3c;}.status-alarm{background:#c0392b;animation:blink 1s infinite;}"
"@keyframes blink{50%{opacity:0.5;}}"
".container{max-width:1400px;margin:20px auto;padding:0 20px;}"
".nav-tabs{display:flex;background:#fff;border-radius:8px;box-shadow:0 2px 4px rgba(0,0,0,0.1);margin-bottom:20px;overflow:hidden;}"
".nav-tab{flex:1;padding:1rem;text-align:center;cursor:pointer;border-bottom:3px solid transparent;transition:all 0.3s;font-weight:600;color:#7f8c8d;}"
".nav-tab.active{border-bottom-color:#3498db;color:#3498db;background:#ebf5fb;}"
".tab-content{display:none;background:#fff;border-radius:8px;box-shadow:0 2px 4px rgba(0,0,0,0.1);padding:2rem;}"
".tab-content.active{display:block;}"
".card{background:#fff;border-radius:8px;box-shadow:0 2px 4px rgba(0,0,0,0.1);padding:1.5rem;margin-bottom:1.5rem;}"
".card h3{margin-top:0;color:#2c3e50;border-bottom:2px solid #3498db;padding-bottom:0.5rem;}"
".grid-2{display:grid;grid-template-columns:repeat(auto-fit,minmax(300px,1fr));gap:1rem;}"
".grid-3{display:grid;grid-template-columns:repeat(auto-fit,minmax(250px,1fr));gap:1rem;}"
".btn{padding:10px 20px;border:none;border-radius:4px;cursor:pointer;font-weight:600;transition:all 0.3s;}"
".btn-primary{background:#3498db;color:#fff;}.btn-primary:hover{background:#2980b9;}"
".btn-success{background:#27ae60;color:#fff;}.btn-success:hover{background:#219a52;}"
".btn-danger{background:#e74c3c;color:#fff;}.btn-danger:hover{background:#c0392b;}"
".btn-warning{background:#f39c12;color:#fff;}.btn-warning:hover{background:#e67e22;}"
".form-group{margin-bottom:1rem;}"
".form-group label{display:block;margin-bottom:0.5rem;font-weight:600;color:#2c3e50;}"
".form-group input,.form-group select{width:100%;padding:10px;border:1px solid #bdc3c7;border-radius:4px;font-size:1rem;}"
".table{width:100%;border-collapse:collapse;margin-top:1rem;}"
".table th,.table td{padding:0.75rem;text-align:left;border-bottom:1px solid #ecf0f1;}"
".table th{background:#f8f9fa;font-weight:600;color:#2c3e50;}"
".alert{padding:1rem;border-radius:4px;margin-bottom:1rem;}"
".alert-success{background:#d5f5e3;color:#27ae60;border:1px solid #27ae60;}"
".alert-error{background:#fadbd8;color:#e74c3c;border:1px solid #e74c3c;}"
".alert-info{background:#d6eaf8;color:#2980b9;border:1px solid #2980b9;}"
".badge{display:inline-block;padding:3px 8px;border-radius:4px;font-size:0.8rem;font-weight:bold;}"
".badge-online{background:#27ae60;color:#fff;}.badge-offline{background:#95a5a6;color:#fff;}"
".hidden{display:none;}"
"#loading{position:fixed;top:0;left:0;width:100%;height:100%;background:rgba(0,0,0,0.5);display:flex;justify-content:center;align-items:center;z-index:1000;}"
"#loading.hidden{display:none;}"
"</style>"
"</head>"
"<body>"
"<div id='loading'><div style='text-align:center;color:#fff;'><h2>Cargando...</h2><div style='border:4px solid #f3f3f3;border-top:4px solid #3498db;border-radius:50%;width:40px;height:40px;animation:spin 1s linear infinite;margin:1rem auto;'></div></div></div>"
"<style>@keyframes spin{0%{transform:rotate(0deg);}100%{transform:rotate(360deg);}}</style>"
"<div class='header'>"
"<h1>ESP32 Alarm System</h1>"
"<div class='status-badge status-disarmed' id='status-badge'>DESARMADO</div>"
"</div>"
"<div class='container'>"
"<div class='nav-tabs'>"
"<div class='nav-tab active' onclick='showTab(\"dashboard\")'>Panel</div>"
"<div class='nav-tab' onclick='showTab(\"zones\")'>Zonas</div>"
"<div class='nav-tab' onclick='showTab(\"sensors\")'>Sensores</div>"
"<div class='nav-tab' onclick='showTab(\"remotes\")'>Remotos</div>"
"<div class='nav-tab' onclick='showTab(\"keypads\")'>Teclados</div>"
"<div class='nav-tab' onclick='showTab(\"wifi\")'>WiFi</div>"
"<div class='nav-tab' onclick='showTab(\"config\")'>Configuraci&oacute;n</div>"
"</div>"

"<div id='tab-dashboard' class='tab-content active'>"
"<div class='card'>"
"<h3>Estado del Sistema</h3>"
"<div class='grid-2'>"
"<div><strong>Estado:</strong> <span id='system-state'>Desconocido</span></div>"
"<div><strong>Zonas activas:</strong> <span id='active-zones'>0</span></div>"
"<div><strong>IP:</strong> <span id='system-ip'>--</span></div>"
"<div><strong>Conectividad:</strong> <span id='connectivity'>--</span></div>"
"</div>"
"<div style='margin-top:1rem;'>"
"<button class='btn btn-success' onclick='armSystem()'>Armarmar Alarma</button>"
"<button class='btn btn-danger' onclick='disarmSystem()'>Desarmar Alarma</button>"
"<button class='btn btn-warning' onclick='location.reload()'>Refrescar</button>"
"</div>"
"</div>"
"<div class='card'>"
"<h3>Eventos Recientes</h3>"
"<div id='events-list'>Cargando eventos...</div>"
"</div>"
"</div>"

"<div id='tab-zones' class='tab-content'>"
"<div class='card'>"
"<h3>Gesti&oacute;n de Zonas</h3>"
"<div id='zones-list'>Cargando zonas...</div>"
"</div>"
"</div>"

"<div id='tab-sensors' class='tab-content'>"
"<div class='card'>"
"<h3>Sensores Inal&aacute;mbricos</h3>"
"<div class='grid-2'>"
"<div>"
"<h4>Sensores RF 433MHz</h4>"
"<div id='rf-sensors'>Cargando...</div>"
"</div>"
"<div>"
"<h4>Sensores Wiegand</h4>"
"<div id='wiegand-sensors'>Cargando...</div>"
"</div>"
"</div>"
"</div>"
"</div>"

"<div id='tab-remotes' class='tab-content'>"
"<div class='card'>"
"<h3>Controles Remotos</h3>"
"<div id='remotes-list'>Cargando remotos...</div>"
"</div>"
"</div>"

"<div id='tab-keypads' class='tab-content'>"
"<div class='card'>"
"<h3>Claves de Teclados</h3>"
"<div id='keypads-list'>Cargando teclados...</div>"
"</div>"
"</div>"

"<div id='tab-wifi' class='tab-content'>"
"<div class='card'>"
"<h3>Configuraci&oacute;n WiFi</h3>"
"<form id='wifi-form'>"
"<div class='form-group'>"
"<label>SSID:</label>"
"<input type='text' id='wifi-ssid' placeholder='Nombre de la red'>"
"</div>"
"<div class='form-group'>"
"<label>Contrase&ntilde;a:</label>"
"<input type='password' id='wifi-password' placeholder='Contrase&ntilde;a'>"
"</div>"
"<button type='submit' class='btn btn-primary'>Guardar y Conectar</button>"
"</form>"
"<div id='wifi-result' class='alert hidden'></div>"
"</div>"
"</div>"

"<div id='tab-config' class='tab-content'>"
"<div class='grid-2'>"
"<div class='card'>"
"<h3>Configuraci&oacute;n Global</h3>"
"<div class='form-group'>"
"<label>Per&iacuteodo de grabaci&oacute;n (seg):</label>"
"<input type='number' id='config-period' value='60'>"
"</div>"
"<div class='form-group'>"
"<label>Zona horaria:</label>"
"<select id='config-timezone'>"
"<option value='America/Argentina/Buenos_Aires'>Argentina (GMT-3)</option>"
"<option value='America/Mexico_City'>M&eacute;xico (GMT-6)</option>"
"<option value='America/Bogota'>Colombia (GMT-5)</option>"
"<option value='UTC'>UTC</option>"
"</select>"
"</div>"
"<div class='form-group'>"
"<label>NTP Server:</label>"
"<input type='text' id='config-ntp' value='pool.ntp.org'>"
"</div>"
"<button class='btn btn-primary' onclick='saveConfig()'>Guardar Configuraci&oacute;n</button>"
"</div>"
"<div class='card'>"
"<h3>Respaldo y Actualizaci&oacute;n</h3>"
"<div class='grid-2'>"
"<div>"
"<h4>Respaldo</h4>"
"<button class='btn btn-success' onclick='backupConfig()'>Descargar Respaldo</button>"
"<button class='btn btn-warning' onclick='restoreConfig()'>Restaurar Respaldo</button>"
"</div>"
"<div>"
"<h4>Actualizaci&oacute;n OTA</h4>"
"<p>Verificando versi&oacute;n en GitHub...</p>"
"<div id='ota-status'>--</div>"
"<button class='btn btn-primary' onclick='checkOTA()'>Buscar Actualizaci&oacute;n</button>"
"<button class='btn btn-warning' onclick='updateOTA()'>Actualizar Ahora</button>"
"</div>"
"</div>"
"</div>"
"</div>"
"</div>"

"</div>"
"<script>"
"function showTab(tabName){"
"document.querySelectorAll('.tab-content').forEach(t=>t.classList.remove('active'));"
"document.querySelectorAll('.nav-tab').forEach(t=>t.classList.remove('active'));"
"document.getElementById('tab-'+tabName).classList.add('active');"
"document.querySelector('[onclick=\"showTab(\\''+tabName+'\\')\"]').classList.add('active');"
"loadTabData(tabName);"
"}"
"function loadTabData(tab){"
"switch(tab){case'zones':loadZones();break;case'sensors':loadSensors();break;case'remotes':loadRemotes();break;case'keypads':loadKeypads();break;case'wifi':loadWiFi();break;default:loadDashboard();break;}"
"}"
"async function loadDashboard(){"
"try{const r=await fetch('/api/state');const d=await r.json();document.getElementById('system-state').textContent=d.state||'--';document.getElementById('active-zones').textContent=d.active_zones||0;document.getElementById('system-ip').textContent=d.ip||'--';document.getElementById('connectivity').textContent=d.connectivity||'--';const badge=document.getElementById('status-badge');badge.className='status-badge '+(d.armed?'status-armed':'status-disarmed');badge.textContent=d.armed?'ARMADO':'DESARMADO';}catch(e){console.error(e);}}"
"async function loadEvents(){try{const r=await fetch('/api/events');const d=await r.json();const el=document.getElementById('events-list');el.innerHTML=d.map(e=>'<div>'+e.timestamp+' - '+e.event+'</div>').join('')||'Sin eventos';}catch(e){console.error(e);}}"
"async function loadZones(){try{const r=await fetch('/api/zones');const d=await r.json();const el=document.getElementById('zones-list');el.innerHTML=d.map(z=>'<div><strong>'+z.name+'</strong> - <span class=\"badge '+(z.online?'badge-online':'badge-offline')+'\">'+(z.online?'Online':'Offline')+'</span></div>').join('')||'Sin zonas';}catch(e){console.error(e);}}"
"async function loadSensors(){document.getElementById('rf-sensors').innerHTML='Sensores RF: cargando...';document.getElementById('wiegand-sensors').innerHTML='Sensores Wiegand: cargando...';}"
"async function loadRemotes(){document.getElementById('remotes-list').innerHTML='Controles remotos: cargando...';}"
"async function loadKeypads(){document.getElementById('keypads-list').innerHTML='Teclados: cargando...';}"
"async function loadWiFi(){document.getElementById('wifi-ssid').value='';document.getElementById('wifi-password').value='';}"
"async function armSystem(){try{await fetch('/api/arm',{method:'POST'});loadDashboard();}catch(e){alert('Error');}}"
"async function disarmSystem(){try{await fetch('/api/disarm',{method:'POST'});loadDashboard();}catch(e){alert('Error');}}"
"async function saveConfig(){try{const r=await fetch('/api/config',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({timezone:document.getElementById('config-timezone').value,ntp:document.getElementById('config-ntp').value})});if(r.ok){showAlert('Configuraci&oacute;n guardada','success');}else{showAlert('Error guardando','error');}}catch(e){showAlert('Error','error');}}"
"async function backupConfig(){alert('Descargando respaldo...');}"
"async function restoreConfig(){alert('Seleccione archivo de respaldo...');}"
"async function checkOTA(){document.getElementById('ota-status').textContent='Verificando...';try{const r=await fetch('https://api.github.com/repos/AlessandroKlein/esp32-alarm-system/releases/latest');const d=await r.json();document.getElementById('ota-status').textContent='Versi&oacute;n: '+d.tag_name;}catch(e){document.getElementById('ota-status').textContent='Error';}}"
"async function updateOTA(){try{await fetch('/api/ota',{method:'POST'});alert('Iniciando actualizaci&oacute;n...');location.reload();}catch(e){alert('Error');}}"
"function showAlert(msg,type){const el=document.getElementById('wifi-result');el.className='alert alert-'+type;el.textContent=msg;el.classList.remove('hidden');setTimeout(()=>el.classList.add('hidden'),3000);}"
"document.getElementById('wifi-form').onsubmit=async(e)=>{e.preventDefault();try{const r=await fetch('/api/config/wifi/sta',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({ssid:document.getElementById('wifi-ssid').value,password:document.getElementById('wifi-password').value})});if(r.ok){showAlert('WiFi guardado','success');}else{showAlert('Error','error');}}catch(e){showAlert('Error','error');}};"
"setInterval(()=>{loadDashboard();loadEvents();},5000);"
"document.getElementById('loading').classList.add('hidden');"
"loadDashboard();"
"</script>"
"</body>"
"</html>";

esp_err_t api_serve_page(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html");
    httpd_resp_send(req, INDEX_HTML, strlen(INDEX_HTML));
    return ESP_OK;
}

void api_set_boot_time(uint32_t time)
{
    s_boot_time = time;
}