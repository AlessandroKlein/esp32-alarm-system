/*
 * ESP32 Alarm System - Bypass Manager
 * Zone bypass and force arm functionality
 */

#include "alarm_types.h"
#include "zone_manager.h"
#include "nvs_config.h"
#include "log_buffer.h"
#include "esp_log.h"
#include <string.h>

static const char *TAG = "bypass_mgr";

// Bypass bitmap (8 * 32 = 256 zones max)
static uint32_t s_bypass_bitmap[8] = {0};

esp_err_t zone_bypass(uint8_t zone_id, bool bypass)
{
    if (zone_id == 0 || zone_id > CONFIG_ALARM_MAX_ZONES) {
        return ESP_ERR_INVALID_ARG;
    }

    uint8_t index = (zone_id - 1) / 32;
    uint8_t bit = (zone_id - 1) % 32;

    if (bypass) {
        s_bypass_bitmap[index] |= (1 << bit);
        ESP_LOGI(TAG, "Zone %d bypassed", zone_id);
    } else {
        s_bypass_bitmap[index] &= ~(1 << bit);
        ESP_LOGI(TAG, "Zone %d unbypassed", zone_id);
    }

    // Log event
    alarm_event_t event = {
        .timestamp = rtc_get_unix_time(),
        .event_counter = log_buffer_get_event_counter(),
        .type = bypass ? EVENT_BYPASS : EVENT_UNBYPASS,
        .zone_id = zone_id,
        .user_id = 0, // Would be passed in real implementation
        .data = 0,
        .value = 0
    };
    log_buffer_write_entry(&event);

    // Persist bypass state
    nvs_save_bypass_bitmap(index, s_bypass_bitmap[index]);

    return ESP_OK;
}

bool zone_is_bypassed(uint8_t zone_id)
{
    if (zone_id == 0 || zone_id > CONFIG_ALARM_MAX_ZONES) {
        return false;
    }

    uint8_t index = (zone_id - 1) / 32;
    uint8_t bit = (zone_id - 1) % 32;

    return (s_bypass_bitmap[index] & (1 << bit)) != 0;
}

void zone_unbypass_all(void)
{
    memset(s_bypass_bitmap, 0, sizeof(s_bypass_bitmap));
    
    // Persist
    for (int i = 0; i < 8; i++) {
        nvs_save_bypass_bitmap(i, 0);
    }

    ESP_LOGI(TAG, "All zones unbypassed");
}

uint32_t zone_get_bypass_bitmap(uint8_t index)
{
    if (index < 8) {
        return s_bypass_bitmap[index];
    }
    return 0;
}

void zone_manager_restore_bypass_bitmap(uint8_t index, uint32_t bitmap)
{
    if (index < 8) {
        s_bypass_bitmap[index] = bitmap;
    }
}

// Force arm - arm with bypassed zones
esp_err_t alarm_force_arm(arm_mode_t mode)
{
    ESP_LOGW(TAG, "Force arm requested (mode: %d)", mode);
    
    // Log force arm event
    alarm_event_t event = {
        .timestamp = rtc_get_unix_time(),
        .event_counter = log_buffer_get_event_counter(),
        .type = EVENT_FORCE_ARM,
        .zone_id = 0,
        .user_id = 0,
        .data = mode,
        .value = 0
    };
    log_buffer_write_entry(&event);

    return alarm_arm(mode, true);
}

// Get count of bypassed zones
uint8_t zone_get_bypassed_count(void)
{
    uint8_t count = 0;
    for (int i = 0; i < 8; i++) {
        uint32_t bitmap = s_bypass_bitmap[i];
        while (bitmap) {
            count++;
            bitmap &= (bitmap - 1); // Clear lowest set bit
        }
    }
    return count;
}

// Get list of bypassed zone IDs
uint8_t zone_get_bypassed_list(uint8_t *list, uint8_t max_count)
{
    uint8_t count = 0;
    for (uint8_t zone_id = 1; zone_id <= CONFIG_ALARM_MAX_ZONES && count < max_count; zone_id++) {
        if (zone_is_bypassed(zone_id)) {
            list[count++] = zone_id;
        }
    }
    return count;
}