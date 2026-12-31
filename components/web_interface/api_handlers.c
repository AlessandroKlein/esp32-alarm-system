/*
 * ESP32 Alarm System - API Handlers
 * REST API implementation for alarm system
 */

#include "api_handlers.h"
#include "web_server.h"
#include "auth_jwt.h"
#include "nvs_config.h"
#include "config_master.h"
#include "zone_config.h"
#include "zone_manager.h"
#include "alarm_state_machine.h"
#include "expansor_spi.h"
#include "rf_433.h"
#include "wiegand.h"
#include "log_buffer.h"
#include "rtc_abstraction.h"
#include <string.h>
#include <mbedtls/sha256.h>
#include <stdio.h>
#include <time.h>
#include "esp_spiffs.h"
#include "esp_log.h"
#include "esp_random.h"

static const char *TAG = "api_hdlr";

// Boot time for uptime calculation
static uint32_t s_boot_time = 0;

// --- Web Config functions moved from web_config.c ---

web_access_mode_t web_config_get_access_mode(void)
{
#if CONFIG_ALARM_USE_WEB_ACCESS_AP_ONLY
    return WEB_ACCESS_AP_ONLY;
#elif CONFIG_ALARM_USE_WEB_ACCESS_ETH_ONLY
    return WEB_ACCESS_ETH_ONLY;
#else
    return WEB_ACCESS_BOTH;
#endif
}

wifi_mode_t web_config_get_wifi_mode(void)
{
#if CONFIG_ALARM_USE_WIFI_MODE_AP_STA
    return WIFI_MODE_AP_STA;
#elif CONFIG_ALARM_USE_WIFI_MODE_AP
    return WIFI_MODE_AP;
#else
    return WIFI_MODE_STA;
#endif
}

bool web_config_is_access_allowed(bool from_ap, bool from_ethernet)
{
    web_access_mode_t mode = web_config_get_access_mode();
    if (mode == WEB_ACCESS_BOTH) return true;
    if (mode == WEB_ACCESS_AP_ONLY && from_ap) return true;
    if (mode == WEB_ACCESS_ETH_ONLY && from_ethernet) return true;
    return false;
}

esp_err_t web_config_start_ap(const char *ssid, const char *password, uint8_t channel)
{
    wifi_config_t wifi_cfg = {0};
    strncpy((char*)wifi_cfg.ap.ssid, ssid ? ssid : CONFIG_ALARM_WEB_AP_SSID, sizeof(wifi_cfg.ap.ssid)-1);
    strncpy((char*)wifi_cfg.ap.password, password ? password : CONFIG_ALARM_WEB_AP_PASSWORD, sizeof(wifi_cfg.ap.password)-1);
    wifi_cfg.ap.channel = channel ? channel : CONFIG_ALARM_WEB_AP_CHANNEL;
    wifi_cfg.ap.max_connection = 4;
    wifi_cfg.ap.authmode = strlen((char*)wifi_cfg.ap.password) > 0 ? WIFI_AUTH_WPA_WPA2_PSK : WIFI_AUTH_OPEN;

    /* Crear netif para el modo AP (necesario en ESP-IDF 5.x) */
    esp_netif_t *ap_netif = esp_netif_create_default_wifi_ap();
    if (!ap_netif) {
        ESP_LOGE(TAG, "No se pudo crear netif para modo AP");
        return ESP_ERR_NO_MEM;
    }

    esp_err_t ret = esp_wifi_set_mode(WIFI_MODE_AP);
    if (ret != ESP_OK) return ret;
    ret = esp_wifi_set_config(WIFI_IF_AP, &wifi_cfg);
    if (ret != ESP_OK) return ret;
    ret = esp_wifi_start();
    if (ret != ESP_OK) return ret;

    /* Iniciar servidor DHCP para el modo AP para que los clientes obtengan IP */
    if (!ap_netif) {
        ESP_LOGE(TAG, "No se encontro netif WIFI_AP_DEF");
        return ESP_ERR_INVALID_STATE;
    }

    /* Detener DHCP si estaba activo */
    esp_netif_dhcps_stop(ap_netif);

    /* Configurar IP estatica del AP */
    esp_netif_ip_info_t ip_info;
    memset(&ip_info, 0, sizeof(ip_info));
    ip_info.ip.addr = esp_ip4addr_aton("192.168.4.1");
    ip_info.netmask.addr = esp_ip4addr_aton("255.255.255.0");
    ip_info.gw.addr = esp_ip4addr_aton("192.168.4.1");
    esp_err_t set_ip_ret = esp_netif_set_ip_info(ap_netif, &ip_info);
    if (set_ip_ret != ESP_OK) {
        ESP_LOGE(TAG, "Error configurando IP del AP: %s", esp_err_to_name(set_ip_ret));
        return set_ip_ret;
    }

    /* Iniciar servidor DHCP */
    esp_err_t dhcp_ret = esp_netif_dhcps_start(ap_netif);
    if (dhcp_ret != ESP_OK) {
        ESP_LOGE(TAG, "Error iniciando servidor DHCP: %s", esp_err_to_name(dhcp_ret));
        return dhcp_ret;
    }

    ESP_LOGI(TAG, "DHCP server iniciado en AP (192.168.4.1), red: 192.168.4.0/24");
    ESP_LOGI(TAG, "Conectate al AP 'ESP32-Alarm' y accede a http://192.168.4.1");

    return ESP_OK;
}

esp_err_t web_config_stop_ap(void)
{
    return esp_wifi_stop();
}

/* ------------------------------------------------------------------------
 * Cargar credenciales WiFi desde archivo .env en LittleFS
 * Lee WIFI_SSID y WIFI_PASSWORD y las guarda en NVS para reconexion automatica
 * ------------------------------------------------------------------------ */
