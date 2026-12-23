/*
 * ESP32 Alarm System - Zone Configuration Storage
 * NVS persistence for zone configurations
 */

#include "zone_config.h"
#include "zone_manager.h"
#include "nvs_config.h"
#include "esp_log.h"
#include "config_master.h"
#include <string.h>
#include "nvs.h"
#include "cJSON.h"

static const char *TAG = "zone_cfg";

#define ZONE_NVS_NAMESPACE "zone_cfg"
#define ZONE_NVS_KEY_PREFIX "zone_"
#define ZONE_NVS_COUNT_KEY "zone_count"

esp_err_t zone_config_init(void)
{
    ESP_LOGI(TAG, "Zone config storage initialized");
    return ESP_OK;
}

esp_err_t zone_config_save(uint8_t zone_id, const zone_config_t *config)
{
    if (zone_id == 0 || zone_id > CONFIG_ALARM_MAX_ZONES || !config) {
        return ESP_ERR_INVALID_ARG;
    }

    char key[16];
    snprintf(key, sizeof(key), "%s%d", ZONE_NVS_KEY_PREFIX, zone_id);

    nvs_handle_t handle;
    esp_err_t ret = nvs_open(ZONE_NVS_NAMESPACE, NVS_READWRITE, &handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to open NVS: %s", esp_err_to_name(ret));
        return ret;
    }

    // Serialize config
    // We'll save as blob for simplicity
    ret = nvs_set_blob(handle, key, config, sizeof(zone_config_t));
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to save zone %d config: %s", zone_id, esp_err_to_name(ret));
    } else {
        ret = nvs_commit(handle);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "Failed to commit zone %d config: %s", zone_id, esp_err_to_name(ret));
        } else {
            ESP_LOGD(TAG, "Zone %d config saved", zone_id);
        }
    }

    nvs_close(handle);
    return ret;
}

esp_err_t zone_config_load(uint8_t zone_id, zone_config_t *config)
{
    if (zone_id == 0 || zone_id > CONFIG_ALARM_MAX_ZONES || !config) {
        return ESP_ERR_INVALID_ARG;
    }

    char key[16];
    snprintf(key, sizeof(key), "%s%d", ZONE_NVS_KEY_PREFIX, zone_id);

    nvs_handle_t handle;
    esp_err_t ret = nvs_open(ZONE_NVS_NAMESPACE, NVS_READONLY, &handle);
    if (ret != ESP_OK) {
        return ret;
    }

    size_t required_size = sizeof(zone_config_t);
    ret = nvs_get_blob(handle, key, config, &required_size);
    
    nvs_close(handle);

    if (ret == ESP_ERR_NVS_NOT_FOUND) {
        // Return default config
        *config = (zone_config_t){
            .zone_id = zone_id,
            .type = ZONE_TYPE_MAGNETIC,
            .response = ZONE_RESPONSE_DELAYED,
            .eol_mode = EOL_MODE_SINGLE_EOL,
            .eol_resistance = 4700,
            .debounce_ms = 50,
            .enabled = false,
            .bypassed = false,
            .expansor_id = 0,
            .adc_channel = 0xFF,
            .gpio_pin = 0xFF
        };
        snprintf(config->name, sizeof(config->name), "Zone %d", zone_id);
        return ESP_OK;
    } else if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to load zone %d config: %s", zone_id, esp_err_to_name(ret));
        return ret;
    }

    ESP_LOGD(TAG, "Zone %d config loaded", zone_id);
    return ESP_OK;
}

esp_err_t zone_config_delete(uint8_t zone_id)
{
    if (zone_id == 0 || zone_id > CONFIG_ALARM_MAX_ZONES) {
        return ESP_ERR_INVALID_ARG;
    }

    char key[16];
    snprintf(key, sizeof(key), "%s%d", ZONE_NVS_KEY_PREFIX, zone_id);

    nvs_handle_t handle;
    esp_err_t ret = nvs_open(ZONE_NVS_NAMESPACE, NVS_READWRITE, &handle);
    if (ret != ESP_OK) return ret;

    ret = nvs_erase_key(handle, key);
    if (ret == ESP_OK) {
        ret = nvs_commit(handle);
    }

    nvs_close(handle);
    return ret;
}

esp_err_t zone_config_load_all(void)
{
    ESP_LOGI(TAG, "Loading all zone configurations");
    
    for (int i = 1; i <= CONFIG_ALARM_MAX_ZONES; i++) {
        zone_config_t config;
        esp_err_t ret = zone_config_load(i, &config);
        if (ret == ESP_OK && config.enabled) {
            zone_manager_update_config(i, &config);
        }
    }
    
    return ESP_OK;
}

