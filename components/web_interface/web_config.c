/*
 * ESP32 Alarm System - Web Configuration
 * Endpoints de configuracion desde pagina web y paginas HTML embebidas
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
#include "esp_netif.h"
#include "esp_spiffs.h"
#include <string.h>

static const char *TAG = "web_cfg";

static httpd_handle_t s_cfg_server = NULL;

/* Pagina principal de configuracion (HTML embebido simplificado) */
static const char *INDEX_HTML =
    "<!DOCTYPE html><html><head><title>ESP32 Alarm Config</title>"
    "<meta name='viewport' content='width=device-width, initial-scale=1'>"
    "<style>body{font-family:sans-serif;margin:20px;}h1{color:#333;}"
    ".card{border:1px solid #ddd;padding:15px;margin:10px 0;border-radius:8px;}"
    "button{padding:10px 20px;margin:5px;cursor:pointer;}"
    "input{padding:8px;margin:5px;width:200px;}</style>"
    "</head><body><h1>ESP32 Alarm System - Configuracion</h1>"
    "<div class='card'><h2>Zonas</h2><div id='zones'></div></div>"
    "<div class='card'><h2>Usuarios</h2><div id='users'></div></div>"
    "<div class='card'><h2>Wi-Fi</h2><div id='wifi'></div></div>"
    "<div class='card'><h2>Teclados Wiegand</h2><div id='keypads'></div></div>"
    "<div class='card'><h2>Acceso Web</h2><div id='access'></div></div>"
    "<script>"
    "async function load(){fetch('/api/config/zones').then(r=>r.json()).then(d=>{"
    "document.getElementById('zones').innerHTML=JSON.stringify(d,null,2);});}"
    "load();</script></body></html>";

/* Pagina de configuracion Wi-Fi para modo AP */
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
    "<div class='card'><h3>Estacion (Cliente)</h3>"
    "<label>SSID: <input id='sta_ssid' type='text'></label><br>"
    "<label>Password: <input id='sta_pass' type='password'></label><br>"
    "<button onclick='saveSTA()'>Guardar Estacion</button></div>"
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
    ESP_LOGI(TAG, "Inicializando configuracion web");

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

    ESP_LOGI(TAG, "Configuracion web iniciada en puerto %d", CONFIG_ALARM_WEB_SERVER_PORT);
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
