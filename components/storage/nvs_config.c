/*
 * ESP32 Alarm System - NVS Configuration Storage
 * Alarm state, config, and user data persistence
 */

#include "nvs_config.h"
#include "alarm_types.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "config_master.h"
#include <string.h>

static const char *TAG = "nvs_cfg";

#define NVS_ALARM_NAMESPACE "alarm"
#define NVS_KEY_STATE "state"
#define NVS_KEY_EVENT_CTR "event_ctr"
#define NVS_KEY_FAILED_ATT "fail_att"
#define NVS_KEY_BYPASS_PREFIX "bypass_"
#define NVS_KEY_USER_PREFIX "user_"
#define NVS_KEY_RF_PREFIX "rf_"
#define NVS_KEY_WIEGAND_PREFIX "wg_"
#define NVS_KEY_CONFIG "config"
#define NVS_KEY_MAGIC 0x414C4D53

esp_err_t nvs_config_init(void)
{
    ESP_LOGI(TAG, "Initializing NVS config storage");
    return ESP_OK;
}

// Save alarm state persistence structure
esp_err_t nvs_save_alarm_state_persist(const alarm_state_persist_t *state)
{
    if (!state) return ESP_ERR_INVALID_ARG;

    nvs_handle_t handle;
    esp_err_t ret = nvs_open(NVS_ALARM_NAMESPACE, NVS_READWRITE, &handle);
    if (ret != ESP_OK) return ret;

    ret = nvs_set_blob(handle, NVS_KEY_STATE, state, sizeof(alarm_state_persist_t));
    if (ret == ESP_OK) {
        ret = nvs_commit(handle);
    }

    nvs_close(handle);
    return ret;
}

// Load alarm state persistence structure
esp_err_t nvs_load_alarm_state_persist(alarm_state_persist_t *state)
{
    if (!state) return ESP_ERR_INVALID_ARG;

    nvs_handle_t handle;
    esp_err_t ret = nvs_open(NVS_ALARM_NAMESPACE, NVS_READONLY, &handle);
    if (ret != ESP_OK) return ret;

    size_t required_size = sizeof(alarm_state_persist_t);
    ret = nvs_get_blob(handle, NVS_KEY_STATE, state, &required_size);

    nvs_close(handle);

    if (ret == ESP_OK) {
        // Validate magic and CRC
        if (state->magic != ALARM_STATE_MAGIC) {
            ESP_LOGW(TAG, "Invalid magic in saved state");
            return ESP_ERR_INVALID_CRC;
        }
        
        uint16_t crc = crc16_calculate((uint8_t*)state, sizeof(alarm_state_persist_t) - 2);
        if (crc != state->crc16) {
            ESP_LOGW(TAG, "CRC mismatch in saved state");
            return ESP_ERR_INVALID_CRC;
        }
        
        if (state->version != ALARM_STATE_VERSION) {
            ESP_LOGW(TAG, "Version mismatch in saved state: %d vs %d", state->version, ALARM_STATE_VERSION);
            // Could attempt migration here
        }
    }

    return ret;
}

// Save just the alarm state enum (simplified)
esp_err_t nvs_save_alarm_state_simple(alarm_state_t state)
{
    alarm_state_persist_t persist;
    esp_err_t ret = nvs_load_alarm_state_persist(&persist);
    if (ret != ESP_OK) {
        // Initialize with defaults
        memset(&persist, 0, sizeof(persist));
        persist.magic = ALARM_STATE_MAGIC;
        persist.version = ALARM_STATE_VERSION;
    }
    
    persist.state = state;
    persist.crc16 = crc16_calculate((uint8_t*)&persist, sizeof(persist) - 2);
    
    return nvs_save_alarm_state_persist(&persist);
}

// Load just the alarm state enum
esp_err_t nvs_load_alarm_state(alarm_state_t *state)
{
    if (!state) return ESP_ERR_INVALID_ARG;

    alarm_state_persist_t persist;
    esp_err_t ret = nvs_load_alarm_state_persist(&persist);
    if (ret == ESP_OK) {
        *state = persist.state;
    }
    return ret;
}