esp_err_t zone_config_save_all(void)
{
    ESP_LOGI(TAG, "Saving all zone configurations");
    
    zone_config_t configs[CONFIG_ALARM_MAX_ZONES];
    esp_err_t ret = zone_manager_get_all_configs(configs, CONFIG_ALARM_MAX_ZONES);
    if (ret != ESP_OK) return ret;

    for (int i = 0; i < CONFIG_ALARM_MAX_ZONES; i++) {
        if (configs[i].enabled) {
            zone_config_save(i + 1, &configs[i]);
        }
    }
    
    return ESP_OK;
}

esp_err_t zone_config_export_json(cJSON *root)
{
    if (!root) return ESP_ERR_INVALID_ARG;
    
    cJSON *zones_array = cJSON_CreateArray();
    if (!zones_array) return ESP_ERR_NO_MEM;
    
    cJSON_AddItemToObject(root, "zones", zones_array);
    
    zone_config_t configs[CONFIG_ALARM_MAX_ZONES];
    esp_err_t ret = zone_manager_get_all_configs(configs, CONFIG_ALARM_MAX_ZONES);
    if (ret != ESP_OK) return ret;

    for (int i = 0; i < CONFIG_ALARM_MAX_ZONES; i++) {
        if (configs[i].enabled) {
            cJSON *zone_obj = cJSON_CreateObject();
            if (!zone_obj) continue;
            
            cJSON_AddNumberToObject(zone_obj, "id", configs[i].zone_id);
            cJSON_AddStringToObject(zone_obj, "name", configs[i].name);
            cJSON_AddNumberToObject(zone_obj, "type", configs[i].type);
            cJSON_AddNumberToObject(zone_obj, "response", configs[i].response);
            cJSON_AddNumberToObject(zone_obj, "eol_mode", configs[i].eol_mode);
            cJSON_AddNumberToObject(zone_obj, "eol_resistance", configs[i].eol_resistance);
            cJSON_AddNumberToObject(zone_obj, "debounce_ms", configs[i].debounce_ms);
            cJSON_AddBoolToObject(zone_obj, "enabled", configs[i].enabled);
            cJSON_AddBoolToObject(zone_obj, "bypassed", configs[i].bypassed);
            cJSON_AddNumberToObject(zone_obj, "expansor_id", configs[i].expansor_id);
            cJSON_AddNumberToObject(zone_obj, "adc_channel", configs[i].adc_channel);
            cJSON_AddNumberToObject(zone_obj, "gpio_pin", configs[i].gpio_pin);
            
            cJSON_AddItemToArray(zones_array, zone_obj);
        }
    }
    
    return ESP_OK;
}

esp_err_t zone_config_import_json(const cJSON *root)
{
    if (!root) return ESP_ERR_INVALID_ARG;
    
    cJSON *zones_array = cJSON_GetObjectItem(root, "zones");
    if (!cJSON_IsArray(zones_array)) {
        return ESP_ERR_INVALID_ARG;
    }
    
    cJSON *zone_obj;
    cJSON_ArrayForEach(zone_obj, zones_array) {
        zone_config_t config = {0};
        
        cJSON *id = cJSON_GetObjectItem(zone_obj, "id");
        cJSON *name = cJSON_GetObjectItem(zone_obj, "name");
        cJSON *type = cJSON_GetObjectItem(zone_obj, "type");
        cJSON *response = cJSON_GetObjectItem(zone_obj, "response");
        cJSON *eol_mode = cJSON_GetObjectItem(zone_obj, "eol_mode");
        cJSON *eol_resistance = cJSON_GetObjectItem(zone_obj, "eol_resistance");
        cJSON *debounce_ms = cJSON_GetObjectItem(zone_obj, "debounce_ms");
        cJSON *enabled = cJSON_GetObjectItem(zone_obj, "enabled");
        cJSON *bypassed = cJSON_GetObjectItem(zone_obj, "bypassed");
        cJSON *expansor_id = cJSON_GetObjectItem(zone_obj, "expansor_id");
        cJSON *adc_channel = cJSON_GetObjectItem(zone_obj, "adc_channel");
        cJSON *gpio_pin = cJSON_GetObjectItem(zone_obj, "gpio_pin");
        
        if (!cJSON_IsNumber(id)) continue;
        
        config.zone_id = id->valueint;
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
        
        if (config.zone_id > 0 && config.zone_id <= CONFIG_ALARM_MAX_ZONES) {
            zone_manager_update_config(config.zone_id, &config);
        }
    }
    
    return ESP_OK;
}