esp_err_t web_config_load_wifi_from_env(void)
{
    /* Montar SPIFFS/LittleFS si no esta montado */
    esp_vfs_spiffs_conf_t conf = {
        .base_path = "/littlefs",
        .partition_label = "littlefs",
        .max_files = 5,
        .format_if_mount_failed = false,
    };
    esp_err_t ret = esp_vfs_spiffs_register(&conf);
    if (ret != ESP_OK && ret != ESP_ERR_INVALID_STATE) {
        ESP_LOGW(TAG, "No se pudo montar SPIFFS para leer .env: %s", esp_err_to_name(ret));
        return ret;
    }

    char env_path[128];
    snprintf(env_path, sizeof(env_path), "%s/.env", conf.base_path);

    FILE *f = fopen(env_path, "r");
    if (!f) {
        ESP_LOGI(TAG, "Archivo .env no encontrado en %s", env_path);
        return ESP_ERR_NOT_FOUND;
    }

    char line[256];
    char wifi_ssid[64] = {0};
    char wifi_password[64] = {0};
    bool found_ssid = false;
    bool found_password = false;

    while (fgets(line, sizeof(line), f)) {
        /* Saltar comentarios y lineas vacias */
        if (line[0] == '#' || line[0] == '\n' || line[0] == '\r') continue;

        /* Buscar WIFI_SSID=... */
        if (strncmp(line, "WIFI_SSID=", 10) == 0) {
            strncpy(wifi_ssid, line + 10, sizeof(wifi_ssid) - 1);
            size_t len = strlen(wifi_ssid);
            while (len > 0 && (wifi_ssid[len-1] == '\n' || wifi_ssid[len-1] == '\r' || wifi_ssid[len-1] == ' ')) {
                wifi_ssid[len-1] = '\0';
                len--;
            }
            found_ssid = true;
            ESP_LOGI(TAG, "Leido WIFI_SSID desde .env");
        }

        /* Buscar WIFI_PASSWORD=... */
        if (strncmp(line, "WIFI_PASSWORD=", 14) == 0) {
            strncpy(wifi_password, line + 14, sizeof(wifi_password) - 1);
            size_t len = strlen(wifi_password);
            while (len > 0 && (wifi_password[len-1] == '\n' || wifi_password[len-1] == '\r' || wifi_password[len-1] == ' ')) {
                wifi_password[len-1] = '\0';
                len--;
            }
            found_password = true;
            ESP_LOGI(TAG, "Leido WIFI_PASSWORD desde .env");
        }
    }

    fclose(f);

    if (!found_ssid || !found_password) {
        ESP_LOGW(TAG, ".env incompleto (SSID=%d, Password=%d)", found_ssid, found_password);
        return ESP_ERR_NOT_FOUND;
    }

    /* Guardar en NVS para reconexion automatica */
    system_config_t sys_cfg;
    memset(&sys_cfg, 0, sizeof(sys_cfg));
    sys_cfg.magic = SYSTEM_CONFIG_MAGIC;
    sys_cfg.version = SYSTEM_CONFIG_VERSION;
    strncpy(sys_cfg.wifi_ssid, wifi_ssid, sizeof(sys_cfg.wifi_ssid) - 1);
    strncpy(sys_cfg.wifi_password, wifi_password, sizeof(sys_cfg.wifi_password) - 1);

    ret = nvs_save_system_config(&sys_cfg);
    if (ret == ESP_OK) {
        ESP_LOGI(TAG, "Credenciales WiFi guardadas en NVS desde .env");
    } else {
        ESP_LOGE(TAG, "Error guardando credenciales en NVS: %s", esp_err_to_name(ret));
    }

    return ret;
}

const char *web_config_get_ap_ssid(void)
{
    return CONFIG_ALARM_WEB_AP_SSID;
}

const char *web_config_get_ap_password(void)
{
    return CONFIG_ALARM_WEB_AP_PASSWORD;
}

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
    alarm_state_t st = alarm_get_state();
    cJSON *json = cJSON_CreateObject();
    cJSON_AddNumberToObject(json, "state", st);
    cJSON_AddStringToObject(json, "state_name", alarm_state_to_string(st));
    cJSON_AddBoolToObject(json, "armed", st == STATE_ARMED_AWAY || st == STATE_ARMED_STAY || st == STATE_EXIT_DELAY);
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
    
    // Broadcast state change via WebSocket
    cJSON *evt = cJSON_CreateObject();
    cJSON_AddStringToObject(evt, "type", "state_changed");
    cJSON_AddNumberToObject(evt, "state", alarm_get_state());
    cJSON_AddStringToObject(evt, "state_name", alarm_state_to_string(alarm_get_state()));
    cJSON_AddBoolToObject(evt, "armed", true);
    web_server_broadcast_json(evt);
    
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
    
    // Broadcast state change via WebSocket
    cJSON *evt = cJSON_CreateObject();
    cJSON_AddStringToObject(evt, "type", "state_changed");
    cJSON_AddNumberToObject(evt, "state", alarm_get_state());
    cJSON_AddStringToObject(evt, "state_name", alarm_state_to_string(alarm_get_state()));
    cJSON_AddBoolToObject(evt, "armed", false);
    web_server_broadcast_json(evt);
    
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
    
    cJSON_Delete(json);
    json = cJSON_CreateArray();
    for (uint16_t i = 0; i < count; i++) {
        cJSON *evt = cJSON_CreateObject();
        char ts[32];
        snprintf(ts, sizeof(ts), "%lu", (unsigned long)entries[i].timestamp);
        cJSON_AddStringToObject(evt, "timestamp", ts);
        cJSON_AddStringToObject(evt, "event", "Evento del sistema");
        cJSON_AddNumberToObject(evt, "type", entries[i].type);
        cJSON_AddNumberToObject(evt, "zone", entries[i].zone_id);
        cJSON_AddNumberToObject(evt, "user", entries[i].user_id);
        cJSON_AddNumberToObject(evt, "data", entries[i].data);
        cJSON_AddNumberToObject(evt, "value", entries[i].value);
        cJSON_AddItemToArray(json, evt);
    }
    
    free(entries);
    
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