// Save event counter
esp_err_t nvs_save_event_counter(uint32_t counter)
{
    nvs_handle_t handle;
    esp_err_t ret = nvs_open(NVS_ALARM_NAMESPACE, NVS_READWRITE, &handle);
    if (ret != ESP_OK) return ret;

    ret = nvs_set_u32(handle, NVS_KEY_EVENT_CTR, counter);
    if (ret == ESP_OK) {
        ret = nvs_commit(handle);
    }

    nvs_close(handle);
    return ret;
}

// Load event counter
esp_err_t nvs_load_event_counter(uint32_t *counter)
{
    if (!counter) return ESP_ERR_INVALID_ARG;

    nvs_handle_t handle;
    esp_err_t ret = nvs_open(NVS_ALARM_NAMESPACE, NVS_READONLY, &handle);
    if (ret != ESP_OK) return ret;

    ret = nvs_get_u32(handle, NVS_KEY_EVENT_CTR, counter);
    nvs_close(handle);
    return ret;
}

// Save failed attempts
esp_err_t nvs_save_failed_attempts(uint8_t attempts)
{
    nvs_handle_t handle;
    esp_err_t ret = nvs_open(NVS_ALARM_NAMESPACE, NVS_READWRITE, &handle);
    if (ret != ESP_OK) return ret;

    ret = nvs_set_u8(handle, NVS_KEY_FAILED_ATT, attempts);
    if (ret == ESP_OK) {
        ret = nvs_commit(handle);
    }

    nvs_close(handle);
    return ret;
}

// Load failed attempts
esp_err_t nvs_load_failed_attempts(uint8_t *attempts)
{
    if (!attempts) return ESP_ERR_INVALID_ARG;

    nvs_handle_t handle;
    esp_err_t ret = nvs_open(NVS_ALARM_NAMESPACE, NVS_READONLY, &handle);
    if (ret != ESP_OK) return ret;

    ret = nvs_get_u8(handle, NVS_KEY_FAILED_ATT, attempts);
    nvs_close(handle);
    return ret;
}

// Save bypass bitmap for index
esp_err_t nvs_save_bypass_bitmap(uint8_t index, uint32_t bitmap)
{
    if (index >= 8) return ESP_ERR_INVALID_ARG;

    char key[16];
    snprintf(key, sizeof(key), "%s%d", NVS_KEY_BYPASS_PREFIX, index);

    nvs_handle_t handle;
    esp_err_t ret = nvs_open(NVS_ALARM_NAMESPACE, NVS_READWRITE, &handle);
    if (ret != ESP_OK) return ret;

    ret = nvs_set_u32(handle, key, bitmap);
    if (ret == ESP_OK) {
        ret = nvs_commit(handle);
    }

    nvs_close(handle);
    return ret;
}

// Load bypass bitmap for index
esp_err_t nvs_load_bypass_bitmap(uint8_t index, uint32_t *bitmap)
{
    if (index >= 8 || !bitmap) return ESP_ERR_INVALID_ARG;

    char key[16];
    snprintf(key, sizeof(key), "%s%d", NVS_KEY_BYPASS_PREFIX, index);

    nvs_handle_t handle;
    esp_err_t ret = nvs_open(NVS_ALARM_NAMESPACE, NVS_READONLY, &handle);
    if (ret != ESP_OK) return ret;

    ret = nvs_get_u32(handle, key, bitmap);
    nvs_close(handle);
    return ret;
}

// User management
esp_err_t nvs_save_user(uint8_t user_id, const user_config_t *user)
{
    if (!user || user_id == 0 || user_id > CONFIG_ALARM_MAX_USERS) {
        return ESP_ERR_INVALID_ARG;
    }

    char key[16];
    snprintf(key, sizeof(key), "%s%d", NVS_KEY_USER_PREFIX, user_id);

    nvs_handle_t handle;
    esp_err_t ret = nvs_open(NVS_ALARM_NAMESPACE, NVS_READWRITE, &handle);
    if (ret != ESP_OK) return ret;

    ret = nvs_set_blob(handle, key, user, sizeof(user_config_t));
    if (ret == ESP_OK) {
        ret = nvs_commit(handle);
    }

    nvs_close(handle);
    return ret;
}

