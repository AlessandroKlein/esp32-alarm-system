/*
 * ESP32 Alarm System - Alarm State Machine
 * Core logic running on Core 1 (App Core)
 */

#include "alarm_state_machine.h"
#include "alarm_types.h"
#include "../../main/board_config.h"
#include "zone_manager.h"

extern QueueHandle_t g_alarm_event_queue;
extern QueueHandle_t g_config_change_queue;
extern QueueHandle_t g_log_queue;
#include "nvs_config.h"
#include "log_buffer.h"
#include "power_monitor.h"
#include "siren_control.h"
#include "rtc_abstraction.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/timers.h"
#include "freertos/semphr.h"
#include "config_master.h"
#include <string.h>

static const char *TAG = "alarm_sm";

// State machine context
static struct {
    alarm_state_t current_state;
    alarm_state_t previous_state;
    arm_mode_t armed_mode;
    bool force_armed;
    uint32_t exit_delay_sec;
    uint32_t entry_delay_sec;
    uint32_t siren_timeout_sec;
    uint32_t lockout_minutes;
    uint8_t failed_attempts;
    uint32_t lockout_until;
    alarm_timers_t timers;
    bool siren_active;
    uint32_t state_enter_time;
} s_ctx = {0};

// Forward declarations
static void exit_delay_callback(TimerHandle_t xTimer);
static void entry_delay_callback(TimerHandle_t xTimer);
static void siren_timeout_callback(TimerHandle_t xTimer);
static void lockout_callback(TimerHandle_t xTimer);
static void auto_rearm_callback(TimerHandle_t xTimer);
static void transition_to_state(alarm_state_t new_state);
static void log_state_change(alarm_state_t from, alarm_state_t to);
static bool check_all_zones_ready(void);
static void handle_zone_event_in_state(const alarm_event_t *event);

esp_err_t alarm_state_machine_init(void)
{
    ESP_LOGI(TAG, "Initializing alarm state machine");

    // Create timers
    s_ctx.timers.exit_delay_timer = xTimerCreate(
        "exit_delay", pdMS_TO_TICKS(1000), pdFALSE, (void*)0, exit_delay_callback);
    s_ctx.timers.entry_delay_timer = xTimerCreate(
        "entry_delay", pdMS_TO_TICKS(1000), pdFALSE, (void*)0, entry_delay_callback);
    s_ctx.timers.siren_timeout_timer = xTimerCreate(
        "siren_timeout", pdMS_TO_TICKS(1000), pdFALSE, (void*)0, siren_timeout_callback);
    s_ctx.timers.lockout_timer = xTimerCreate(
        "lockout", pdMS_TO_TICKS(60000), pdFALSE, (void*)0, lockout_callback);
    s_ctx.timers.auto_rearm_timer = xTimerCreate(
        "auto_rearm", pdMS_TO_TICKS(1000), pdFALSE, (void*)0, auto_rearm_callback);

    if (!s_ctx.timers.exit_delay_timer || !s_ctx.timers.entry_delay_timer ||
        !s_ctx.timers.siren_timeout_timer || !s_ctx.timers.lockout_timer ||
        !s_ctx.timers.auto_rearm_timer) {
        ESP_LOGE(TAG, "Failed to create timers");
        return ESP_FAIL;
    }

    // Load persisted state
    alarm_state_persist_t persist;
    if (nvs_load_alarm_state_persist(&persist) == ESP_OK) {
        s_ctx.current_state = persist.state;
        s_ctx.failed_attempts = persist.failed_attempts;
        s_ctx.lockout_until = persist.lockout_until;
        
        // Restore bypassed zones
        for (int i = 0; i < 8; i++) {
            zone_manager_restore_bypass_bitmap(i, persist.bypassed_zones_bitmap[i]);
        }

        // Check if lockout still active
        uint32_t now = rtc_get_unix_time();
        if (persist.lockout_until > now) {
            s_ctx.current_state = STATE_LOCKOUT;
            uint32_t remaining = persist.lockout_until - now;
            xTimerChangePeriod(s_ctx.timers.lockout_timer, pdMS_TO_TICKS(remaining * 1000), 0);
            xTimerStart(s_ctx.timers.lockout_timer, 0);
            ESP_LOGW(TAG, "Lockout active, %lu seconds remaining", remaining);
        }

        ESP_LOGI(TAG, "Restored state: %d, failed_attempts: %d", s_ctx.current_state, s_ctx.failed_attempts);
    } else {
        s_ctx.current_state = STATE_DISARMED;
    }

    s_ctx.previous_state = s_ctx.current_state;
    s_ctx.state_enter_time = rtc_get_unix_time();
    s_ctx.siren_active = false;

    // Apply default delays from Kconfig
    s_ctx.exit_delay_sec = CONFIG_ALARM_EXIT_DELAY_MIN; // Will be overridden by config
    s_ctx.entry_delay_sec = CONFIG_ALARM_ENTRY_DELAY_MIN;
    s_ctx.siren_timeout_sec = CONFIG_ALARM_SIREN_TIMEOUT_MIN;
    s_ctx.lockout_minutes = CONFIG_ALARM_LOCKOUT_DURATION_MIN;

    log_state_change(STATE_DISARMED, s_ctx.current_state);

    ESP_LOGI(TAG, "Alarm state machine initialized, state: %d", s_ctx.current_state);
    return ESP_OK;
}

