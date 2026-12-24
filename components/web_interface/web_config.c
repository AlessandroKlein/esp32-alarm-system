/*
 * ESP32 Alarm System - Web Configuration
 * Endpoints de configuración desde página web y páginas HTML embebidas
 */

#include "web_config.h"
#include "web_server.h"
#include "auth_jwt.h"
#include "zone_manager.h"
#include "credential_security.h"
#include "nvs_config.h"
#include "alarm_state_machine.h"
#include "esp_log.h"
#include "esp_http_server.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "cJSON.h"
#include "config_master.h"
#include <string.h>

static const char *TAG = "web_cfg";

static httpd_handle_t s_cfg_server = NULL;

/* Página principal de configuración (HTML embebido simplificado) */
static const char *INDEX_HTML =
    "<!DOCTYPE html><html><head><title>ESP32 Alarm Config</title>"
    "<meta name='viewport' content='width=device-width, initial-scale=1'>"
    "<style>body{font-family:sans-serif;margin:20px;}h1{color:#333;}"
    ".card{border:1px solid #ddd;padding:15px;margin:10px 0;border-radius:8px;}"
    "button{padding:10px 20px;margin:5px;cursor:pointer;}"
    "input{padding:8px;margin:5px;width:200px;}</style>"
    "</head><body><h1>ESP32 Alarm System - Configuraci&oacute;n</h1>"
    "<div class='card'><h2>Zonas</h2><div id='zones'></div></div>"
    "<div class='card'><h2>Usuarios</h2><div id='users'></div></div>"
    "<div class='card'><h2>Wi-Fi</h2><div id='wifi'></div></div>"
    "<div class='card'><h2>Teclados Wiegand</h2><div id='keypads'></div></div>"
    "<div class='card'><h2>Acceso Web</h2><div id='access'></div></div>"
    "<script>"
    "async function load(){fetch('/api/config/zones').then(r=>r.json()).then(d=>{"
    "document.getElementById('zones').innerHTML=JSON.stringify(d,null,2);});}"
    "load();</script></body></html>";

/* Página de configuración Wi-Fi para modo AP */
static const char *WIFI_CONFIG_HTML =
    "<!DOCTYPE html><html><head><title>Configurar Wi-Fi</title>"
    "<meta name='viewport' content='width=device-width, initial-scale=1'>"
    "<style>body{font-family:sans-serif;margin:20px;}h1{color:#333;}"
    ".card{border:1px solid #ddd;padding:15px;margin:10px 0;border-radius:8px;}"
    "button{padding:10px 20px;margin:5px;cursor:pointer;}"
    "input{padding:8px;margin:5px;width:200px;}</style>"
    "</head><body><h1>Configurar Wi-Fi (Modo AP)</h1>"
    "<div class='card'><h3>Punto de Acceso</h3>"
    "<label>SSID: <input id='ssid' type='text'></label><br>"
    "<label>Password: <input id='pass' type='password'></label><br>"
    "<button onclick='saveAP()'>Guardar AP</button></div>"
    "<div class='card'><h3>Estaci&oacuten (Cliente)</h3>"
    "<label>SSID: <input id='sta_ssid' type='text'></label><br>"
    "<label>Password: <input id='sta_pass' type='password'></label><br>"
    "<button onclick='saveSTA()'>Guardar Estaci&oacute;n</button></div>"
    "<script>"
    "function saveAP(){fetch('/api/config/wifi/ap',{method:'POST',"
    "body:JSON.stringify({ssid:document.getElementById('ssid').value,"
    "password:document.getElementById('pass').value})}).then(r=>r.json());}"
    "function saveSTA(){fetch('/api/config/wifi/sta',{method:'POST',"
    "body:JSON.stringify({ssid:document.getElementById('sta_ssid').value,"
    "password:document.getElementById('sta_pass').value})}).then(r=>r.json());}"
    "load();</script></body></html>";

