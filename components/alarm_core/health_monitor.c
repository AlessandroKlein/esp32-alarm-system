/*
 * ESP32 Alarm System - Health Monitor & Watchdog
 * Task watchdog, stack monitoring, brownout detection
 */

#include "health_monitor.h"
#include "alarm_types.h"
#include "log_buffer.h"
#include "rtc_abstraction.h"
#include "esp_log.h"
#include "esp_task_wdt.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include <string.h>

// External declarations
extern QueueHandle_t g_alarm_event_queue;

static const char *TAG = "health";

// Forward declaration
void health_monitor_task(void *pvParameters);

static struct {
    bool initialized;
    TaskHandle_t monitor_task;
    uint32_t check_interval_ms;
    uint32_t min_free_heap;
    uint32_t task_wdt_timeout_ms;
    bool brownout_enabled;
} s_ctx = {0};

// Task list for monitoring (statically allocated max)
#define MAX_MONITORED_TASKS 16
static TaskHandle_t s_monitored_tasks[MAX_MONITORED_TASKS];
static char s_task_names[MAX_MONITORED_TASKS][16];
static int s_task_count = 0;

esp_err_t health_monitor_init(void)
{
    ESP_LOGI(TAG, "Initializing health monitor");

    s_ctx.check_interval_ms = 5000;
    s_ctx.min_free_heap = 10240; // 10KB minimum
    s_ctx.task_wdt_timeout_ms = CONFIG_ESP_TASK_WDT_TIMEOUT_S * 1000;
    s_ctx.brownout_enabled = true;

    // Enable Task Watchdog Timer (already done in sdkconfig)
    // ESP_ERROR_CHECK(esp_task_wdt_init(CONFIG_ESP_TASK_WDT_TIMEOUT_S, true));
    // ESP_ERROR_CHECK(esp_task_wdt_add(NULL)); // Add current task

    // Brownout detector is enabled in sdkconfig

    // Create monitoring task
    xTaskCreatePinnedToCore(health_monitor_task, "health_mon", 4096, NULL, 
                           configMAX_PRIORITIES - 3, &s_ctx.monitor_task, 0);

    s_ctx.initialized = true;
    ESP_LOGI(TAG, "Health monitor initialized");
    return ESP_OK;
}

esp_err_t health_monitor_register_task(TaskHandle_t task, const char *name)
{
    if (s_task_count >= MAX_MONITORED_TASKS) {
        ESP_LOGW(TAG, "Max monitored tasks reached");
        return ESP_ERR_NO_MEM;
    }
    
    s_monitored_tasks[s_task_count] = task;
    strncpy(s_task_names[s_task_count], name ? name : "unknown", 15);
    s_task_names[s_task_count][15] = '\0';
    s_task_count++;
    
    ESP_LOGD(TAG, "Registered task for monitoring: %s", s_task_names[s_task_count - 1]);
    return ESP_OK;
}