void alarm_state_machine_tick(void)
{
    // Check lockout expiry
    if (s_ctx.current_state == STATE_LOCKOUT) {
        uint32_t now = rtc_get_unix_time();
        if (now >= s_ctx.lockout_until) {
            transition_to_state(STATE_DISARMED);
            s_ctx.failed_attempts = 0;
            nvs_save_failed_attempts(0);
        }
    }

    // Periodic state persistence (every 10 ticks = ~1 second)
    static uint32_t persist_counter = 0;
    if (++persist_counter >= 100) { // Every ~10 seconds at 100Hz
        persist_counter = 0;
        alarm_state_persist_t persist = {
            .magic = ALARM_STATE_MAGIC,
            .version = ALARM_STATE_VERSION,
            .state = s_ctx.current_state,
            .event_counter = log_buffer_get_event_counter(),
            .armed_timestamp = (s_ctx.current_state >= STATE_EXIT_DELAY && s_ctx.current_state <= STATE_TRIGGERED) 
                               ? s_ctx.state_enter_time : 0,
            .disarmed_timestamp = (s_ctx.current_state == STATE_DISARMED) ? s_ctx.state_enter_time : 0,
            .failed_attempts = s_ctx.failed_attempts,
            .lockout_until = s_ctx.lockout_until,
        };
        // Save bypass bitmap
        for (int i = 0; i < 8; i++) {
            persist.bypassed_zones_bitmap[i] = zone_manager_get_bypass_bitmap(i);
        }
        // Calculate CRC
        persist.crc16 = crc16_calculate((uint8_t*)&persist, sizeof(persist) - 2);
        nvs_save_alarm_state_persist(&persist);
    }
}

void alarm_state_machine_handle_event(const alarm_event_t *event)
{
    if (!event) return;

    // Handle lockout state - ignore most events
    if (s_ctx.current_state == STATE_LOCKOUT) {
        if (event->type == EVENT_KEYPAD_PIN_USED || event->type == EVENT_RF_REMOTE_USED 
            || event->type == EVENT_WIEGAND_CARD_USED) {
            // Log failed attempt during lockout
            log_buffer_write_entry(event);
        }
        return;
    }

    // Handle zone events based on current state
    if (event->type >= EVENT_ZONE_TRIGGER && event->type <= EVENT_ZONE_FAULT) {
        handle_zone_event_in_state(event);
    }

    // Handle user actions
    switch (event->type) {
        case EVENT_ARM:
            // Handled by alarm_arm()
            break;
        case EVENT_DISARM:
            // Handled by alarm_disarm()
            break;
        case EVENT_USER_ACTION:
            log_buffer_write_entry(event);
            break;
        case EVENT_POWER_MAINS_LOST:
        case EVENT_POWER_MAINS_RESTORED:
        case EVENT_POWER_BATTERY_LOW:
        case EVENT_POWER_BATTERY_CRITICAL:
            // Power events are logged but don't change alarm state directly
            log_buffer_write_entry(event);
            break;
        case EVENT_SIREN_TAMPER:
            if (s_ctx.current_state >= STATE_ARMED_AWAY) {
                alarm_trigger(0, EVENT_SIREN_TAMPER);
            }
            log_buffer_write_entry(event);
            break;
        default:
            log_buffer_write_entry(event);
            break;
    }
}

