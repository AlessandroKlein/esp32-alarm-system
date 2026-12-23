/*
 * ESP32 Alarm System - Power Monitor
 * Mains/Battery voltage monitoring via ADC
 */

#include "power_monitor.h"
#include "expansor_spi.h"
#include "alarm_state_machine.h"
#include "log_buffer.h"
#include "alarm_types.h"
#include "esp_log.h"
#include "esp_adc_cal.h"
#include "config_master.h"
#include "rtc_abstraction.h"
#include "driver/gpio.h"
#include <math.h>

static const char *TAG = "pwr_mon";

static struct {
    bool initialized;
    uint8_t mains_adc_channel;
    uint8_t battery_adc_channel;
    uint8_t expansor_id;
    float battery_nominal_v;
    float battery_low_v;
    float battery_critical_v;
    float battery_capacity_ah;
    bool mains_present;
    float battery_voltage;
    float mains_voltage;
    int8_t last_mains_state; // -1=unknown, 0=lost, 1=present
} s_ctx = {0};

extern QueueHandle_t g_alarm_event_queue;
extern QueueHandle_t g_config_change_queue;
extern QueueHandle_t g_log_queue;

static void IRAM_ATTR power_mains_isr(void *arg);

esp_err_t power_monitor_init(void)
{
    ESP_LOGI(TAG, "Initializing power monitor");

    s_ctx.mains_adc_channel = CONFIG_ALARM_POWER_MAINS_ADC_CHANNEL;
    s_ctx.battery_adc_channel = CONFIG_ALARM_POWER_BATTERY_ADC_CHANNEL;
    // Config values are in 0.1V units, convert to float
    s_ctx.battery_nominal_v = CONFIG_ALARM_POWER_BATTERY_NOMINAL_V / 10.0f;
    s_ctx.battery_low_v = CONFIG_ALARM_POWER_BATTERY_LOW_V / 10.0f;
    s_ctx.battery_critical_v = CONFIG_ALARM_POWER_BATTERY_CRITICAL_V / 10.0f;
    s_ctx.battery_capacity_ah = CONFIG_ALARM_POWER_BATTERY_CAPACITY_AH / 10.0f;
    s_ctx.expansor_id = 0; // First ADC expansor
    s_ctx.last_mains_state = -1;
    s_ctx.mains_present = true;
    
    // If mains detect GPIO is configured, use it instead of ADC
    if (CONFIG_ALARM_POWER_MAINS_GPIO >= 0) {
        gpio_config_t io_conf = {
            .pin_bit_mask = (1ULL << (uint32_t)CONFIG_ALARM_POWER_MAINS_GPIO),
            .mode = GPIO_MODE_INPUT,
            .pull_up_en = GPIO_PULLUP_ENABLE,
            .pull_down_en = GPIO_PULLDOWN_DISABLE,
            .intr_type = GPIO_INTR_ANYEDGE,
        };
        gpio_config(&io_conf);
        gpio_install_isr_service(0);
        gpio_isr_handler_add(CONFIG_ALARM_POWER_MAINS_GPIO, power_mains_isr, NULL);
    }

    s_ctx.initialized = true;
    ESP_LOGI(TAG, "Power monitor initialized");
    return ESP_OK;
}

static void IRAM_ATTR power_mains_isr(void *arg);

static void IRAM_ATTR power_mains_isr(void *arg)
{
    // Signal task to check mains state
    // Could use task notification
}

