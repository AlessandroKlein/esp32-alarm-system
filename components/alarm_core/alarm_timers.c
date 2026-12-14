/*
 * ESP32 Alarm System - Alarm Timers
 * FreeRTOS timer management for delays and timeouts
 */

#include "alarm_types.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/timers.h"

static const char *TAG = "alarm_timers";

static alarm_timers_t s_timers = {0};
static bool s_initialized = false;

esp_err_t alarm_timers_init(void)
{
    if (s_initialized) return ESP_OK;

    ESP_LOGI(TAG, "Initializing alarm timers");

    // All timers are created in alarm_state_machine_init()
    // This function just ensures they're ready
    s_initialized = true;
    return ESP_OK;
}

TimerHandle_t alarm_get_timer(alarm_timer_id_t id)
{
    switch (id) {
        case ALARM_TIMER_EXIT_DELAY:
            return s_timers.exit_delay_timer;
        case ALARM_TIMER_ENTRY_DELAY:
            return s_timers.entry_delay_timer;
        case ALARM_TIMER_SIREN_TIMEOUT:
            return s_timers.siren_timeout_timer;
        case ALARM_TIMER_LOCKOUT:
            return s_timers.lockout_timer;
        case ALARM_TIMER_AUTO_REARM:
            return s_timers.auto_rearm_timer;
        default:
            return NULL;
    }
}

bool alarm_is_timer_active(alarm_timer_id_t id)
{
    TimerHandle_t timer = alarm_get_timer(id);
    return timer && xTimerIsTimerActive(timer) == pdTRUE;
}

uint32_t alarm_get_timer_remaining(alarm_timer_id_t id)
{
    TimerHandle_t timer = alarm_get_timer(id);
    if (!timer) return 0;
    
    TickType_t remaining = xTimerGetExpiryTime(timer) - xTaskGetTickCount();
    if (remaining > 0x80000000) return 0; // Timer expired
    return (uint32_t)(remaining * portTICK_PERIOD_MS / 1000); // Return seconds
}

void alarm_set_timer_period(alarm_timer_id_t id, uint32_t period_ms)
{
    TimerHandle_t timer = alarm_get_timer(id);
    if (timer) {
        xTimerChangePeriod(timer, pdMS_TO_TICKS(period_ms), 0);
    }
}

void alarm_start_timer(alarm_timer_id_t id)
{
    TimerHandle_t timer = alarm_get_timer(id);
    if (timer) {
        xTimerStart(timer, 0);
    }
}

void alarm_stop_timer(alarm_timer_id_t id)
{
    TimerHandle_t timer = alarm_get_timer(id);
    if (timer) {
        xTimerStop(timer, 0);
    }
}

void alarm_reset_timer(alarm_timer_id_t id)
{
    TimerHandle_t timer = alarm_get_timer(id);
    if (timer) {
        xTimerReset(timer, 0);
    }
}