void alarm_state_machine_handle_config_change(const config_change_t *change)
{
    if (!change) return;

    switch (change->type) {
        case CONFIG_CHANGE_ZONE_BYPASS:
            zone_bypass(change->id, change->data.zone_bypass.bypassed);
            break;
        case CONFIG_CHANGE_ZONE_ENABLE:
            zone_manager_set_enabled(change->id, change->data.zone_enable.enabled);
            break;
        case CONFIG_CHANGE_ZONE_CONFIG:
            zone_manager_update_config(change->id, &change->data.zone_config);
            break;
        case CONFIG_CHANGE_SYSTEM:
            // Handle system config changes (delays, timeouts, etc.)
            if (change->data.system.key == 1) s_ctx.exit_delay_sec = change->data.system.value;
            else if (change->data.system.key == 2) s_ctx.entry_delay_sec = change->data.system.value;
            else if (change->data.system.key == 3) s_ctx.siren_timeout_sec = change->data.system.value;
            else if (change->data.system.key == 4) s_ctx.lockout_minutes = change->data.system.value;
            break;
        default:
            break;
    }
}

alarm_state_t alarm_get_state(void)
{
    return s_ctx.current_state;
}

esp_err_t alarm_arm(arm_mode_t mode, bool force)
{
    if (s_ctx.current_state == STATE_LOCKOUT) {
        ESP_LOGW(TAG, "Cannot arm: system in lockout");
        return ESP_ERR_INVALID_STATE;
    }

    if (s_ctx.current_state >= STATE_EXIT_DELAY) {
        ESP_LOGW(TAG, "Already armed or arming");
        return ESP_ERR_INVALID_STATE;
    }

    // Check if all zones are ready (unless force arm)
    if (!force && !check_all_zones_ready()) {
        ESP_LOGW(TAG, "Zones not ready, use force arm");
        return ESP_ERR_INVALID_STATE;
    }

    s_ctx.armed_mode = mode;
    s_ctx.force_armed = force;
    s_ctx.failed_attempts = 0;
    nvs_save_failed_attempts(0);

    transition_to_state(STATE_EXIT_DELAY);
    
    // Start exit delay timer
    alarm_start_exit_delay(s_ctx.exit_delay_sec);

    // Log arm event
    alarm_event_t event = {
        .timestamp = rtc_get_unix_time(),
        .event_counter = log_buffer_get_event_counter(),
        .type = EVENT_ARM,
        .zone_id = 0,
        .user_id = 0, // Would be passed in real implementation
        .data = mode,
        .value = force ? 1 : 0
    };
    log_buffer_write_entry(&event);

    ESP_LOGI(TAG, "Arming %s (force=%d), exit delay: %lu sec", 
             mode == ARM_MODE_AWAY ? "AWAY" : "STAY", force, s_ctx.exit_delay_sec);
    return ESP_OK;
}

esp_err_t alarm_disarm(uint8_t user_id, const uint8_t *pin_hash)
{
    if (s_ctx.current_state == STATE_LOCKOUT) {
        ESP_LOGW(TAG, "Cannot disarm: system in lockout");
        return ESP_ERR_INVALID_STATE;
    }

    // Verify PIN (would check against stored hash)
    // For now, assume valid if pin_hash provided
    bool pin_valid = (pin_hash != NULL);
    
    if (!pin_valid) {
        s_ctx.failed_attempts++;
        nvs_save_failed_attempts(s_ctx.failed_attempts);
        
        ESP_LOGW(TAG, "Invalid PIN, failed attempts: %d", s_ctx.failed_attempts);
        
        if (s_ctx.failed_attempts >= CONFIG_ALARM_LOCKOUT_ATTEMPTS) {
            alarm_start_lockout(s_ctx.lockout_minutes);
        }
        return ESP_ERR_INVALID_ARG;
    }

    // Valid PIN - disarm
    s_ctx.failed_attempts = 0;
    nvs_save_failed_attempts(0);

    // Cancel any active timers
    alarm_cancel_all_timers();

    // Stop siren if active
    if (s_ctx.siren_active) {
        alarm_siren_stop();
    }

    // Auto-unbypass if configured
#if CONFIG_ALARM_AUTO_UNBYPASS_ON_DISARM
    zone_unbypass_all();
#endif

    transition_to_state(STATE_DISARMED);

    // Log disarm event
    alarm_event_t event = {
        .timestamp = rtc_get_unix_time(),
        .event_counter = log_buffer_get_event_counter(),
        .type = EVENT_DISARM,
        .zone_id = 0,
        .user_id = user_id,
        .data = s_ctx.armed_mode,
        .value = s_ctx.force_armed ? 1 : 0
    };
    log_buffer_write_entry(&event);

    ESP_LOGI(TAG, "Disarmed by user %d", user_id);
    return ESP_OK;
}

