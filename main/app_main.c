/*
 * ESP32 Alarm System - Main Entry Point
 * Dual-core architecture: Core 1 (Alarm Critical), Core 0 (Network/Storage)
 */

#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_system.h"
#include "esp_log.h"
#include "esp_err.h"
#include "nvs_flash.h"
#include "esp_timer.h"
#include "driver/gpio.h"

#include "alarm_state_machine.h"
#include "zone_manager.h"
#include "nvs_config.h"
#include "log_buffer.h"
#include "rtc_abstraction.h"
#include "power_monitor.h"
#include "web_server.h"
#include "mqtt_ha.h"
#include "expansor_spi.h"
#include "can_bus.h"
#include "rs485_modbus.h"
#include "rf_433.h"
#include "wiegand.h"
#include "board_config.h"

static const char *TAG = "app_main";

// Inter-core queues
QueueHandle_t g_alarm_event_queue = NULL;      // Core 1 -> Core 0: zone events, state changes
QueueHandle_t g_config_change_queue = NULL;    // Core 0 -> Core 1: config updates
QueueHandle_t g_log_queue = NULL;              // Core 1 -> Core 0: log entries

// Core handles
static TaskHandle_t s_core1_alarm_task = NULL;
static TaskHandle_t s_core1_sensor_poll_task = NULL;
static TaskHandle_t s_core1_watchdog_task = NULL;
static TaskHandle_t s_core0_network_task = NULL;
static TaskHandle_t s_core0_web_server_task = NULL;
static TaskHandle_t s_core0_storage_task = NULL;
static TaskHandle_t s_core0_rtc_sync_task = NULL;

// System state
alarm_state_t g_alarm_state = STATE_DISARMED;
SemaphoreHandle_t g_alarm_state_mutex = NULL;

esp_err_t core1_task_init(void);
esp_err_t core0_task_init(void);
void core1_alarm_task(void *pvParameters);
void core1_sensor_poll_task(void *pvParameters);
void core1_watchdog_task(void *pvParameters);
void core0_network_task(void *pvParameters);
void core0_web_server_task(void *pvParameters);
void core0_storage_task(void *pvParameters);
void core0_rtc_sync_task(void *pvParameters);

void app_main(void)
{
    ESP_LOGI(TAG, "Starting ESP32 Alarm System");
    ESP_LOGI(TAG, "IDF Version: %s", esp_get_idf_version());
    ESP_LOGI(TAG, "Chip: %s", CONFIG_IDF_TARGET);
    ESP_LOGI(TAG, "Free Heap: %zu bytes", esp_get_free_heap_size());

    // Initialize NVS
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "NVS partition truncated, erasing...");
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // Create inter-core queues
    g_alarm_event_queue = xQueueCreate(32, sizeof(alarm_event_t));
    g_config_change_queue = xQueueCreate(16, sizeof(config_change_t));
    g_log_queue = xQueueCreate(64, sizeof(log_entry_t));
    
    if (!g_alarm_event_queue || !g_config_change_queue || !g_log_queue) {
        ESP_LOGE(TAG, "Failed to create inter-core queues");
        abort();
    }

    // Create mutex for alarm state
    g_alarm_state_mutex = xSemaphoreCreateMutex();
    if (!g_alarm_state_mutex) {
        ESP_LOGE(TAG, "Failed to create alarm state mutex");
        abort();
    }

    // Initialize storage (NVS + LittleFS)
    ESP_ERROR_CHECK(nvs_config_init());
    ESP_ERROR_CHECK(log_buffer_init());

    // Load saved alarm state from NVS
    alarm_state_t saved_state;
    if (nvs_load_alarm_state(&saved_state) == ESP_OK) {
        g_alarm_state = saved_state;
        ESP_LOGI(TAG, "Restored alarm state: %d", g_alarm_state);
    } else {
        ESP_LOGW(TAG, "No saved state found, starting DISARMED");
        g_alarm_state = STATE_DISARMED;
    }

    // Initialize RTC
    ESP_ERROR_CHECK(rtc_init());
    
    // Initialize power monitoring
    ESP_ERROR_CHECK(power_monitor_init());

    // Initialize expansor SPI
    ESP_ERROR_CHECK(expansor_spi_init());

    // Initialize sensor interface (zones)
    ESP_ERROR_CHECK(zone_manager_init());

    // Initialize communication protocols
#if CONFIG_ALARM_HAS_CAN
    ESP_ERROR_CHECK(can_bus_init());
#endif

#if CONFIG_ALARM_HAS_RS485
    ESP_ERROR_CHECK(rs485_modbus_init());
#endif

#if CONFIG_ALARM_HAS_RF
    ESP_ERROR_CHECK(rf_433_init());
#endif

#if CONFIG_ALARM_HAS_WIEGAND
    ESP_ERROR_CHECK(wiegand_init());