void power_monitor_poll(void)
{
    if (!s_ctx.initialized) return;

    // Read battery voltage
    uint16_t raw_battery = 0;
    if (expansor_mcp3008_read_channel(s_ctx.expansor_id, s_ctx.battery_adc_channel, &raw_battery) == ESP_OK) {
        // Convert to voltage (assuming voltage divider: 100k/10k for 12V -> 1.09V at ADC)
        // ADC reference is 3.3V, 10-bit = 1024
        float divider_ratio = 11.0f; // (100k + 10k) / 10k
        s_ctx.battery_voltage = (raw_battery * 3.3f / 1023.0f) * divider_ratio;
    }

    // Read mains voltage (if using ADC)
    if (CONFIG_ALARM_POWER_MAINS_GPIO < 0) {
        uint16_t raw_mains = 0;
        if (expansor_mcp3008_read_channel(s_ctx.expansor_id, s_ctx.mains_adc_channel, &raw_mains) == ESP_OK) {
            // Mains detection via optocoupler or voltage divider
            // For optocoupler: high = mains present
            float voltage = raw_mains * 3.3f / 1023.0f;
            s_ctx.mains_voltage = voltage;
            
            bool mains_now = voltage > 1.5f; // Threshold
            
            if (mains_now != s_ctx.mains_present) {
                s_ctx.mains_present = mains_now;
                
                alarm_event_t event = {
                    .timestamp = rtc_get_unix_time(),
                    .event_counter = log_buffer_get_event_counter(),
                    .type = mains_now ? EVENT_POWER_MAINS_RESTORED : EVENT_POWER_MAINS_LOST,
                    .zone_id = 0,
                    .user_id = 0,
                    .data = 0,
                    .value = (int32_t)(s_ctx.mains_voltage * 100)
                };
                xQueueSend(g_alarm_event_queue, &event, 0);
                
                ESP_LOGW(TAG, "Mains %s (voltage: %.2fV)", mains_now ? "restored" : "lost", s_ctx.mains_voltage);
            }
        }
    } else {
        // GPIO-based mains detection
        bool mains_now = gpio_get_level(CONFIG_ALARM_POWER_MAINS_GPIO);
        if (mains_now != s_ctx.mains_present) {
            s_ctx.mains_present = mains_now;
            
            alarm_event_t event = {
                .timestamp = rtc_get_unix_time(),
                .event_counter = log_buffer_get_event_counter(),
                .type = mains_now ? EVENT_POWER_MAINS_RESTORED : EVENT_POWER_MAINS_LOST,
                .zone_id = 0,
                .user_id = 0,
                .data = 0,
                .value = 0
            };
            xQueueSend(g_alarm_event_queue, &event, 0);
        }
    }

    // Check battery levels
    if (s_ctx.battery_voltage > 0) {
        static bool low_reported = false;
        static bool critical_reported = false;
        
        if (s_ctx.battery_voltage <= s_ctx.battery_critical_v && !critical_reported) {
            alarm_event_t event = {
                .timestamp = rtc_get_unix_time(),
                .event_counter = log_buffer_get_event_counter(),
                .type = EVENT_POWER_BATTERY_CRITICAL,
                .zone_id = 0,
                .user_id = 0,
                .data = 0,
                .value = (int32_t)(s_ctx.battery_voltage * 100)
            };
            xQueueSend(g_alarm_event_queue, &event, 0);
            critical_reported = true;
            low_reported = true;
            ESP_LOGE(TAG, "BATTERY CRITICAL: %.2fV", s_ctx.battery_voltage);
        } else if (s_ctx.battery_voltage <= s_ctx.battery_low_v && !low_reported) {
            alarm_event_t event = {
                .timestamp = rtc_get_unix_time(),
                .event_counter = log_buffer_get_event_counter(),
                .type = EVENT_POWER_BATTERY_LOW,
                .zone_id = 0,
                .user_id = 0,
                .data = 0,
                .value = (int32_t)(s_ctx.battery_voltage * 100)
            };
            xQueueSend(g_alarm_event_queue, &event, 0);
            low_reported = true;
            ESP_LOGW(TAG, "BATTERY LOW: %.2fV", s_ctx.battery_voltage);
        } else if (s_ctx.battery_voltage > s_ctx.battery_low_v) {
            low_reported = false;
            critical_reported = false;
        }
    }
}

bool power_monitor_is_mains_present(void)
{
    return s_ctx.mains_present;
}

float power_monitor_get_battery_voltage(void)
{
    return s_ctx.battery_voltage;
}

float power_monitor_get_mains_voltage(void)
{
    return s_ctx.mains_voltage;
}

float power_monitor_estimate_runtime_hours(void)
{
    if (s_ctx.battery_voltage <= s_ctx.battery_critical_v) return 0.0f;
    
    // Very rough estimation based on capacity and voltage
    // Assumes linear discharge (not accurate but gives rough idea)
    float voltage_range = s_ctx.battery_nominal_v - s_ctx.battery_critical_v;
    float current_level = (s_ctx.battery_voltage - s_ctx.battery_critical_v) / voltage_range;
    
    // Typical alarm system draws 100-200mA idle, 1-2A in alarm
    float avg_current_a = 0.15f; // 150mA average
    
    return (s_ctx.battery_capacity_ah * current_level) / avg_current_a;
}

esp_err_t power_monitor_set_thresholds(float low_v, float critical_v)
{
    if (low_v <= critical_v || low_v >= s_ctx.battery_nominal_v) {
        return ESP_ERR_INVALID_ARG;
    }
    
    s_ctx.battery_low_v = low_v;
    s_ctx.battery_critical_v = critical_v;
    return ESP_OK;
}