esp_err_t alarm_trigger(uint8_t zone_id, event_type_t type)
{
    if (s_ctx.current_state == STATE_LOCKOUT) {
        return ESP_ERR_INVALID_STATE;
    }

    // If in entry delay, immediate trigger
    if (s_ctx.current_state == STATE_ENTRY_DELAY) {
        alarm_cancel_all_timers();
        transition_to_state(STATE_TRIGGERED);
    }
    // If in exit delay, trigger immediately
    else if (s_ctx.current_state == STATE_EXIT_DELAY) {
        alarm_cancel_all_timers();
        transition_to_state(STATE_TRIGGERED);
    }
    // If armed, trigger
    else if (s_ctx.current_state == STATE_ARMED_AWAY || s_ctx.current_state == STATE_ARMED_STAY) {
        transition_to_state(STATE_TRIGGERED);
    }
    // If disarmed, 24h zones still trigger
    else if (s_ctx.current_state == STATE_DISARMED) {
        // Check if zone is 24h type
        zone_config_t config;
        if (zone_manager_get_config(zone_id, &config) == ESP_OK) {
            if (config.response == ZONE_RESPONSE_24H || config.response == ZONE_RESPONSE_FIRE) {
                transition_to_state(STATE_TRIGGERED);
            }
        }
    }

    if (s_ctx.current_state == STATE_TRIGGERED) {
        // Check if zone is FIRE type for siren pattern
        zone_config_t config;
        bool is_fire = false;
        if (zone_manager_get_config(zone_id, &config) == ESP_OK) {
            is_fire = (config.response == ZONE_RESPONSE_FIRE);
        }
        
        // Start siren
        siren_control_start(is_fire ? SIREN_PATTERN_TEMPORAL3 : SIREN_PATTERN_CONTINUOUS);
        s_ctx.siren_active = true;
        alarm_start_siren_timeout(s_ctx.siren_timeout_sec);

        // Log trigger event
        alarm_event_t event = {
            .timestamp = rtc_get_unix_time(),
            .event_counter = log_buffer_get_event_counter(),
            .type = EVENT_ZONE_TRIGGER,
            .zone_id = zone_id,
            .user_id = 0,
            .data = type,
            .value = 0
        };
        log_buffer_write_entry(&event);

        ESP_LOGW(TAG, "ALARM TRIGGERED! Zone: %d, Type: %d", zone_id, type);
    }

    return ESP_OK;
}

void alarm_siren_stop(void)
{
    if (s_ctx.siren_active) {
        siren_control_stop();
        s_ctx.siren_active = false;
        xTimerStop(s_ctx.timers.siren_timeout_timer, 0);
        
        alarm_event_t event = {
            .timestamp = rtc_get_unix_time(),
            .event_counter = log_buffer_get_event_counter(),
            .type = EVENT_SIREN_STOP,
            .zone_id = 0,
            .user_id = 0,
            .data = 0,
            .value = 0
        };
        log_buffer_write_entry(&event);
    }
}