#endif

    // Initialize alarm state machine
    ESP_ERROR_CHECK(alarm_state_machine_init());

    // Start Core 1 tasks (Alarm Critical - App Core)
    ESP_ERROR_CHECK(core1_task_init());

    // Start Core 0 tasks (Network/Storage - Pro Core)
    ESP_ERROR_CHECK(core0_task_init());

    ESP_LOGI(TAG, "All tasks started. System ready.");
    
    // Main task can monitor or just sleep
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(10000));
        ESP_LOGI(TAG, "System running - State: %d, Free heap: %zu", 
                 g_alarm_state, esp_get_free_heap_size());
    }
}

esp_err_t core1_task_init(void)
{
    BaseType_t ret;

    // Alarm Task - Highest priority on Core 1
    ret = xTaskCreatePinnedToCore(
        core1_alarm_task,
        "alarm_task",
        8192,
        NULL,
        configMAX_PRIORITIES - 1,
        &s_core1_alarm_task,
        1  // Core 1 (App Core)
    );
    if (ret != pdPASS) {
        ESP_LOGE(TAG, "Failed to create alarm_task");
        return ESP_FAIL;
    }

    // Sensor Poll Task - High priority on Core 1
    ret = xTaskCreatePinnedToCore(
        core1_sensor_poll_task,
        "sensor_poll",
        6144,
        NULL,
        configMAX_PRIORITIES - 2,
        &s_core1_sensor_poll_task,
        1
    );
    if (ret != pdPASS) {
        ESP_LOGE(TAG, "Failed to create sensor_poll_task");
        return ESP_FAIL;
    }

    // Watchdog Task - High priority on Core 1
    ret = xTaskCreatePinnedToCore(
        core1_watchdog_task,
        "watchdog",
        4096,
        NULL,
        configMAX_PRIORITIES - 1,
        &s_core1_watchdog_task,
        1
    );
    if (ret != pdPASS) {
        ESP_LOGE(TAG, "Failed to create watchdog_task");
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "Core 1 tasks started");
    return ESP_OK;
}

esp_err_t core0_task_init(void)
{
    BaseType_t ret;

    // Network Task - Normal priority on Core 0
    ret = xTaskCreatePinnedToCore(
        core0_network_task,
        "network_task",
        8192,
        NULL,
        configMAX_PRIORITIES - 4,
        &s_core0_network_task,
        0  // Core 0 (Pro Core)
    );
    if (ret != pdPASS) {
        ESP_LOGE(TAG, "Failed to create network_task");
        return ESP_FAIL;
    }

    // Web Server Task - Normal priority on Core 0
    ret = xTaskCreatePinnedToCore(
        core0_web_server_task,
        "web_server",
        12288,
        NULL,
        configMAX_PRIORITIES - 4,
        &s_core0_web_server_task,
        0
    );
    if (ret != pdPASS) {
        ESP_LOGE(TAG, "Failed to create web_server_task");
        return ESP_FAIL;
    }

    // Storage Task - Low priority on Core 0
    ret = xTaskCreatePinnedToCore(
        core0_storage_task,
        "storage_task",
        6144,
        NULL,
        configMAX_PRIORITIES - 5,
        &s_core0_storage_task,
        0
    );
    if (ret != pdPASS) {
        ESP_LOGE(TAG, "Failed to create storage_task");
        return ESP_FAIL;
    }

    // RTC Sync Task - Low priority on Core 0
    ret = xTaskCreatePinnedToCore(
        core0_rtc_sync_task,
        "rtc_sync",
        4096,
        NULL,
        configMAX_PRIORITIES - 6,
        &s_core0_rtc_sync_task,
        0
    );
    if (ret != pdPASS) {
        ESP_LOGE(TAG, "Failed to create rtc_sync_task");
        return ESP_FAIL;
    }

    ESP_LOGI(TAG, "Core 0 tasks started");
    return ESP_OK;
}

// Core 1: Alarm State Machine Task
void core1_alarm_task(void *pvParameters)
{
    ESP_LOGI(TAG, "Alarm task started on Core %d", xPortGetCoreID());
    
    alarm_event_t event;
    TickType_t last_wake = xTaskGetTickCount();
    const TickType_t period = pdMS_TO_TICKS(10); // 100Hz loop

    while (1) {
        // Check for config changes from Core 0
        config_change_t config_change;
        if (xQueueReceive(g_config_change_queue, &config_change, 0) == pdTRUE) {
            alarm_state_machine_handle_config_change(&config_change);
        }

        // Check for zone events (from ISRs, expansor polling, comm protocols)
        while (xQueueReceive(g_alarm_event_queue, &event, 0) == pdTRUE) {
            alarm_state_machine_handle_event(&event);
            
            // Forward to Core 0 for logging/MQTT
            xQueueSend(g_log_queue, &event, 0);
        }

        // Run state machine tick
        alarm_state_machine_tick();

        // Feed task watchdog
        esp_task_wdt_reset();

        // Periodic timing
        vTaskDelayUntil(&last_wake, period);
    }
}