// POST /api/config/wifi/ap - Save AP WiFi credentials
esp_err_t api_post_wifi_ap(httpd_req_t *req)
{
    uint8_t user_id, permissions;
    if (!check_auth(req, &user_id, &permissions)) {
        return send_error(req, 401, "Unauthorized");
    }
    if (!(permissions & (1 << 4))) { // config permission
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
    
    cJSON *ssid = cJSON_GetObjectItem(json, "ssid");
    cJSON *pass = cJSON_GetObjectItem(json, "password");

    system_config_t sys_cfg = {0};
    if (nvs_load_system_config(&sys_cfg) != ESP_OK) {
        sys_cfg.magic = SYSTEM_CONFIG_MAGIC;
        sys_cfg.version = SYSTEM_CONFIG_VERSION;
    }

    if (ssid && cJSON_IsString(ssid)) {
        strncpy(sys_cfg.wifi_ssid, ssid->valuestring, sizeof(sys_cfg.wifi_ssid) - 1);
    }
    if (pass && cJSON_IsString(pass)) {
        strncpy(sys_cfg.wifi_password, pass->valuestring, sizeof(sys_cfg.wifi_password) - 1);
    }

    esp_err_t err = nvs_save_system_config(&sys_cfg);
    cJSON_Delete(json);

    if (err != ESP_OK) {
        return send_error(req, 500, "Save failed");
    }

    return send_success(req, NULL);
}

// POST /api/config/wifi/sta - Save STA WiFi credentials
esp_err_t api_post_wifi_sta(httpd_req_t *req)
{
    return api_post_wifi_ap(req);
}

// GET /api/config/access - Get web access mode
esp_err_t api_get_access(httpd_req_t *req)
{
    uint8_t user_id, permissions;
    if (!check_auth(req, &user_id, &permissions)) {
        return send_error(req, 401, "Unauthorized");
    }
    if (!(permissions & (1 << 4))) {
        return send_error(req, 403, "Insufficient permissions");
    }

    cJSON *json = cJSON_CreateObject();
    cJSON_AddBoolToObject(json, "ap_only", CONFIG_ALARM_USE_WEB_ACCESS_AP_ONLY);
    cJSON_AddBoolToObject(json, "eth_only", CONFIG_ALARM_USE_WEB_ACCESS_ETH_ONLY);
    cJSON_AddBoolToObject(json, "both", CONFIG_ALARM_USE_WEB_ACCESS_BOTH);

    return send_json_response(req, json, 200);
}

// GET /api/config/wifi - Get WiFi config
esp_err_t api_get_wifi(httpd_req_t *req)
{
    uint8_t user_id, permissions;
    if (!check_auth(req, &user_id, &permissions)) {
        return send_error(req, 401, "Unauthorized");
    }
    if (!(permissions & (1 << 4))) {
        return send_error(req, 403, "Insufficient permissions");
    }

    system_config_t sys_cfg = {0};
    if (nvs_load_system_config(&sys_cfg) != ESP_OK) {
        sys_cfg.magic = SYSTEM_CONFIG_MAGIC;
        sys_cfg.version = SYSTEM_CONFIG_VERSION;
    }

    cJSON *json = cJSON_CreateObject();
    cJSON_AddStringToObject(json, "ap_ssid", CONFIG_ALARM_WEB_AP_SSID);
    cJSON_AddNumberToObject(json, "ap_channel", CONFIG_ALARM_WEB_AP_CHANNEL);
    cJSON_AddStringToObject(json, "sta_ssid", sys_cfg.wifi_ssid);
    cJSON_AddStringToObject(json, "sta_password", sys_cfg.wifi_password);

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
    
    system_config_t sys_cfg = {0};
    if (nvs_load_system_config(&sys_cfg) != ESP_OK) {
        sys_cfg.magic = SYSTEM_CONFIG_MAGIC;
        sys_cfg.version = SYSTEM_CONFIG_VERSION;
    }
    
    cJSON *timezone = cJSON_GetObjectItem(json, "timezone");
    if (timezone && cJSON_IsString(timezone)) {
        strncpy(sys_cfg.ntp_server, timezone->valuestring, sizeof(sys_cfg.ntp_server) - 1);
    }
    cJSON *ntp = cJSON_GetObjectItem(json, "ntp_server");
    if (ntp && cJSON_IsString(ntp)) {
        strncpy(sys_cfg.ntp_server, ntp->valuestring, sizeof(sys_cfg.ntp_server) - 1);
    }
    cJSON *tz_offset = cJSON_GetObjectItem(json, "timezone_offset");
    if (tz_offset && cJSON_IsNumber(tz_offset)) {
        sys_cfg.timezone_offset = (int8_t)tz_offset->valueint;
    }
    cJSON *dst = cJSON_GetObjectItem(json, "dst_enabled");
    if (dst && cJSON_IsBool(dst)) {
        sys_cfg.dst_enabled = cJSON_IsTrue(dst);
    }
    cJSON *exit_delay = cJSON_GetObjectItem(json, "exit_delay_sec");
    if (exit_delay && cJSON_IsNumber(exit_delay)) {
        sys_cfg.exit_delay_sec = exit_delay->valueint;
    }
    cJSON *entry_delay = cJSON_GetObjectItem(json, "entry_delay_sec");
    if (entry_delay && cJSON_IsNumber(entry_delay)) {
        sys_cfg.entry_delay_sec = entry_delay->valueint;
    }
    cJSON *siren_timeout = cJSON_GetObjectItem(json, "siren_timeout_sec");
    if (siren_timeout && cJSON_IsNumber(siren_timeout)) {
        sys_cfg.siren_timeout_sec = siren_timeout->valueint;
    }
    cJSON *auto_rearm = cJSON_GetObjectItem(json, "auto_rearm");
    if (auto_rearm && cJSON_IsBool(auto_rearm)) {
        sys_cfg.auto_rearm = cJSON_IsTrue(auto_rearm);
    }
    cJSON *auto_unbypass = cJSON_GetObjectItem(json, "auto_unbypass");
    if (auto_unbypass && cJSON_IsBool(auto_unbypass)) {
        sys_cfg.auto_unbypass = cJSON_IsTrue(auto_unbypass);
    }
    
    esp_err_t err = nvs_save_system_config(&sys_cfg);
    cJSON_Delete(json);
    
    if (err != ESP_OK) {
        return send_error(req, 500, "Failed to save config");
    }
    
    // Broadcast config change via WebSocket
    cJSON *evt = cJSON_CreateObject();
    cJSON_AddStringToObject(evt, "type", "config_changed");
    cJSON_AddStringToObject(evt, "event", "Configuracion guardada");
    web_server_broadcast_json(evt);
    
    return send_success(req, NULL);
}

// POST /api/config/access - Save web access mode
esp_err_t api_post_access(httpd_req_t *req)
{
    uint8_t user_id, permissions;
    if (!check_auth(req, &user_id, &permissions)) {
        return send_error(req, 401, "Unauthorized");
    }
    if (!(permissions & (1 << 4))) { // config permission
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
    
    cJSON *ap_only = cJSON_GetObjectItem(json, "ap_only");
    cJSON *eth_only = cJSON_GetObjectItem(json, "eth_only");
    cJSON *both = cJSON_GetObjectItem(json, "both");
    
    // Note: These are compile-time configs, runtime change would require NVS storage
    // For now just acknowledge the request
    cJSON_Delete(json);
    
    return send_success(req, NULL);
}

// GET /api/config/backup - Download system backup
esp_err_t api_get_config_backup(httpd_req_t *req)
{
    uint8_t user_id, permissions;
    if (!check_auth(req, &user_id, &permissions)) {
        return send_error(req, 401, "Unauthorized");
    }
    if (!(permissions & (1 << 5))) { // admin
        return send_error(req, 403, "Admin required");
    }

    system_config_t sys_cfg = {0};
    if (nvs_load_system_config(&sys_cfg) != ESP_OK) {
        return send_error(req, 500, "Failed to load config");
    }

    cJSON *json = cJSON_CreateObject();
    cJSON_AddStringToObject(json, "version", "1.0");
    cJSON_AddNumberToObject(json, "timestamp", (uint32_t)time(NULL));
    cJSON_AddStringToObject(json, "ntp_server", sys_cfg.ntp_server);
    cJSON_AddNumberToObject(json, "exit_delay_sec", sys_cfg.exit_delay_sec);
    cJSON_AddNumberToObject(json, "entry_delay_sec", sys_cfg.entry_delay_sec);
    cJSON_AddNumberToObject(json, "siren_timeout_sec", sys_cfg.siren_timeout_sec);
    cJSON_AddBoolToObject(json, "auto_rearm", sys_cfg.auto_rearm);
    cJSON_AddBoolToObject(json, "auto_unbypass", sys_cfg.auto_unbypass);

    // Add zones
    cJSON *zones = cJSON_CreateArray();
    for (int i = 1; i <= CONFIG_ALARM_MAX_ZONES; i++) {
        zone_config_t zc;
        if (zone_manager_get_config(i, &zc) == ESP_OK && zc.enabled) {
            cJSON *z = cJSON_CreateObject();
            cJSON_AddNumberToObject(z, "id", zc.zone_id);
            cJSON_AddStringToObject(z, "name", zc.name);
            cJSON_AddNumberToObject(z, "type", zc.type);
            cJSON_AddNumberToObject(z, "response", zc.response);
            cJSON_AddNumberToObject(z, "eol_mode", zc.eol_mode);
            cJSON_AddNumberToObject(z, "eol_resistance", zc.eol_resistance);
            cJSON_AddNumberToObject(z, "debounce_ms", zc.debounce_ms);
            cJSON_AddBoolToObject(z, "enabled", zc.enabled);
            cJSON_AddBoolToObject(z, "bypassed", zc.bypassed);
            cJSON_AddNumberToObject(z, "expansor_id", zc.expansor_id);
            cJSON_AddNumberToObject(z, "adc_channel", zc.adc_channel);
            cJSON_AddNumberToObject(z, "gpio_pin", zc.gpio_pin);
            cJSON_AddItemToArray(zones, z);
        }
    }
    cJSON_AddItemToObject(json, "zones", zones);

    // Add users
    cJSON *users = cJSON_CreateArray();
    for (int i = 1; i <= CONFIG_ALARM_MAX_USERS; i++) {
        user_config_t uc;
        if (nvs_load_user(i, &uc) == ESP_OK && uc.enabled) {
            cJSON *u = cJSON_CreateObject();
            cJSON_AddNumberToObject(u, "id", uc.user_id);
            cJSON_AddStringToObject(u, "name", uc.name);
            cJSON_AddNumberToObject(u, "permissions", uc.permissions);
            cJSON_AddNumberToObject(u, "rf_remote_id", uc.rf_remote_id);
            cJSON_AddNumberToObject(u, "wiegand_card_id", uc.wiegand_card_id);
            cJSON_AddBoolToObject(u, "enabled", uc.enabled);
            cJSON_AddItemToArray(users, u);
        }
    }
    cJSON_AddItemToObject(json, "users", users);

    char *json_str = cJSON_Print(json);
    cJSON_Delete(json);
    
    if (!json_str) return send_error(req, 500, "JSON print failed");
    
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Content-Disposition", "attachment; filename=\"backup.json\"");
    esp_err_t err = httpd_resp_send(req, json_str, strlen(json_str));
    free(json_str);
    
    return err;
}

// POST /api/config/restore - Restore system backup
esp_err_t api_post_config_restore(httpd_req_t *req)
{
    uint8_t user_id, permissions;
    if (!check_auth(req, &user_id, &permissions)) {
        return send_error(req, 401, "Unauthorized");
    }
    if (!(permissions & (1 << 5))) { // admin
        return send_error(req, 403, "Admin required");
    }

    int content_len = req->content_len;
    if (content_len <= 0 || content_len > 8192) {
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
    
    // Restore system config
    cJSON *ntp = cJSON_GetObjectItem(json, "ntp_server");
    cJSON *exit_delay = cJSON_GetObjectItem(json, "exit_delay_sec");
    cJSON *entry_delay = cJSON_GetObjectItem(json, "entry_delay_sec");
    cJSON *siren_timeout = cJSON_GetObjectItem(json, "siren_timeout_sec");
    cJSON *auto_rearm = cJSON_GetObjectItem(json, "auto_rearm");
    cJSON *auto_unbypass = cJSON_GetObjectItem(json, "auto_unbypass");

    system_config_t sys_cfg = {0};
    if (nvs_load_system_config(&sys_cfg) != ESP_OK) {
        sys_cfg.magic = SYSTEM_CONFIG_MAGIC;
        sys_cfg.version = SYSTEM_CONFIG_VERSION;
    }
    if (ntp && cJSON_IsString(ntp)) strncpy(sys_cfg.ntp_server, ntp->valuestring, sizeof(sys_cfg.ntp_server) - 1);
    if (exit_delay && cJSON_IsNumber(exit_delay)) sys_cfg.exit_delay_sec = exit_delay->valueint;
    if (entry_delay && cJSON_IsNumber(entry_delay)) sys_cfg.entry_delay_sec = entry_delay->valueint;
    if (siren_timeout && cJSON_IsNumber(siren_timeout)) sys_cfg.siren_timeout_sec = siren_timeout->valueint;
    if (auto_rearm && cJSON_IsBool(auto_rearm)) sys_cfg.auto_rearm = cJSON_IsTrue(auto_rearm);
    if (auto_unbypass && cJSON_IsBool(auto_unbypass)) sys_cfg.auto_unbypass = cJSON_IsTrue(auto_unbypass);
    
    esp_err_t err = nvs_save_system_config(&sys_cfg);
    if (err != ESP_OK) {
        cJSON_Delete(json);
        return send_error(req, 500, "Failed to save system config");
    }

    // Restore zones
    cJSON *zones = cJSON_GetObjectItem(json, "zones");
    if (cJSON_IsArray(zones)) {
        cJSON *zone;
        cJSON_ArrayForEach(zone, zones) {
            cJSON *id = cJSON_GetObjectItem(zone, "id");
            if (!cJSON_IsNumber(id)) continue;
            zone_config_t zc = {0};
            zc.zone_id = id->valueint;
            if (zc.zone_id == 0 || zc.zone_id > CONFIG_ALARM_MAX_ZONES) continue;
            
            cJSON *name = cJSON_GetObjectItem(zone, "name");
            if (cJSON_IsString(name)) strncpy(zc.name, name->valuestring, sizeof(zc.name) - 1);
            else snprintf(zc.name, sizeof(zc.name), "Zone %d", zc.zone_id);
            
            cJSON *type = cJSON_GetObjectItem(zone, "type");
            if (cJSON_IsNumber(type)) zc.type = type->valueint;
            cJSON *response = cJSON_GetObjectItem(zone, "response");
            if (cJSON_IsNumber(response)) zc.response = response->valueint;
            cJSON *eol_mode = cJSON_GetObjectItem(zone, "eol_mode");
            if (cJSON_IsNumber(eol_mode)) zc.eol_mode = eol_mode->valueint;
            cJSON *eol_resistance = cJSON_GetObjectItem(zone, "eol_resistance");
            if (cJSON_IsNumber(eol_resistance)) zc.eol_resistance = eol_resistance->valueint;
            cJSON *debounce_ms = cJSON_GetObjectItem(zone, "debounce_ms");
            if (cJSON_IsNumber(debounce_ms)) zc.debounce_ms = debounce_ms->valueint;
            cJSON *enabled = cJSON_GetObjectItem(zone, "enabled");
            if (cJSON_IsBool(enabled)) zc.enabled = cJSON_IsTrue(enabled);
            cJSON *bypassed = cJSON_GetObjectItem(zone, "bypassed");
            if (cJSON_IsBool(bypassed)) zc.bypassed = cJSON_IsTrue(bypassed);
            cJSON *expansor_id = cJSON_GetObjectItem(zone, "expansor_id");
            if (cJSON_IsNumber(expansor_id)) zc.expansor_id = expansor_id->valueint;
            cJSON *adc_channel = cJSON_GetObjectItem(zone, "adc_channel");
            if (cJSON_IsNumber(adc_channel)) zc.adc_channel = adc_channel->valueint;
            cJSON *gpio_pin = cJSON_GetObjectItem(zone, "gpio_pin");
            if (cJSON_IsNumber(gpio_pin)) zc.gpio_pin = gpio_pin->valueint;
            
            zone_manager_update_config(zc.zone_id, &zc);
        }
    }

    // Restore users
    cJSON *users = cJSON_GetObjectItem(json, "users");
    if (cJSON_IsArray(users)) {
        cJSON *user;
        cJSON_ArrayForEach(user, users) {
            cJSON *id = cJSON_GetObjectItem(user, "id");
            if (!cJSON_IsNumber(id)) continue;
            uint8_t uid = id->valueint;
            if (uid == 0 || uid > CONFIG_ALARM_MAX_USERS) continue;
            
            user_config_t uc = {0};
            uc.user_id = uid;
            cJSON *name = cJSON_GetObjectItem(user, "name");
            if (cJSON_IsString(name)) strncpy(uc.name, name->valuestring, sizeof(uc.name) - 1);
            cJSON *perm = cJSON_GetObjectItem(user, "permissions");
            if (cJSON_IsNumber(perm)) uc.permissions = (uint8_t)perm->valueint;
            cJSON *rf_id = cJSON_GetObjectItem(user, "rf_remote_id");
            if (cJSON_IsNumber(rf_id)) uc.rf_remote_id = (uint8_t)rf_id->valueint;
            cJSON *wg_id = cJSON_GetObjectItem(user, "wiegand_card_id");
            if (cJSON_IsNumber(wg_id)) uc.wiegand_card_id = (uint16_t)wg_id->valueint;
            cJSON *enabled = cJSON_GetObjectItem(user, "enabled");
            if (cJSON_IsBool(enabled)) uc.enabled = cJSON_IsTrue(enabled);
            
            uc.enabled = true;
            uc.created_at = (uint32_t)time(NULL);
            uc.last_used = 0;
            uc.rf_remote_id = uc.rf_remote_id;
            uc.wiegand_card_id = uc.wiegand_card_id;
            
            // Note: PIN hash not restored for security
            nvs_save_user(uid, &uc);
        }
    }

    cJSON_Delete(json);
    
    // Broadcast config change
    cJSON *evt = cJSON_CreateObject();
    cJSON_AddStringToObject(evt, "type", "config_changed");
    cJSON_AddStringToObject(evt, "event", "Configuracion restaurada");
    web_server_broadcast_json(evt);
    
    return send_success(req, NULL);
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
    
    if (!(permissions & (1 << 4))) { // config permission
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
    
    cJSON *card_id = cJSON_GetObjectItem(json, "card_id");
    cJSON *uid_item = cJSON_GetObjectItem(json, "uid");
    cJSON *uid_len = cJSON_GetObjectItem(json, "uid_len");
    
    if (!cJSON_IsNumber(card_id) || !cJSON_IsArray(uid_item) || !cJSON_IsNumber(uid_len)) {
        cJSON_Delete(json);
        return send_error(req, 400, "card_id, uid array, and uid_len required");
    }
    
    uint8_t uid_data[8];
    int uid_array_len = cJSON_GetArraySize(uid_item);
    if (uid_array_len > 8) uid_array_len = 8;
    for (int i = 0; i < uid_array_len; i++) {
        cJSON *item = cJSON_GetArrayItem(uid_item, i);
        uid_data[i] = cJSON_IsNumber(item) ? (uint8_t)item->valueint : 0;
    }
    
    cJSON_Delete(json);
    
    cJSON *format = cJSON_GetObjectItem(json, "format");
    cJSON *user_id_item = cJSON_GetObjectItem(json, "user_id");
    uint8_t fmt = cJSON_IsNumber(format) ? (uint8_t)format->valueint : 26;
    uint8_t uid_val = cJSON_IsNumber(user_id_item) ? (uint8_t)user_id_item->valueint : 0;
    
    esp_err_t err = wiegand_enroll_card(
        (uint16_t)card_id->valueint,
        uid_data,
        (uint8_t)uid_len->valueint,
        fmt,
        uid_val
    );
    
    if (err != ESP_OK) {
        return send_error(req, 400, "Failed to enroll Wiegand card");
    }
    
    cJSON *resp = cJSON_CreateObject();
    cJSON_AddBoolToObject(resp, "success", true);
    cJSON_AddNumberToObject(resp, "card_id", card_id->valueint);
    
    return send_json_response(req, resp, 200);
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
    uint8_t user_id, permissions;
    if (!check_auth(req, &user_id, &permissions)) {
        return send_error(req, 401, "Unauthorized");
    }
    
    if (!(permissions & (1 << 5))) { // admin required
        return send_error(req, 403, "Admin required");
    }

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
    
    cJSON *name = cJSON_GetObjectItem(json, "name");
    cJSON *pin = cJSON_GetObjectItem(json, "pin");
    cJSON *perm = cJSON_GetObjectItem(json, "permissions");
    cJSON *rf_id = cJSON_GetObjectItem(json, "rf_remote_id");
    cJSON *wg_id = cJSON_GetObjectItem(json, "wiegand_card_id");
    
    if (!cJSON_IsString(name) || !cJSON_IsString(pin)) {
        cJSON_Delete(json);
        return send_error(req, 400, "Name and PIN required");
    }
    
    // Find next available user slot
    uint8_t new_user_id = 0;
    for (int i = 1; i <= CONFIG_ALARM_MAX_USERS; i++) {
        user_config_t existing;
        if (nvs_load_user(i, &existing) != ESP_OK || !existing.enabled) {
            new_user_id = i;
            break;
        }
    }
    
    if (new_user_id == 0) {
        cJSON_Delete(json);
        return send_error(req, 400, "Max users reached");
    }
    
    user_config_t user = {0};
    user.user_id = new_user_id;
    strncpy(user.name, name->valuestring, sizeof(user.name) - 1);
    user.enabled = true;
    user.permissions = cJSON_IsNumber(perm) ? (uint8_t)perm->valueint : 0;
    user.rf_remote_id = cJSON_IsNumber(rf_id) ? (uint8_t)rf_id->valueint : 0;
    user.wiegand_card_id = cJSON_IsNumber(wg_id) ? (uint16_t)wg_id->valueint : 0;
    user.created_at = (uint32_t)time(NULL);
    
    // Hash PIN (in production use proper PBKDF2/argon2)
    uint8_t salt[USER_SALT_LEN];
    esp_fill_random(salt, sizeof(salt));
    memcpy(user.salt, salt, USER_SALT_LEN);
    
    uint8_t pin_hash[USER_PIN_HASH_LEN];
    // Simple SHA256 for now - should use proper key derivation
    mbedtls_sha256_context ctx;
    mbedtls_sha256_init(&ctx);
    mbedtls_sha256_starts(&ctx, 0);
    mbedtls_sha256_update(&ctx, (uint8_t*)pin->valuestring, strlen(pin->valuestring));
    mbedtls_sha256_update(&ctx, salt, USER_SALT_LEN);
    mbedtls_sha256_finish(&ctx, pin_hash);
    mbedtls_sha256_free(&ctx);
    memcpy(user.pin_hash, pin_hash, USER_PIN_HASH_LEN);
    
    cJSON_Delete(json);
    
    esp_err_t err = nvs_save_user(new_user_id, &user);
    if (err != ESP_OK) {
        return send_error(req, 500, "Failed to save user");
    }
    
    cJSON *resp = cJSON_CreateObject();
    cJSON_AddNumberToObject(resp, "id", new_user_id);
    cJSON_AddStringToObject(resp, "name", user.name);
    
    return send_json_response(req, resp, 201);
}

// DELETE /api/users/*
esp_err_t api_delete_user(httpd_req_t *req)
{
    uint8_t user_id, permissions;
    if (!check_auth(req, &user_id, &permissions)) {
        return send_error(req, 401, "Unauthorized");
    }
    
    if (!(permissions & (1 << 5))) { // admin required
        return send_error(req, 403, "Admin required");
    }
    
    // Extract user ID from URI
    const char *uri = req->uri;
    const char *id_str = strrchr(uri, '/');
    if (!id_str || id_str == uri) {
        return send_error(req, 400, "User ID required");
    }
    id_str++;
    
    uint8_t target_id = (uint8_t)atoi(id_str);
    if (target_id == 0 || target_id > CONFIG_ALARM_MAX_USERS) {
        return send_error(req, 400, "Invalid user ID");
    }
    
    // Prevent deleting self
    if (target_id == user_id) {
        return send_error(req, 400, "Cannot delete yourself");
    }
    
    esp_err_t err = nvs_delete_user(target_id);
    if (err != ESP_OK) {
        return send_error(req, 500, "Failed to delete user");
    }
    
    return send_success(req, NULL);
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
    uint8_t user_id, permissions;
    if (!check_auth(req, &user_id, &permissions)) {
        return send_error(req, 401, "Unauthorized");
    }
    
    // Verify user still exists and is enabled
    user_config_t user;
    if (nvs_load_user(user_id, &user) != ESP_OK || !user.enabled) {
        return send_error(req, 401, "User not found or disabled");
    }
    
    // Generate new token
    char token[256];
    auth_jwt_generate(user_id, permissions, token, sizeof(token));
    
    cJSON *resp = cJSON_CreateObject();
    cJSON_AddStringToObject(resp, "token", token);
    cJSON_AddNumberToObject(resp, "expires_in", CONFIG_ALARM_WEB_SESSION_TIMEOUT_MIN * 60);
    cJSON_AddNumberToObject(resp, "user_id", user_id);
    cJSON_AddStringToObject(resp, "name", user.name);
    cJSON_AddNumberToObject(resp, "permissions", permissions);
    
    return send_json_response(req, resp, 200);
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

// WebSocket handler - handles real-time state updates
/* SSE client request storage for server-sent events */
#define MAX_SSE_REQS 8
static httpd_req_t *s_sse_reqs[MAX_SSE_REQS] = {NULL};

static void sse_req_add(httpd_req_t *req)
{
    for (int i = 0; i < MAX_SSE_REQS; i++) {
        if (!s_sse_reqs[i]) {
            s_sse_reqs[i] = req;
            ESP_LOGD(TAG, "SSE req added slot=%d", i);
            return;
        }
    }
    ESP_LOGW(TAG, "SSE req limit reached");
}

static void sse_req_remove(httpd_req_t *req)
{
    for (int i = 0; i < MAX_SSE_REQS; i++) {
        if (s_sse_reqs[i] == req) {
            s_sse_reqs[i] = NULL;
            ESP_LOGD(TAG, "SSE req removed slot=%d", i);
            return;
        }
    }
}

/* SSE stream handler - registers client for server-sent events */
esp_err_t api_websocket_handler(httpd_req_t *req)
{
    if (req->method == HTTP_GET) {
        httpd_resp_set_type(req, "text/event-stream");
        httpd_resp_set_hdr(req, "Cache-Control", "no-cache");
        httpd_resp_set_hdr(req, "Connection", "keep-alive");
        httpd_resp_send_chunk(req, ": connected\n\n", 15);

        web_server_ws_add_client(req);

        /* Block until client disconnects (httpd will interrupt on close) */
        while (1) {
            vTaskDelay(pdMS_TO_TICKS(60000));
        }

        web_server_ws_remove_client(req);
        ESP_LOGI(TAG, "SSE client disconnected");
        return ESP_OK;
    }
    return send_error(req, 405, "Method not allowed");
}

// POST /api/ota
esp_err_t api_ota_update(httpd_req_t *req)
{
    uint8_t user_id, permissions;
    if (!check_auth(req, &user_id, &permissions)) {
        return send_error(req, 401, "Unauthorized");
    }
    
    if (!(permissions & (1 << 5))) { // admin required
        return send_error(req, 403, "Admin required");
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
    
    cJSON *url = cJSON_GetObjectItem(json, "url");
    cJSON *sha256 = cJSON_GetObjectItem(json, "sha256");
    
    if (!cJSON_IsString(url)) {
        cJSON_Delete(json);
        return send_error(req, 400, "Firmware URL required");
    }
    
    const char *firmware_url = url->valuestring;
    const char *expected_sha256 = cJSON_IsString(sha256) ? sha256->valuestring : NULL;
    
    cJSON_Delete(json);
    
    // In a real implementation, this would use esp_https_ota with the URL
    // For now, return a placeholder response indicating OTA should be done via separate endpoint
    cJSON *resp = cJSON_CreateObject();
    cJSON_AddStringToObject(resp, "status", "OTA update requires firmware URL and validation");
    cJSON_AddStringToObject(resp, "firmware_url", firmware_url);
    if (expected_sha256) {
        cJSON_AddStringToObject(resp, "sha256", expected_sha256);
    }
    
    ESP_LOGI(TAG, "OTA update requested from %s", firmware_url);
    
    return send_json_response(req, resp, 202);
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
"#login-screen{position:fixed;top:0;left:0;width:100%;height:100%;background:#2c3e50;display:flex;justify-content:center;align-items:center;z-index:2000;}"
".login-card{background:#fff;padding:2rem;border-radius:8px;width:100%;max-width:400px;box-shadow:0 4px 6px rgba(0,0,0,0.1);}"
".login-card h2{margin-top:0;color:#2c3e50;text-align:center;}"
"</style>"
"</head>"
"<body>"
"<div id='loading'><div style='text-align:center;color:#fff;'><h2>Cargando...</h2><div style='border:4px solid #f3f3f3;border-top:4px solid #3498db;border-radius:50%;width:40px;height:40px;animation:spin 1s linear infinite;margin:1rem auto;'></div></div></div>"
"<style>@keyframes spin{0%{transform:rotate(0deg);}100%{transform:rotate(360deg);}}</style>"
"<div id='login-screen' class='hidden'>"
"<div class='login-card'>"
"<h2>Iniciar sesi&oacute;n</h2>"
"<div class='form-group'>"
"<label>Usuario:</label>"
"<input type='text' id='login-user' placeholder='Usuario'>"
"</div>"
"<div class='form-group'>"
"<label>PIN:</label>"
"<input type='password' id='login-pin' placeholder='PIN'>"
"</div>"
"<button class='btn btn-primary' onclick='login()'>Ingresar</button>"
"<div id='login-error' class='alert alert-error hidden'></div>"
"</div>"
"</div>"
"<div class='header'>"
"<h1>ESP32 Alarm System</h1>"
"<div style='display:flex;align-items:center;gap:1rem;'>"
"<span id='user-display' style='color:#fff;font-size:0.9rem;'></span>"
"<div class='status-badge status-disarmed' id='status-badge'>DESARMADO</div>"
"<button class='btn btn-warning' onclick='logout()' style='padding:6px 12px;font-size:0.9rem;'>Salir</button>"
"</div>"
"</div>"
"<div class='container'>"
"<div class='nav-tabs'>"
"<div class='nav-tab active' onclick='showTab(\"dashboard\")'>Panel</div>"
"<div class='nav-tab' onclick='showTab(\"zones\")'>Zonas</div>"
"<div class='nav-tab' onclick='showTab(\"sensors\")'>Sensores</div>"
"<div class='nav-tab' onclick='showTab(\"remotes\")'>Remotos</div>"
"<div class='nav-tab' onclick='showTab(\"keypads\")'>Teclados</div>"
"<div class='nav-tab' onclick='showTab(\"users\")'>Usuarios</div>"
"<div class='nav-tab' onclick='showTab(\"wifi\")'>WiFi</div>"
"<div class='nav-tab' onclick='showTab(\"access\")'>Acceso Web</div>"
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
"<button class='btn btn-success' onclick='armSystem()'>Armar Alarma</button>"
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
"let token = sessionStorage.getItem('ws_token') || '';"
"let ws = null;"
"let userName = '';"
"function apiHeaders(){const h={'Content-Type':'application/json'};if(token)h['Authorization']='Bearer '+token;return h;}"
"function showTab(tabName){"
"document.querySelectorAll('.tab-content').forEach(t=>t.classList.remove('active'));"
"document.querySelectorAll('.nav-tab').forEach(t=>t.classList.remove('active'));"
"document.getElementById('tab-'+tabName).classList.add('active');"
"document.querySelector('[onclick=\"showTab(\\''+tabName+'\\')\"]').classList.add('active');"
"loadTabData(tabName);"
"}"
"function loadTabData(tab){"
"switch(tab){case'zones':loadZones();break;case'sensors':loadSensors();break;case'remotes':loadRemotes();break;case'keypads':loadKeypads();break;case'users':loadUsers();break;case'wifi':loadWiFi();break;case'access':loadAccess();break;default:loadDashboard();break;}"
"}"
"function connectWS(){"
"const proto=location.protocol==='https:'?'https':'http';"
"ws=new EventSource(proto+'://'+location.host+'/api/stream');"
"ws.onopen=()=>console.log('SSE conectado');"
"ws.onmessage=(e)=>{try{const d=JSON.parse(e.data);if(d.type==='state_changed'){updateBadge(d.armed);}if(d.type==='config_changed'){loadDashboard();}}catch(e){}};"
"ws.onerror=()=>{ws.close();setTimeout(connectWS,3000);};"
"}"
"function updateBadge(armed){"
"const b=document.getElementById('status-badge');"
"b.className='status-badge '+(armed?'status-armed':'status-disarmed');"
"b.textContent=armed?'ARMADO':'DESARMADO';"
"}"
"async function login(){"
"const u=document.getElementById('login-user').value;"
"const p=document.getElementById('login-pin').value;"
"if(!u||!p){document.getElementById('login-error').textContent='Usuario y PIN requeridos';document.getElementById('login-error').classList.remove('hidden');return;}"
"try{const r=await fetch('/api/auth/login',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({username:u,pin:p})});if(!r.ok){throw new Error('Credenciales inv&aacute;lidas');}const d=await r.json();token=d.token;sessionStorage.setItem('ws_token',token);userName=d.name||u;document.getElementById('user-display').textContent=userName;document.getElementById('login-screen').classList.add('hidden');connectWS();loadDashboard();}catch(e){document.getElementById('login-error').textContent=e.message||'Error';document.getElementById('login-error').classList.remove('hidden');}}"
"function logout(){"
"token='';userName='';sessionStorage.removeItem('ws_token');if(ws){ws.close();ws=null;}document.getElementById('login-screen').classList.remove('hidden');document.getElementById('user-display').textContent='';document.getElementById('system-state').textContent='--';document.getElementById('status-badge').className='status-badge status-disarmed';document.getElementById('status-badge').textContent='DESARMADO';}"
"async function loadDashboard(){"
"if(!token)return;"
"try{const r=await fetch('/api/state',{headers:apiHeaders()});const d=await r.json();document.getElementById('system-state').textContent=d.state_name||d.state||'--';document.getElementById('active-zones').textContent=d.active_zones||0;document.getElementById('system-ip').textContent='--';document.getElementById('connectivity').textContent='--';updateBadge(!!d.armed);}catch(e){console.error(e);}}"
"async function loadEvents(){"
"if(!token)return;"
"try{const r=await fetch('/api/events',{headers:apiHeaders()});const d=await r.json();const arr=Array.isArray(d)?d:(d.events||[]);const el=document.getElementById('events-list');el.innerHTML=arr.map(e=>'<div>'+(e.timestamp||'')+' - '+(e.event||'Evento')+(e.zone!==undefined?' (zona '+e.zone+')':'')+'</div>').join('')||'Sin eventos';}catch(e){console.error(e);}}"
"async function loadZones(){"
"if(!token)return;"
"try{const r=await fetch('/api/zones',{headers:apiHeaders()});const d=await r.json();const arr=d.zones||d||[];const el=document.getElementById('zones-list');el.innerHTML=arr.map(z=>'<div><strong>'+(z.name||'Zona')+'</strong> - <span class=\"badge '+(z.enabled?'badge-online':'badge-offline')+'\">'+(z.enabled?'Habilitada':'Deshabilitada')+'</span> - estado: '+(z.state_name||z.state||'--')+'</div>').join('')||'Sin zonas';}catch(e){console.error(e);}}"
"async function loadSensors(){"
"if(!token)return;"
"try{const r=await fetch('/api/expansors',{headers:apiHeaders()});const d=await r.json();const arr=d.expansors||d||[];document.getElementById('rf-sensors').innerHTML=arr.map(e=>'<div>Expansor '+e.index+' - dir '+e.address+' - <span class=\"badge '+(e.detected?'badge-online':'badge-offline')+'\">'+(e.detected?'Detectado':'No detectado')+'</span></div>').join('')||'Sin expansores';document.getElementById('wiegand-sensors').innerHTML='--';}catch(e){console.error(e);}}"
"async function loadRemotes(){document.getElementById('remotes-list').innerHTML='Controles remotos: carga desde API RF.';}"
"async function loadKeypads(){document.getElementById('keypads-list').innerHTML='Teclados: carga desde API Wiegand.';}"
"async function loadWiFi(){document.getElementById('wifi-ssid').value='';document.getElementById('wifi-password').value='';}"
"async function loadUsers(){"
"if(!token)return;"
"try{const r=await fetch('/api/users',{headers:apiHeaders()});const d=await r.json();const arr=d.users||[];const el=document.getElementById('users-list');el.innerHTML=arr.map(u=>'<div><strong>'+(u.name||'Usuario')+'</strong> - ID: '+(u.id||'--')+' - <span class=\"badge '+(u.enabled?'badge-online':'badge-offline')+'\">'+(u.enabled?'Activo':'Inactivo')+'</span> - Permisos: '+(u.permissions||0)+' <button class=\"btn btn-danger\" style=\"padding:2px 8px;font-size:0.8rem;margin-left:8px;\" onclick=\"deleteUser('+u.id+')\">Eliminar</button></div>').join('')||'Sin usuarios';}catch(e){console.error(e);}}"
"async function loadAccess(){"
"if(!token)return;"
"try{const r=await fetch('/api/config/access',{headers:apiHeaders()});const d=await r.json();document.getElementById('access-mode').value=d.ap_only?'ap_only':(d.eth_only?'eth_only':'both');document.getElementById('ap-ssid').value=CONFIG_ALARM_WEB_AP_SSID||'ESP32-Alarm';"
"let info='Modo actual: ';"
"if(d.both)info+='Ambos (AP + Ethernet)';"
"else if(d.ap_only)info+='Solo AP';"
"else if(d.eth_only)info+='Solo Ethernet';"
"const infoEl=document.getElementById('access-info');infoEl.textContent=info;infoEl.classList.remove('hidden');}catch(e){console.error(e);}}"
"function showAddUserModal(){document.getElementById('add-user-modal').classList.remove('hidden');}"
"function hideAddUserModal(){document.getElementById('add-user-modal').classList.add('hidden');document.getElementById('new-user-name').value='';document.getElementById('new-user-pin').value='';}"
"async function addUser(){"
"const name=document.getElementById('new-user-name').value;"
"const pin=document.getElementById('new-user-pin').value;"
"const perm=parseInt(document.getElementById('new-user-perm').value);"
"const rf=parseInt(document.getElementById('new-user-rf').value)||0;"
"const wg=parseInt(document.getElementById('new-user-wg').value)||0;"
"if(!name||!pin){showAlert('Nombre y PIN requeridos','error');return;}"
"try{const r=await fetch('/api/users',{method:'POST',headers:apiHeaders(),body:JSON.stringify({name:name,pin:pin,permissions:perm,rf_remote_id:rf,wiegand_card_id:wg})});if(r.ok){showAlert('Usuario creado','success');hideAddUserModal();loadUsers();}else{const d=await r.json();showAlert(d.message||'Error','error');}}catch(e){showAlert('Error','error');}}"
"async function deleteUser(id){if(!confirm('Eliminar usuario '+id+'?'))return;try{const r=await fetch('/api/users/'+id,{method:'DELETE',headers:apiHeaders()});if(r.ok){showAlert('Usuario eliminado','success');loadUsers();}else{showAlert('Error','error');}}catch(e){showAlert('Error','error');}}"
"async function armSystem(){"
"if(!token)return;"
"try{await fetch('/api/arm',{method:'POST',headers:apiHeaders(),body:JSON.stringify({mode:'away'})});loadDashboard();}catch(e){alert('Error armando');}}"
"async function disarmSystem(){"
"if(!token)return;"
"const pin=prompt('Ingrese su PIN para desarmar:');"
"if(!pin)return;"
"try{await fetch('/api/disarm',{method:'POST',headers:apiHeaders(),body:JSON.stringify({pin:pin})});loadDashboard();}catch(e){alert('Error desarmando');}}"
"async function saveConfig(){try{const r=await fetch('/api/config',{method:'POST',headers:apiHeaders(),body:JSON.stringify({timezone:document.getElementById('config-timezone').value,ntp:document.getElementById('config-ntp').value})});if(r.ok){showAlert('Configuraci&oacute;n guardada','success');loadDashboard();}else{showAlert('Error guardando','error');}}catch(e){showAlert('Error','error');}}"
"async function backupConfig(){alert('Descargando respaldo...');}"
"async function restoreConfig(){alert('Seleccione archivo de respaldo...');}"
"async function checkOTA(){document.getElementById('ota-status').textContent='Verificando...';try{const r=await fetch('https://api.github.com/repos/AlessandroKlein/esp32-alarm-system/releases/latest');const d=await r.json();document.getElementById('ota-status').textContent='Versi&oacute;n: '+d.tag_name;}catch(e){document.getElementById('ota-status').textContent='Error';}}"
"async function updateOTA(){try{await fetch('/api/ota',{method:'POST',headers:apiHeaders()});alert('Iniciando actualizaci&oacute;n...');location.reload();}catch(e){alert('Error');}}"
"function showAlert(msg,type){const el=document.getElementById('wifi-result');el.className='alert alert-'+type;el.textContent=msg;el.classList.remove('hidden');setTimeout(()=>el.classList.add('hidden'),3000);}"
"document.getElementById('wifi-form').onsubmit=async(e)=>{e.preventDefault();if(!token)return;try{const r=await fetch('/api/config/wifi/sta',{method:'POST',headers:apiHeaders(),body:JSON.stringify({ssid:document.getElementById('wifi-ssid').value,password:document.getElementById('wifi-password').value})});if(r.ok){showAlert('WiFi guardado','success');}else{showAlert('Error','error');}}catch(e){showAlert('Error','error');}};"
"async function saveAPConfig(){if(!token)return;try{const r=await fetch('/api/config/wifi/ap',{method:'POST',headers:apiHeaders(),body:JSON.stringify({ssid:document.getElementById('ap-ssid').value,password:document.getElementById('ap-pass').value})});if(r.ok){showAlert('Configuraci&oacute;n AP guardada','success');}else{showAlert('Error guardando AP','error');}}catch(e){showAlert('Error','error');}};"
"document.getElementById('login-pin').addEventListener('keypress',function(e){if(e.key==='Enter')login();});"
"setInterval(()=>{if(token){loadDashboard();loadEvents();}},5000);"
"document.getElementById('loading').classList.add('hidden');"
"// Client-side routing for SPA paths"
"function handleRoute(){"
"const path=window.location.pathname;"
"if(path==='/config'){showTab('config');}"
"else if(path==='/config/wifi'){showTab('wifi');}"
"}"
"handleRoute();"
"window.addEventListener('popstate',handleRoute);"
"if(token){document.getElementById('user-display').textContent=userName;connectWS();loadDashboard();}"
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