// Timer callbacks
static void exit_delay_callback(TimerHandle_t xTimer)
{
    if (s_ctx.current_state == STATE_EXIT_DELAY) {
        transition_to_state(s_ctx.armed_mode == ARM_MODE_AWAY ? STATE_ARMED_AWAY : STATE_ARMED_STAY);
        
        alarm_event_t event = {
            .timestamp = rtc_get_unix_time(),
            .event_counter = log_buffer_get_event_counter(),
            .type = EVENT_ARM,
            .zone_id = 0,
            .user_id = 0,
            .data = s_ctx.armed_mode,
            .value = 2 // Armed completed
        };
        log_buffer_write_entry(&event);
        
        ESP_LOGI(TAG, "Exit delay expired, now %s", 
                 s_ctx.armed_mode == ARM_MODE_AWAY ? "ARMED_AWAY" : "ARMED_STAY");
    }
}

static void entry_delay_callback(TimerHandle_t xTimer)
{
    if (s_ctx.current_state == STATE_ENTRY_DELAY) {
        // Entry delay expired without disarm - trigger alarm
        alarm_trigger(0, ZONE_RESPONSE_DELAYED);
    }
}

static void siren_timeout_callback(TimerHandle_t xTimer)
{
    if (s_ctx.siren_active) {
        alarm_siren_stop();
        
        alarm_event_t event = {
            .timestamp = rtc_get_unix_time(),
            .event_counter = log_buffer_get_event_counter(),
            .type = EVENT_SIREN_STOP,
            .zone_id = 0,
            .user_id = 0,
            .data = 1, // Timeout
            .value = 0
        };
        log_buffer_write_entry(&event);

#if CONFIG_ALARM_AUTO_REARM
        // Auto-rearm after siren timeout
        alarm_start_auto_rearm(10); // 10 second delay before rearm
#endif
    }
}

static void lockout_callback(TimerHandle_t xTimer)
{
    if (s_ctx.current_state == STATE_LOCKOUT) {
        transition_to_state(STATE_DISARMED);
        s_ctx.failed_attempts = 0;
        nvs_save_failed_attempts(0);
        
        alarm_event_t event = {
            .timestamp = rtc_get_unix_time(),
            .event_counter = log_buffer_get_event_counter(),
            .type = EVENT_LOCKOUT_END,
            .zone_id = 0,
            .user_id = 0,
            .data = 0,
            .value = 0
        };
        log_buffer_write_entry(&event);
        
        ESP_LOGI(TAG, "Lockout ended");
    }
}

static void auto_rearm_callback(TimerHandle_t xTimer)
{
    if (s_ctx.current_state == STATE_TRIGGERED && !s_ctx.siren_active) {
        // Re-arm in same mode
        s_ctx.failed_attempts = 0;
        transition_to_state(STATE_EXIT_DELAY);
        alarm_start_exit_delay(s_ctx.exit_delay_sec);
        
        alarm_event_t event = {
            .timestamp = rtc_get_unix_time(),
            .event_counter = log_buffer_get_event_counter(),
            .type = EVENT_AUTO_REARM,
            .zone_id = 0,
            .user_id = 0,
            .data = s_ctx.armed_mode,
            .value = 0
        };
        log_buffer_write_entry(&event);
        
        ESP_LOGI(TAG, "Auto-rearmed");
    }
}

// Timer start functions
void alarm_start_exit_delay(uint32_t seconds)
{
    s_ctx.exit_delay_sec = seconds;
    xTimerChangePeriod(s_ctx.timers.exit_delay_timer, pdMS_TO_TICKS(seconds * 1000), 0);
    xTimerStart(s_ctx.timers.exit_delay_timer, 0);
}

void alarm_start_entry_delay(uint32_t seconds)
{
    s_ctx.entry_delay_sec = seconds;
    xTimerChangePeriod(s_ctx.timers.entry_delay_timer, pdMS_TO_TICKS(seconds * 1000), 0);
    xTimerStart(s_ctx.timers.entry_delay_timer, 0);
}

void alarm_start_siren_timeout(uint32_t seconds)
{
    s_ctx.siren_timeout_sec = seconds;
    xTimerChangePeriod(s_ctx.timers.siren_timeout_timer, pdMS_TO_TICKS(seconds * 1000), 0);
    xTimerStart(s_ctx.timers.siren_timeout_timer, 0);
}