/* GET /api/config/zones */
static esp_err_t api_config_get_zones(httpd_req_t *req)
{
    uint8_t user_id, permissions;
    if (!auth_jwt_verify_from_req(req, &user_id, &permissions)) {
        return httpd_resp_send_err(req, HTTPD_401_UNAUTHORIZED, "Unauthorized");
    }
    if (!(permissions & (1 << 4))) {
        return httpd_resp_send_err(req, HTTPD_403_FORBIDDEN, "Forbidden");
    }

    cJSON *json = cJSON_CreateObject();
    cJSON *zones = cJSON_CreateArray();
    zone_config_t configs[CONFIG_ALARM_MAX_ZONES];
    zone_state_t states[CONFIG_ALARM_MAX_ZONES];

    zone_manager_get_all_configs(configs, CONFIG_ALARM_MAX_ZONES);
    zone_manager_get_all_states(states, CONFIG_ALARM_MAX_ZONES);

    for (int i = 0; i < CONFIG_ALARM_MAX_ZONES; i++) {
        if (configs[i].enabled) {
            cJSON *z = cJSON_CreateObject();
            cJSON_AddNumberToObject(z, "id", configs[i].zone_id);
            cJSON_AddStringToObject(z, "name", configs[i].name);
            cJSON_AddNumberToObject(z, "type", configs[i].type);
            cJSON_AddNumberToObject(z, "eol_mode", configs[i].eol_mode);
            cJSON_AddNumberToObject(z, "state", states[i]);
            cJSON_AddItemToArray(zones, z);
        }
    }
    cJSON_AddItemToObject(json, "zones", zones);
    cJSON_AddNumberToObject(json, "max_zones", CONFIG_ALARM_MAX_ZONES);

    char *str = cJSON_PrintUnformatted(json);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, str, strlen(str));
    free(str);
    cJSON_Delete(json);
    return ESP_OK;
}

/* GET /api/config/wifi */
static esp_err_t api_config_get_wifi(httpd_req_t *req)
{
    uint8_t user_id, permissions;
    if (!auth_jwt_verify_from_req(req, &user_id, &permissions)) {
        return httpd_resp_send_err(req, HTTPD_401_UNAUTHORIZED, "Unauthorized");
    }

    cJSON *json = cJSON_CreateObject();
    cJSON_AddStringToObject(json, "ap_ssid", CONFIG_ALARM_WEB_AP_SSID);
    cJSON_AddNumberToObject(json, "ap_channel", CONFIG_ALARM_WEB_AP_CHANNEL);
    cJSON_AddBoolToObject(json, "wifi_sta_enabled", CONFIG_ALARM_USE_WIFI_MODE_STA);
    cJSON_AddBoolToObject(json, "wifi_ap_enabled", CONFIG_ALARM_USE_WIFI_MODE_AP);

    char *str = cJSON_PrintUnformatted(json);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, str, strlen(str));
    free(str);
    cJSON_Delete(json);
    return ESP_OK;
}

/* POST /api/config/wifi/ap - Guardar credenciales del punto de acceso */
static esp_err_t api_config_post_wifi_ap(httpd_req_t *req)
{
    uint8_t user_id, permissions;
    if (!auth_jwt_verify_from_req(req, &user_id, &permissions)) {
        return httpd_resp_send_err(req, HTTPD_401_UNAUTHORIZED, "Unauthorized");
    }
    if (!(permissions & (1 << 4))) {
        return httpd_resp_send_err(req, HTTPD_403_FORBIDDEN, "Forbidden");
    }

    char buf[128];
    int ret = httpd_req_recv(req, buf, sizeof(buf) - 1);
    if (ret <= 0) {
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "No data");
    }
    buf[ret] = '\0';

    cJSON *json = cJSON_Parse(buf);
    if (!json) {
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid JSON");
    }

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

    sys_cfg.crc16 = crc16_calculate((uint8_t *)&sys_cfg, sizeof(sys_cfg) - 2);
    esp_err_t err = nvs_save_system_config(&sys_cfg);
    cJSON_Delete(json);

    if (err != ESP_OK) {
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Save failed");
    }

    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, "{\"ok\":true}", 11);
    return ESP_OK;
}

/* POST /api/config/wifi/sta - Guardar credenciales WiFi cliente (STA) */
static esp_err_t api_config_post_wifi_sta(httpd_req_t *req)
{
    /* Misma lógica que AP: guarda SSID/password en NVS para reconexión automática */
    return api_config_post_wifi_ap(req);
}