void health_monitor_task(void *pvParameters)
{
    ESP_LOGI(TAG, "Health monitor task started");
    
    TickType_t last_wake = xTaskGetTickCount();
    
    while (1) {
        vTaskDelayUntil(&last_wake, pdMS_TO_TICKS(s_ctx.check_interval_ms));
        
        // Check heap
        uint32_t free_heap = esp_get_free_heap_size();
        uint32_t min_heap = esp_get_minimum_free_heap_size();
        
        if (free_heap < s_ctx.min_free_heap) {
            ESP_LOGW(TAG, "Low heap: %lu bytes (min: %lu)", free_heap, min_heap);
            
            // Generate system event
            alarm_event_t event = {
                .timestamp = rtc_get_unix_time(),
                .event_counter = log_buffer_get_event_counter(),
                .type = EVENT_SYSTEM_ERROR,
                .zone_id = 0,
                .user_id = 0,
                .data = 1, // Low heap
                .value = free_heap
            };
            xQueueSend(g_alarm_event_queue, &event, 0);
        }
        
        // Check monitored tasks
        for (int i = 0; i < s_task_count; i++) {
            if (s_monitored_tasks[i]) {
                UBaseType_t stack_hwm = uxTaskGetStackHighWaterMark(s_monitored_tasks[i]);
                
                if (stack_hwm < 512) { // Less than 512 words (2KB) remaining
                    ESP_LOGW(TAG, "Task '%s' stack low: %u words remaining", 
                             s_task_names[i], stack_hwm);
                    
                    alarm_event_t event = {
                        .timestamp = rtc_get_unix_time(),
                        .event_counter = log_buffer_get_event_counter(),
                        .type = EVENT_SYSTEM_ERROR,
                        .zone_id = 0,
                        .user_id = 0,
                        .data = 2, // Low stack
                        .value = (int32_t)stack_hwm
                    };
                    // Add task name to data somehow...
                    xQueueSend(g_alarm_event_queue, &event, 0);
                }
                
                // Check if task is still alive (not suspended/deleted)
                eTaskState state = eTaskGetState(s_monitored_tasks[i]);
                if (state == eDeleted || state == eSuspended) {
                    ESP_LOGE(TAG, "Task '%s' in unexpected state: %d", s_task_names[i], state);
                }
            }
        }
        
        // Feed task watchdog
        esp_task_wdt_reset();
        
        // Log periodic health status
        static uint32_t log_counter = 0;
        if (++log_counter >= 12) { // Every minute at 5s interval
            log_counter = 0;
            ESP_LOGI(TAG, "Health: heap=%lu/%lu, tasks=%d", free_heap, min_heap, s_task_count);
        }
    }
}

esp_err_t health_monitor_feed_watchdog(void)
{
    return esp_task_wdt_reset();
}

esp_err_t health_monitor_check_all(void)
{
    // Force immediate check
    return ESP_OK;
}

void health_monitor_print_task_list(void)
{
    ESP_LOGI(TAG, "=== Task List ===");
    for (int i = 0; i < s_task_count; i++) {
        if (s_monitored_tasks[i]) {
            UBaseType_t hwm = uxTaskGetStackHighWaterMark(s_monitored_tasks[i]);
            eTaskState state = eTaskGetState(s_monitored_tasks[i]);
            const char *state_str[] = {"Running", "Ready", "Blocked", "Suspended", "Deleted"};
            ESP_LOGI(TAG, "  %s: stack_hwm=%u, state=%s", 
                     s_task_names[i], hwm, state_str[state]);
        }
    }
    
    // Print all tasks
    TaskStatus_t *tasks = malloc(uxTaskGetNumberOfTasks() * sizeof(TaskStatus_t));
    if (tasks) {
        UBaseType_t count = uxTaskGetSystemState(tasks, uxTaskGetNumberOfTasks(), NULL);
        for (UBaseType_t i = 0; i < count; i++) {
            if (tasks[i].usStackHighWaterMark < 1024) {
                ESP_LOGW(TAG, "  %s: stack_hwm=%u (LOW)", 
                         tasks[i].pcTaskName, tasks[i].usStackHighWaterMark);
            }
        }
        free(tasks);
    }
}

bool health_monitor_is_healthy(void)
{
    uint32_t free_heap = esp_get_free_heap_size();
    if (free_heap < s_ctx.min_free_heap) return false;
    
    for (int i = 0; i < s_task_count; i++) {
        if (s_monitored_tasks[i]) {
            UBaseType_t hwm = uxTaskGetStackHighWaterMark(s_monitored_tasks[i]);
            if (hwm < 256) return false;
        }
    }
    
    return true;
}

uint32_t health_monitor_get_min_free_heap(void)
{
    return esp_get_minimum_free_heap_size();
}

uint32_t health_monitor_get_current_free_heap(void)
{
    return esp_get_free_heap_size();
}