void alarm_start_lockout(uint32_t minutes)
{
    s_ctx.lockout_minutes = minutes;
    s_ctx.lockout_until = rtc_get_unix_time() + (minutes * 60);
    xTimerChangePeriod(s_ctx.timers.lockout_timer, pdMS_TO_TICKS(minutes * 60 * 1000), 0);
    xTimerStart(s_ctx.timers.lockout_timer, 0);
    transition_to_state(STATE_LOCKOUT);
    
    alarm_event_t event = {
        .timestamp = rtc_get_unix_time(),
        .event_counter = log_buffer_get_event_counter(),
        .type = EVENT_LOCKOUT_START,
        .zone_id = 0,
        .user_id = 0,
        .data = minutes,
        .value = s_ctx.failed_attempts
    };
    log_buffer_write_entry(&event);
    
    ESP_LOGW(TAG, "LOCKOUT started for %lu minutes", minutes);
}

void alarm_start_auto_rearm(uint32_t seconds)
{
    xTimerChangePeriod(s_ctx.timers.auto_rearm_timer, pdMS_TO_TICKS(seconds * 1000), 0);
    xTimerStart(s_ctx.timers.auto_rearm_timer, 0);
}

void alarm_cancel_all_timers(void)
{
    xTimerStop(s_ctx.timers.exit_delay_timer, 0);
    xTimerStop(s_ctx.timers.entry_delay_timer, 0);
    xTimerStop(s_ctx.timers.siren_timeout_timer, 0);
    xTimerStop(s_ctx.timers.lockout_timer, 0);
    xTimerStop(s_ctx.timers.auto_rearm_timer, 0);
}

// State transition
static void transition_to_state(alarm_state_t new_state)
{
    if (s_ctx.current_state == new_state) return;
    
    s_ctx.previous_state = s_ctx.current_state;
    s_ctx.current_state = new_state;
    s_ctx.state_enter_time = rtc_get_unix_time();
    
    log_state_change(s_ctx.previous_state, new_state);
    
    // Notify Core 0 of state change
    alarm_event_t event = {
        .timestamp = s_ctx.state_enter_time,
        .event_counter = log_buffer_get_event_counter(),
        .type = EVENT_STATE_CHANGE,
        .zone_id = 0,
        .user_id = 0,
        .data = new_state,
        .value = s_ctx.previous_state
    };
    xQueueSend(g_alarm_event_queue, &event, 0);
}

static void log_state_change(alarm_state_t from, alarm_state_t to)
{
    const char *state_names[] = {
        "DISARMED", "EXIT_DELAY", "ARMED_AWAY", "ARMED_STAY", 
        "ENTRY_DELAY", "TRIGGERED", "LOCKOUT"
    };
    ESP_LOGI(TAG, "State: %s -> %s", 
             from < 7 ? state_names[from] : "UNKNOWN",
             to < 7 ? state_names[to] : "UNKNOWN");
}

// Check if all enabled, non-bypassed zones are normal
static bool check_all_zones_ready(void)
{
    uint8_t max_zones = CONFIG_ALARM_MAX_ZONES;
    for (uint8_t i = 1; i <= max_zones; i++) {
        zone_config_t config;
        if (zone_manager_get_config(i, &config) != ESP_OK) continue;
        if (!config.enabled || config.bypassed) continue;
        
        zone_state_t state = zone_manager_get_state(i);
        if (state != ZONE_STATE_NORMAL) {
            ESP_LOGW(TAG, "Zone %d not ready: state=%d", i, state);
            return false;
        }
    }
    return true;
}

// Handle zone event based on current state and zone response
static void handle_zone_event_in_state(const alarm_event_t *event)
{
    zone_config_t config;
    if (zone_manager_get_config(event->zone_id, &config) != ESP_OK) {
        return;
    }

    if (!config.enabled || config.bypassed) {
        // Log but don't trigger
        log_buffer_write_entry(event);
        return;
    }

    zone_state_t zone_state = (zone_state_t)event->value;
    zone_response_t response = zone_get_effective_response(event->zone_id, s_ctx.current_state);
    
    bool should_trigger = zone_should_trigger(event->zone_id, s_ctx.current_state, zone_state);
    
    if (should_trigger) {
        alarm_trigger(event->zone_id, response);
    } else {
        // Log zone event without triggering alarm
        log_buffer_write_entry(event);
    }
}

// Simple CRC16 for persistence validation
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