/* GET /api/config/access */
static esp_err_t api_config_get_access(httpd_req_t *req)
{
    uint8_t user_id, permissions;
    if (!auth_jwt_verify_from_req(req, &user_id, &permissions)) {
        return httpd_resp_send_err(req, HTTPD_401_UNAUTHORIZED, "Unauthorized");
    }

    cJSON *json = cJSON_CreateObject();
    cJSON_AddBoolToObject(json, "ap_only", CONFIG_ALARM_USE_WEB_ACCESS_AP_ONLY);
    cJSON_AddBoolToObject(json, "eth_only", CONFIG_ALARM_USE_WEB_ACCESS_ETH_ONLY);
    cJSON_AddBoolToObject(json, "both", CONFIG_ALARM_USE_WEB_ACCESS_BOTH);

    char *str = cJSON_PrintUnformatted(json);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, str, strlen(str));
    free(str);
    cJSON_Delete(json);
    return ESP_OK;
}

/* Serve index page */
static esp_err_t api_serve_index(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html");
    httpd_resp_send(req, INDEX_HTML, strlen(INDEX_HTML));
    return ESP_OK;
}

/* Serve Wi-Fi config page */
static esp_err_t api_serve_wifi_config(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html");
    httpd_resp_send(req, WIFI_CONFIG_HTML, strlen(WIFI_CONFIG_HTML));
    return ESP_OK;
}

esp_err_t web_config_init(void)
{
    ESP_LOGI(TAG, "Inicializando configuraci&oacute;n web");

    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.server_port = CONFIG_ALARM_WEB_SERVER_PORT;
    cfg.max_uri_handlers = CONFIG_ALARM_WEB_MAX_URI_HANDLERS;

    esp_err_t ret = httpd_start(&s_cfg_server, &cfg);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Error iniciando servidor config: %s", esp_err_to_name(ret));
        return ret;
    }

    const httpd_uri_t handlers[] = {
        {.uri = "/config", .method = HTTP_GET, .handler = api_serve_index, .user_ctx = NULL},
        {.uri = "/config/wifi", .method = HTTP_GET, .handler = api_serve_wifi_config, .user_ctx = NULL},
        {.uri = "/api/config/zones", .method = HTTP_GET, .handler = api_config_get_zones, .user_ctx = NULL},
        {.uri = "/api/config/wifi", .method = HTTP_GET, .handler = api_config_get_wifi, .user_ctx = NULL},
        {.uri = "/api/config/wifi/ap", .method = HTTP_POST, .handler = api_config_post_wifi_ap, .user_ctx = NULL},
        {.uri = "/api/config/wifi/sta", .method = HTTP_POST, .handler = api_config_post_wifi_sta, .user_ctx = NULL},
        {.uri = "/api/config/access", .method = HTTP_GET, .handler = api_config_get_access, .user_ctx = NULL},
    };

    for (size_t i = 0; i < sizeof(handlers)/sizeof(handlers[0]); i++) {
        httpd_register_uri_handler(s_cfg_server, &handlers[i]);
    }

    ESP_LOGI(TAG, "Configuraci&oacute;n web iniciada en puerto %d", CONFIG_ALARM_WEB_SERVER_PORT);
    return ESP_OK;
}

esp_err_t web_config_deinit(void)
{
    if (s_cfg_server) {
        httpd_stop(s_cfg_server);
        s_cfg_server = NULL;
    }
    return ESP_OK;
}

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

    esp_err_t ret = esp_wifi_set_mode(WIFI_MODE_AP);
    if (ret != ESP_OK) return ret;
    ret = esp_wifi_set_config(WIFI_IF_AP, &wifi_cfg);
    if (ret != ESP_OK) return ret;
    ret = esp_wifi_start();
    return ret;
}

esp_err_t web_config_stop_ap(void)
{
    return esp_wifi_stop();
}

const char *web_config_get_ap_ssid(void)
{
    return CONFIG_ALARM_WEB_AP_SSID;
}

const char *web_config_get_ap_password(void)
{
    return CONFIG_ALARM_WEB_AP_PASSWORD;
}