// Core 1: Sensor Polling Task
void core1_sensor_poll_task(void *pvParameters)
{
    ESP_LOGI(TAG, "Sensor poll task started on Core %d", xPortGetCoreID());
    
    TickType_t last_wake = xTaskGetTickCount();
    const TickType_t period = pdMS_TO_TICKS(CONFIG_ALARM_EXPANSOR_POLL_INTERVAL_MS);

    while (1) {
        // Poll expansors for zone states
        expansor_spi_poll_all();

        // Poll CAN bus sensors
#if CONFIG_ALARM_HAS_CAN
        can_bus_poll();
#endif

        // Poll RS-485 sensors
#if CONFIG_ALARM_HAS_RS485
        rs485_modbus_poll();
#endif

        // Feed task watchdog
        esp_task_wdt_reset();

        vTaskDelayUntil(&last_wake, period);
    }
}

// Core 1: Watchdog Task
void core1_watchdog_task(void *pvParameters)
{
    ESP_LOGI(TAG, "Watchdog task started on Core %d", xPortGetCoreID());
    
    const TickType_t period = pdMS_TO_TICKS(5000);

    while (1) {
        // Check task health
        UBaseType_t alarm_stack = uxTaskGetStackHighWaterMark(s_core1_alarm_task);
        UBaseType_t sensor_stack = uxTaskGetStackHighWaterMark(s_core1_sensor_poll_task);
        
        if (alarm_stack < 512 || sensor_stack < 512) {
            ESP_LOGW(TAG, "Core 1 stack low: alarm=%u, sensor=%u", alarm_stack, sensor_stack);
        }

        // Check for stuck tasks (could add more sophisticated monitoring)
        
        esp_task_wdt_reset();
        vTaskDelay(period);
    }
}

// Core 0: Network Task (Ethernet, WiFi, MQTT, NTP)
void core0_network_task(void *pvParameters)
{
    ESP_LOGI(TAG, "Network task started on Core %d", xPortGetCoreID());
    
    // Initialize Ethernet
#if CONFIG_ALARM_HAS_ETHERNET
    // Ethernet init would go here
    ESP_LOGI(TAG, "Ethernet initialized");
#endif

    // Initialize WiFi (if enabled)
#if CONFIG_ALARM_HAS_WIFI
    // WiFi init would go here
    ESP_LOGI(TAG, "WiFi initialized");
#endif

    // Initialize MQTT
    ESP_ERROR_CHECK(mqtt_ha_init());

    // Initialize NTP
    // ntp_init();

    TickType_t last_wake = xTaskGetTickCount();
    const TickType_t period = pdMS_TO_TICKS(1000);

    while (1) {
        // Process MQTT
        mqtt_ha_process();

        // Check network connectivity
        // Handle reconnections

        esp_task_wdt_reset();
        vTaskDelayUntil(&last_wake, period);
    }
}

// Core 0: Web Server Task
void core0_web_server_task(void *pvParameters)
{
    ESP_LOGI(TAG, "Web server task started on Core %d", xPortGetCoreID());
    
    ESP_ERROR_CHECK(web_server_start());

    TickType_t last_wake = xTaskGetTickCount();
    const TickType_t period = pdMS_TO_TICKS(100);

    while (1) {
        // Web server runs in its own task via httpd
        // This task can handle WebSocket messages, cleanup, etc.
        
        esp_task_wdt_reset();
        vTaskDelayUntil(&last_wake, period);
    }
}

// Core 0: Storage Task (Logging, Config Backup)
void core0_storage_task(void *pvParameters)
{
    ESP_LOGI(TAG, "Storage task started on Core %d", xPortGetCoreID());
    
    TickType_t last_wake = xTaskGetTickCount();
    const TickType_t period = pdMS_TO_TICKS(5000);

    while (1) {
        // Process log queue from Core 1
        log_entry_t entry;
        while (xQueueReceive(g_log_queue, &entry, 0) == pdTRUE) {
            log_buffer_write(&entry);
        }

        // Periodic log flush/rotation
        log_buffer_maintain();

        // Config backup check
        config_manager_periodic_backup();

        esp_task_wdt_reset();
        vTaskDelayUntil(&last_wake, period);
    }
}

// Core 0: RTC Sync Task
void core0_rtc_sync_task(void *pvParameters)
{
    ESP_LOGI(TAG, "RTC sync task started on Core %d", xPortGetCoreID());
    
    // Initial sync
    rtc_sync_ntp();

    TickType_t last_wake = xTaskGetTickCount();
    const TickType_t period = pdMS_TO_TICKS(CONFIG_ALARM_RTC_SYNC_INTERVAL_HOURS * 3600 * 1000);

    while (1) {
        rtc_sync_ntp();
        
        esp_task_wdt_reset();
        vTaskDelayUntil(&last_wake, period);
    }
}