esp_err_t nvs_load_user(uint8_t user_id, user_config_t *user)
{
    if (!user || user_id == 0 || user_id > CONFIG_ALARM_MAX_USERS) {
        return ESP_ERR_INVALID_ARG;
    }

    char key[16];
    snprintf(key, sizeof(key), "%s%d", NVS_KEY_USER_PREFIX, user_id);

    nvs_handle_t handle;
    esp_err_t ret = nvs_open(NVS_ALARM_NAMESPACE, NVS_READONLY, &handle);
    if (ret != ESP_OK) return ret;

    size_t required_size = sizeof(user_config_t);
    ret = nvs_get_blob(handle, key, user, &required_size);
    nvs_close(handle);
    return ret;
}

esp_err_t nvs_delete_user(uint8_t user_id)
{
    if (user_id == 0 || user_id > CONFIG_ALARM_MAX_USERS) {
        return ESP_ERR_INVALID_ARG;
    }

    char key[16];
    snprintf(key, sizeof(key), "%s%d", NVS_KEY_USER_PREFIX, user_id);

    nvs_handle_t handle;
    esp_err_t ret = nvs_open(NVS_ALARM_NAMESPACE, NVS_READWRITE, &handle);
    if (ret != ESP_OK) return ret;

    ret = nvs_erase_key(handle, key);
    if (ret == ESP_OK) {
        ret = nvs_commit(handle);
    }

    nvs_close(handle);
    return ret;
}

// RF Remote management
esp_err_t nvs_save_rf_remote(uint8_t remote_id, const rf_remote_config_t *remote)
{
    if (!remote || remote_id == 0 || remote_id > CONFIG_ALARM_MAX_RF_REMOTES) {
        return ESP_ERR_INVALID_ARG;
    }

    char key[16];
    snprintf(key, sizeof(key), "%s%d", NVS_KEY_RF_PREFIX, remote_id);

    nvs_handle_t handle;
    esp_err_t ret = nvs_open(NVS_ALARM_NAMESPACE, NVS_READWRITE, &handle);
    if (ret != ESP_OK) return ret;

    ret = nvs_set_blob(handle, key, remote, sizeof(rf_remote_config_t));
    if (ret == ESP_OK) {
        ret = nvs_commit(handle);
    }

    nvs_close(handle);
    return ret;
}

esp_err_t nvs_load_rf_remote(uint8_t remote_id, rf_remote_config_t *remote)
{
    if (!remote || remote_id == 0 || remote_id > CONFIG_ALARM_MAX_RF_REMOTES) {
        return ESP_ERR_INVALID_ARG;
    }

    char key[16];
    snprintf(key, sizeof(key), "%s%d", NVS_KEY_RF_PREFIX, remote_id);

    nvs_handle_t handle;
    esp_err_t ret = nvs_open(NVS_ALARM_NAMESPACE, NVS_READONLY, &handle);
    if (ret != ESP_OK) return ret;

    size_t required_size = sizeof(rf_remote_config_t);
    ret = nvs_get_blob(handle, key, remote, &required_size);
    nvs_close(handle);
    return ret;
}

esp_err_t nvs_delete_rf_remote(uint8_t remote_id)
{
    if (remote_id == 0 || remote_id > CONFIG_ALARM_MAX_RF_REMOTES) {
        return ESP_ERR_INVALID_ARG;
    }

    char key[16];
    snprintf(key, sizeof(key), "%s%d", NVS_KEY_RF_PREFIX, remote_id);

    nvs_handle_t handle;
    esp_err_t ret = nvs_open(NVS_ALARM_NAMESPACE, NVS_READWRITE, &handle);
    if (ret != ESP_OK) return ret;

    ret = nvs_erase_key(handle, key);
    if (ret == ESP_OK) {
        ret = nvs_commit(handle);
    }

    nvs_close(handle);
    return ret;
}

