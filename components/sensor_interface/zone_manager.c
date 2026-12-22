/*
 * ESP32 Alarm System - Zone Manager
 * Zone configuration, state tracking, and expansor mapping
 */

#include "zone_manager.h"
#include "alarm_types.h"
#include "expansor_spi.h"
#include "nvs_config.h"
#include "zone_config.h"
#include "log_buffer.h"
#include "esp_log.h"
#include "esp_adc_cal.h"
#include "config_master.h"
#include "rtc_abstraction.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include <string.h>
#include <stdlib.h>

static const char *TAG = "zone_mgr";

extern QueueHandle_t g_alarm_event_queue;
extern QueueHandle_t g_config_change_queue;

// Zone configuration array
static zone_config_t s_zones[CONFIG_ALARM_MAX_ZONES + 1]; // 1-indexed
static zone_state_t s_zone_states[CONFIG_ALARM_MAX_ZONES + 1];
static uint32_t s_zone_debounce_counters[CONFIG_ALARM_MAX_ZONES + 1];
static SemaphoreHandle_t s_zone_mutex = NULL;

esp_err_t zone_manager_init(void)
{
    ESP_LOGI(TAG, "Initializing zone manager for %d zones", CONFIG_ALARM_MAX_ZONES);

    s_zone_mutex = xSemaphoreCreateMutex();
    if (!s_zone_mutex) {
        ESP_LOGE(TAG, "Failed to create zone mutex");
        return ESP_FAIL;
    }

    // Initialize all zones to default
    for (int i = 1; i <= CONFIG_ALARM_MAX_ZONES; i++) {
        s_zones[i] = (zone_config_t){
            .zone_id = i,
            .type = ZONE_TYPE_MAGNETIC,
            .response = ZONE_RESPONSE_DELAYED,
            .eol_mode = EOL_MODE_SINGLE_EOL,
            .eol_resistance = 4700,
            .debounce_ms = CONFIG_ALARM_ZONE_DEBOUNCE_MIN_MS,
            .enabled = false,
            .bypassed = false,
            .expansor_id = 0,
            .adc_channel = 0xFF,
            .gpio_pin = 0xFF
        };
        s_zone_states[i] = ZONE_STATE_UNKNOWN;
        s_zone_debounce_counters[i] = 0;
    }

    // Load zone configs from NVS
    zone_config_load_all();

    ESP_LOGI(TAG, "Zone manager initialized");
    return ESP_OK;
}

