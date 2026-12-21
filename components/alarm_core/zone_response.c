/*
 * ESP32 Alarm System - Zone Response Logic
 * Determines how zones behave in different alarm states
 */

#include "alarm_types.h"
#include "zone_manager.h"
#include "esp_log.h"

static const char *TAG = "zone_response";

// Zone response matrix: [state][response] -> should_trigger
// State order: DISARMED, EXIT_DELAY, ARMED_AWAY, ARMED_STAY, ENTRY_DELAY, TRIGGERED, LOCKOUT
// Response order: INSTANT, DELAYED, FOLLOWER, 24H, PERIMETER, INTERIOR, DAY_NIGHT, FIRE, MEDICAL, KEYPAD

static const bool s_response_matrix[7][10] = {
    // DISARMED
    {
        false,  // INSTANT
        false,  // DELAYED
        false,  // FOLLOWER
        true,   // 24H
        false,  // PERIMETER
        false,  // INTERIOR
        false,  // DAY_NIGHT (day mode)
        true,   // FIRE
        true,   // MEDICAL
        false   // KEYPAD
    },
    // EXIT_DELAY
    {
        false,  // INSTANT
        false,  // DELAYED
        false,  // FOLLOWER
        true,   // 24H
        false,  // PERIMETER
        false,  // INTERIOR
        false,  // DAY_NIGHT
        true,   // FIRE
        true,   // MEDICAL
        false   // KEYPAD
    },
    // ARMED_AWAY
    {
        true,   // INSTANT
        false,  // DELAYED -> ENTRY_DELAY
        false,  // FOLLOWER -> ENTRY_DELAY
        true,   // 24H
        true,   // PERIMETER
        true,   // INTERIOR
        true,   // DAY_NIGHT (night mode assumed when armed)
        true,   // FIRE
        true,   // MEDICAL
        false   // KEYPAD
    },
    // ARMED_STAY
    {
        false,  // INSTANT (interior ignored in stay)
        false,  // DELAYED -> ENTRY_DELAY
        false,  // FOLLOWER (ignored in stay)
        true,   // 24H
        true,   // PERIMETER
        false,  // INTERIOR (ignored in stay)
        false,  // DAY_NIGHT
        true,   // FIRE
        true,   // MEDICAL
        false   // KEYPAD
    },
    // ENTRY_DELAY
    {
        true,   // INSTANT
        true,   // DELAYED -> TRIGGER
        true,   // FOLLOWER -> TRIGGER
        true,   // 24H
        true,   // PERIMETER
        true,   // INTERIOR
        true,   // DAY_NIGHT
        true,   // FIRE
        true,   // MEDICAL
        false   // KEYPAD
    },
    // TRIGGERED
    {
        true,   // INSTANT
        true,   // DELAYED
        true,   // FOLLOWER
        true,   // 24H
        true,   // PERIMETER
        true,   // INTERIOR
        true,   // DAY_NIGHT
        true,   // FIRE
        true,   // MEDICAL
        false   // KEYPAD
    },
    // LOCKOUT
    {
        false,  // INSTANT
        false,  // DELAYED
        false,  // FOLLOWER
        true,   // 24H (still active)
        false,  // PERIMETER
        false,  // INTERIOR
        false,  // DAY_NIGHT
        true,   // FIRE
        true,   // MEDICAL
        false   // KEYPAD
    }
};

zone_response_t zone_get_effective_response(uint8_t zone_id, alarm_state_t state)
{
    zone_config_t config;
    if (zone_manager_get_config(zone_id, &config) != ESP_OK) {
        return ZONE_RESPONSE_INSTANT;
    }

    // Special handling for DAY_NIGHT zones
    if (config.response == ZONE_RESPONSE_DAY_NIGHT) {
        // Check time of day (simplified - would use RTC)
        // For now, assume night when armed
        if (state >= STATE_EXIT_DELAY && state <= STATE_TRIGGERED) {
            return ZONE_RESPONSE_INSTANT; // Night mode
        }
        return ZONE_RESPONSE_INSTANT; // Day mode - log only (handled in matrix)
    }

    return config.response;
}

bool zone_should_trigger(uint8_t zone_id, alarm_state_t state, zone_state_t zone_state)
{
    if (zone_state == ZONE_STATE_NORMAL) {
        return false; // Normal state never triggers
    }

    // Tamper and fault always trigger if zone is armed/monitored
    if (zone_state == ZONE_STATE_TAMPER || zone_state == ZONE_STATE_FAULT) {
        zone_config_t config;
        if (zone_manager_get_config(zone_id, &config) == ESP_OK) {
            if (config.enabled && !config.bypassed) {
                // 24H zones always trigger on tamper/fault
                if (config.response == ZONE_RESPONSE_24H || 
                    config.response == ZONE_RESPONSE_FIRE ||
                    config.response == ZONE_RESPONSE_MEDICAL) {
                    return true;
                }
                // Other zones trigger on tamper/fault when armed
                if (state >= STATE_EXIT_DELAY && state <= STATE_TRIGGERED) {
                    return true;
                }
            }
        }
        return false;
    }

    // Alarm state (open circuit)
    if (zone_state == ZONE_STATE_ALARM) {
        zone_response_t response = zone_get_effective_response(zone_id, state);
        
        // Check matrix
        if (state < 7 && response < 10) {
            return s_response_matrix[state][response];
        }
    }

    return false;
}

// Get human-readable response name
const char *zone_response_to_string(zone_response_t response)
{
    static const char *names[] = {
        "INSTANT", "DELAYED", "FOLLOWER", "24H", "PERIMETER",
        "INTERIOR", "DAY_NIGHT", "FIRE", "MEDICAL", "KEYPAD"
    };
    if (response < 10) return names[response];
    return "UNKNOWN";
}

// Get human-readable zone state name
const char *zone_state_to_string(zone_state_t state)
{
    static const char *names[] = {
        "NORMAL", "ALARM", "TAMPER", "FAULT", "UNKNOWN"
    };
    if (state < 5) return names[state];
    return "UNKNOWN";
}

// Get human-readable alarm state name
const char *alarm_state_to_string(alarm_state_t state)
{
    static const char *names[] = {
        "DISARMED", "EXIT_DELAY", "ARMED_AWAY", "ARMED_STAY",
        "ENTRY_DELAY", "TRIGGERED", "LOCKOUT"
    };
    if (state < 7) return names[state];
    return "UNKNOWN";
}

// Get human-readable zone type name
const char *zone_type_to_string(zone_type_t type)
{
    static const char *names[] = {
        "UNKNOWN", "PIR", "MAGNETIC", "GLASS_BREAK", "SMOKE", "HEAT",
        "PANIC", "TAMPER", "WATER", "GAS", "VIBRATION", "BEAM",
        "KEYPAD", "RF", "WIEGAND", "CUSTOM"
    };
    if (type <= 14) return names[type];
    return "UNKNOWN";
}

// Get human-readable EOL mode name
const char *eol_mode_to_string(eol_mode_t mode)
{
    static const char *names[] = { "NONE", "SINGLE_EOL", "DEOL" };
    if (mode < 3) return names[mode];
    return "UNKNOWN";
}