// Wiegand card management
esp_err_t nvs_save_wiegand_card(uint16_t card_id, const wiegand_card_config_t *card)
{
    if (!card || card_id == 0 || card_id > CONFIG_ALARM_MAX_WIEGAND_CARDS) {
        return ESP_ERR_INVALID_ARG;
    }

    char key[16];
    snprintf(key, sizeof(key), "%s%d", NVS_KEY_WIEGAND_PREFIX, card_id);

    nvs_handle_t handle;
    esp_err_t ret = nvs_open(NVS_ALARM_NAMESPACE, NVS_READWRITE, &handle);
    if (ret != ESP_OK) return ret;

    ret = nvs_set_blob(handle, key, card, sizeof(wiegand_card_config_t));
    if (ret == ESP_OK) {
        ret = nvs_commit(handle);
    }

    nvs_close(handle);
    return ret;
}

esp_err_t nvs_load_wiegand_card(uint16_t card_id, wiegand_card_config_t *card)
{
    if (!card || card_id == 0 || card_id > CONFIG_ALARM_MAX_WIEGAND_CARDS) {
        return ESP_ERR_INVALID_ARG;
    }

    char key[16];
    snprintf(key, sizeof(key), "%s%d", NVS_KEY_WIEGAND_PREFIX, card_id);

    nvs_handle_t handle;
    esp_err_t ret = nvs_open(NVS_ALARM_NAMESPACE, NVS_READONLY, &handle);
    if (ret != ESP_OK) return ret;

    size_t required_size = sizeof(wiegand_card_config_t);
    ret = nvs_get_blob(handle, key, card, &required_size);
    nvs_close(handle);
    return ret;
}

esp_err_t nvs_delete_wiegand_card(uint16_t card_id)
{
    if (card_id == 0 || card_id > CONFIG_ALARM_MAX_WIEGAND_CARDS) {
        return ESP_ERR_INVALID_ARG;
    }

    char key[16];
    snprintf(key, sizeof(key), "%s%d", NVS_KEY_WIEGAND_PREFIX, card_id);

    nvs_handle_t handle;
    esp_err_t ret = nvs_open(NVS_ALARM_NAMESPACE, NVS_READWRITE, &handle);
    if (ret != ESP_OK) return ret;

    ret = nvs_erase_key(handle, key);
    if (ret == ESP_OK) {
        ret = nvs_commit(handle);
    }

    nvs_close(handle);
    return ret;
}

// System config (general settings)
esp_err_t nvs_save_system_config(const system_config_t *config)
{
    if (!config) return ESP_ERR_INVALID_ARG;

    nvs_handle_t handle;
    esp_err_t ret = nvs_open(NVS_ALARM_NAMESPACE, NVS_READWRITE, &handle);
    if (ret != ESP_OK) return ret;

    ret = nvs_set_blob(handle, NVS_KEY_CONFIG, config, sizeof(system_config_t));
    if (ret == ESP_OK) {
        ret = nvs_commit(handle);
    }

    nvs_close(handle);
    return ret;
}

esp_err_t nvs_load_system_config(system_config_t *config)
{
    if (!config) return ESP_ERR_INVALID_ARG;

    nvs_handle_t handle;
    esp_err_t ret = nvs_open(NVS_ALARM_NAMESPACE, NVS_READONLY, &handle);
    if (ret != ESP_OK) return ret;

    size_t required_size = sizeof(system_config_t);
    ret = nvs_get_blob(handle, NVS_KEY_CONFIG, config, &required_size);
    nvs_close(handle);
    return ret;
}

// CRC16 for validation
uint16_t crc16_calculate(const uint8_t *data, size_t len)
{
    uint16_t crc = 0xFFFF;
    for (size_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (int j = 0; j < 8; j++) {
            crc = (crc & 1) ? (crc >> 1) ^ 0xA001 : crc >> 1;
        }
    }
    return crc;
}

// Factory reset - erase all alarm NVS data
esp_err_t nvs_factory_reset(void)
{
    ESP_LOGW(TAG, "Performing factory reset of NVS alarm namespace");
    
    nvs_handle_t handle;
    esp_err_t ret = nvs_open(NVS_ALARM_NAMESPACE, NVS_READWRITE, &handle);
    if (ret != ESP_OK) return ret;

    ret = nvs_erase_all(handle);
    if (ret == ESP_OK) {
        ret = nvs_commit(handle);
    }

    nvs_close(handle);
    return ret;
}