esp_err_t zone_manager_get_config(uint8_t zone_id, zone_config_t *config)
{
    if (zone_id == 0 || zone_id > CONFIG_ALARM_MAX_ZONES || !config) {
        return ESP_ERR_INVALID_ARG;
    }

    if (xSemaphoreTake(s_zone_mutex, pdMS_TO_TICKS(100)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }

    *config = s_zones[zone_id];
    xSemaphoreGive(s_zone_mutex);
    return ESP_OK;
}

esp_err_t zone_manager_update_config(uint8_t zone_id, const zone_config_t *config)
{
    if (zone_id == 0 || zone_id > CONFIG_ALARM_MAX_ZONES || !config) {
        return ESP_ERR_INVALID_ARG;
    }

    if (xSemaphoreTake(s_zone_mutex, pdMS_TO_TICKS(100)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }

    // Preserve zone_id
    zone_config_t new_config = *config;
    new_config.zone_id = zone_id;

    s_zones[zone_id] = new_config;
    xSemaphoreGive(s_zone_mutex);

    // Save to NVS
    zone_config_save(zone_id, &new_config);

    // Notify alarm core
    config_change_t change = {
        .type = CONFIG_CHANGE_ZONE_CONFIG,
        .id = zone_id,
        .data.zone_config = new_config
    };
    xQueueSend(g_config_change_queue, &change, 0);

    ESP_LOGI(TAG, "Zone %d config updated", zone_id);
    return ESP_OK;
}

esp_err_t zone_manager_set_enabled(uint8_t zone_id, bool enabled)
{
    if (zone_id == 0 || zone_id > CONFIG_ALARM_MAX_ZONES) {
        return ESP_ERR_INVALID_ARG;
    }

    if (xSemaphoreTake(s_zone_mutex, pdMS_TO_TICKS(100)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }

    bool changed = (s_zones[zone_id].enabled != enabled);
    s_zones[zone_id].enabled = enabled;
    xSemaphoreGive(s_zone_mutex);

    if (changed) {
        zone_config_save(zone_id, &s_zones[zone_id]);
        
        config_change_t change = {
            .type = CONFIG_CHANGE_ZONE_ENABLE,
            .id = zone_id,
            .data.zone_enable = { .enabled = enabled }
        };
        xQueueSend(g_config_change_queue, &change, 0);
    }

    return ESP_OK;
}

zone_state_t zone_manager_get_state(uint8_t zone_id)
{
    if (zone_id == 0 || zone_id > CONFIG_ALARM_MAX_ZONES) {
        return ZONE_STATE_UNKNOWN;
    }

    if (xSemaphoreTake(s_zone_mutex, pdMS_TO_TICKS(10)) == pdTRUE) {
        zone_state_t state = s_zone_states[zone_id];
        xSemaphoreGive(s_zone_mutex);
        return state;
    }
    return ZONE_STATE_UNKNOWN;
}

esp_err_t zone_manager_set_state(uint8_t zone_id, zone_state_t state)
{
    if (zone_id == 0 || zone_id > CONFIG_ALARM_MAX_ZONES) {
        return ESP_ERR_INVALID_ARG;
    }

    if (xSemaphoreTake(s_zone_mutex, pdMS_TO_TICKS(100)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }

    zone_state_t old_state = s_zone_states[zone_id];
    s_zone_states[zone_id] = state;
    xSemaphoreGive(s_zone_mutex);

    // If state changed, generate event
    if (old_state != state) {
        event_type_t event_type;
        switch (state) {
            case ZONE_STATE_ALARM:
                event_type = EVENT_ZONE_TRIGGER;
                break;
            case ZONE_STATE_TAMPER:
                event_type = EVENT_ZONE_TAMPER;
                break;
            case ZONE_STATE_FAULT:
                event_type = EVENT_ZONE_FAULT;
                break;
            case ZONE_STATE_NORMAL:
                event_type = EVENT_ZONE_RESTORE;
                break;
            default:
                event_type = EVENT_ZONE_TRIGGER;
                break;
        }

        alarm_event_t event = {
            .timestamp = rtc_get_unix_time(),
            .event_counter = log_buffer_get_event_counter(),
            .type = event_type,
            .zone_id = zone_id,
            .user_id = 0,
            .data = 0,
            .value = state
        };
        xQueueSend(g_alarm_event_queue, &event, 0);
    }

    return ESP_OK;
}

// EOL voltage to state decoding (called from expansor polling)
zone_state_t zone_decode_eol_voltage(uint8_t zone_id, float voltage_vcc_pct)
{
    zone_config_t config;
    if (zone_manager_get_config(zone_id, &config) != ESP_OK) {
        return ZONE_STATE_UNKNOWN;
    }

    if (config.eol_mode == EOL_MODE_NONE) {
        // Simple digital: assume voltage > 50% = open, < 50% = closed
        return (voltage_vcc_pct > 50.0f) ? ZONE_STATE_ALARM : ZONE_STATE_NORMAL;
    }

    if (config.eol_mode == EOL_MODE_SINGLE_EOL) {
        // Single EOL: 4 zones (SHORT, NORMAL, ALARM, FAULT)
        // Typical thresholds for 4k7 EOL with 4k7 pullup:
        // SHORT (Tamper): 0-10%
        // NORMAL (Closed): 40-60%
        // ALARM (Open): 80-95%
        // FAULT (Open circuit): >95%
        
        if (voltage_vcc_pct < 10.0f) {
            return ZONE_STATE_TAMPER;
        } else if (voltage_vcc_pct < 35.0f) {
            // Between short and normal - treat as tamper
            return ZONE_STATE_TAMPER;
        } else if (voltage_vcc_pct < 70.0f) {
            return ZONE_STATE_NORMAL;
        } else if (voltage_vcc_pct < 95.0f) {
            return ZONE_STATE_ALARM;
        } else {
            return ZONE_STATE_FAULT;
        }
    }

    if (config.eol_mode == EOL_MODE_DEOL) {
        // DEOL: 5 distinct levels
        // R1 in series, R2 parallel at sensor
        // Typical with R1=2k2, R2=2k2:
        // SHORT: ~0%
        // NORMAL (R1+R2): ~33%
        // ALARM (R1 only): ~50%
        // TAMPER (R2 only): ~66%
        // FAULT (Open): ~100%
        
        if (voltage_vcc_pct < 10.0f) {
            return ZONE_STATE_TAMPER; // Short
        } else if (voltage_vcc_pct < 25.0f) {
            return ZONE_STATE_NORMAL; // R1+R2 (closed)
        } else if (voltage_vcc_pct < 40.0f) {
            return ZONE_STATE_ALARM;  // R1 only (open)
        } else if (voltage_vcc_pct < 80.0f) {
            return ZONE_STATE_TAMPER; // R2 only (tamper)
        } else {
            return ZONE_STATE_FAULT;  // Open circuit
        }
    }

    return ZONE_STATE_UNKNOWN;
}

// Process ADC reading for a zone (with debouncing)
void zone_manager_process_adc_reading(uint8_t zone_id, float voltage_vcc_pct)
{
    zone_state_t new_state = zone_decode_eol_voltage(zone_id, voltage_vcc_pct);
    zone_state_t current_state = zone_manager_get_state(zone_id);
    zone_config_t config;
    zone_manager_get_config(zone_id, &config);

    // Debouncing
    if (new_state != current_state) {
        s_zone_debounce_counters[zone_id]++;
        uint32_t required = config.debounce_ms / CONFIG_ALARM_EXPANSOR_POLL_INTERVAL_MS;
        if (required == 0) required = 1;
        
        if (s_zone_debounce_counters[zone_id] >= required) {
            zone_manager_set_state(zone_id, new_state);
            s_zone_debounce_counters[zone_id] = 0;
        }
    } else {
        s_zone_debounce_counters[zone_id] = 0;
    }
}

// Get all zone states (for web API)
esp_err_t zone_manager_get_all_states(zone_state_t *states, uint8_t max_zones)
{
    if (!states || max_zones == 0) return ESP_ERR_INVALID_ARG;
    
    uint8_t count = (max_zones < CONFIG_ALARM_MAX_ZONES) ? max_zones : CONFIG_ALARM_MAX_ZONES;
    
    if (xSemaphoreTake(s_zone_mutex, pdMS_TO_TICKS(100)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    
    for (uint8_t i = 1; i <= count; i++) {
        states[i-1] = s_zone_states[i];
    }
    
    xSemaphoreGive(s_zone_mutex);
    return ESP_OK;
}

// Get all zone configs (for web API)
esp_err_t zone_manager_get_all_configs(zone_config_t *configs, uint8_t max_zones)
{
    if (!configs || max_zones == 0) return ESP_ERR_INVALID_ARG;
    
    uint8_t count = (max_zones < CONFIG_ALARM_MAX_ZONES) ? max_zones : CONFIG_ALARM_MAX_ZONES;
    
    if (xSemaphoreTake(s_zone_mutex, pdMS_TO_TICKS(100)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    
    for (uint8_t i = 1; i <= count; i++) {
        configs[i-1] = s_zones[i];
    }
    
    xSemaphoreGive(s_zone_mutex);
    return ESP_OK;
}

// Find zone by expansor and channel
int8_t zone_manager_find_by_expansor_channel(uint8_t expansor_id, uint8_t adc_channel)
{
    if (xSemaphoreTake(s_zone_mutex, pdMS_TO_TICKS(10)) != pdTRUE) {
        return -1;
    }
    
    for (int i = 1; i <= CONFIG_ALARM_MAX_ZONES; i++) {
        if (s_zones[i].enabled && 
            s_zones[i].expansor_id == expansor_id && 
            s_zones[i].adc_channel == adc_channel) {
            xSemaphoreGive(s_zone_mutex);
            return i;
        }
    }
    
    xSemaphoreGive(s_zone_mutex);
    return -1;
}

// Get enabled zone count
uint8_t zone_manager_get_enabled_count(void)
{
    uint8_t count = 0;
    if (xSemaphoreTake(s_zone_mutex, pdMS_TO_TICKS(10)) == pdTRUE) {
        for (int i = 1; i <= CONFIG_ALARM_MAX_ZONES; i++) {
            if (s_zones[i].enabled) count++;
        }
        xSemaphoreGive(s_zone_mutex);
    }
    return count;
}

// Validate zone configuration
esp_err_t zone_manager_validate_config(const zone_config_t *config)
{
    if (!config) return ESP_ERR_INVALID_ARG;
    if (config->zone_id == 0 || config->zone_id > CONFIG_ALARM_MAX_ZONES) return ESP_ERR_INVALID_ARG;
    
    // Validate EOL mode
    if (config->eol_mode > EOL_MODE_DEOL) return ESP_ERR_INVALID_ARG;
    
    // For EOL modes, validate resistance range
    if (config->eol_mode != EOL_MODE_NONE) {
        if (config->eol_resistance < 100 || config->eol_resistance > 100000) return ESP_ERR_INVALID_ARG;
    }
    
    if (config->debounce_ms < CONFIG_ALARM_ZONE_DEBOUNCE_MIN_MS || 
        config->debounce_ms > CONFIG_ALARM_ZONE_DEBOUNCE_MAX_MS) return ESP_ERR_INVALID_ARG;
    if (config->expansor_id > CONFIG_ALARM_MAX_EXPANSORS) return ESP_ERR_INVALID_ARG;
    if (config->adc_channel > 7 && config->adc_channel != 0xFF) return ESP_ERR_INVALID_ARG;
    if (config->gpio_pin > 48 && config->gpio_pin != 0xFF) return ESP_ERR_INVALID_ARG;
    
    // For expansor-based zones, ensure ADC channel is set
    if (config->expansor_id > 0 && config->eol_mode != EOL_MODE_NONE) {
        if (config->adc_channel > 7) return ESP_ERR_INVALID_ARG;
    }
    
    // For GPIO-based zones, ensure GPIO pin is set
    if (config->expansor_id == 0 && config->eol_mode == EOL_MODE_NONE) {
        if (config->gpio_pin > 48) return ESP_ERR_INVALID_ARG;
    }
    
    return ESP_OK;
}

// Restore bypass bitmap from NVS
esp_err_t zone_manager_restore_bypass_bitmap(uint8_t index, uint32_t bitmap)
{
    if (index >= 8) return ESP_ERR_INVALID_ARG;
    
    if (xSemaphoreTake(s_zone_mutex, pdMS_TO_TICKS(100)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    
    // Apply bypass bitmap to zones
    for (int i = 1; i <= CONFIG_ALARM_MAX_ZONES; i++) {
        uint32_t bit = (1u << ((i - 1) % 32));
        if (bitmap & bit) {
            s_zones[i].bypassed = true;
        }
    }
    
    xSemaphoreGive(s_zone_mutex);
    return ESP_OK;
}

// Get bypass bitmap for NVS storage
uint32_t zone_manager_get_bypass_bitmap(uint8_t index)
{
    if (index >= 8) return 0;
    
    uint32_t bitmap = 0;
    
    if (xSemaphoreTake(s_zone_mutex, pdMS_TO_TICKS(100)) != pdTRUE) {
        return 0;
    }
    
    for (int i = 1; i <= CONFIG_ALARM_MAX_ZONES; i++) {
        uint32_t bit = (1u << ((i - 1) % 32));
        if (s_zones[i].bypassed) {
            bitmap |= bit;
        }
    }
    
    xSemaphoreGive(s_zone_mutex);
    return bitmap;
}