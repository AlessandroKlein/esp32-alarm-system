/*
 * ESP32 Alarm System - Siren Control
 * PWM-based siren patterns and tamper monitoring
 */

#include "siren_control.h"
#include "esp_log.h"
#include "driver/ledc.h"
#include "driver/gpio.h"
#include "expansor_spi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "config_master.h"
static const char *TAG = "siren";

static void siren_task(void *pvParameters);

#define SIREN_GPIO            CONFIG_ALARM_SIREN_GPIO
#define SIREN_PWM_FREQ_HZ     CONFIG_ALARM_SIREN_PWM_FREQ_HZ
#define SIREN_PWM_CHANNEL     LEDC_CHANNEL_0
#define SIREN_PWM_TIMER       LEDC_TIMER_0
#define SIREN_PWM_MODE        LEDC_LOW_SPEED_MODE
#define SIREN_PWM_RESOLUTION  LEDC_TIMER_13_BIT  // 8192 levels

#define SIREN_TAMPER_ADC_CH   CONFIG_ALARM_SIREN_TAMPER_ADC_CHANNEL

// Siren patterns
typedef struct {
    uint32_t on_ms;
    uint32_t off_ms;
} siren_pattern_step_t;

static const siren_pattern_step_t s_pattern_continuous[] = {
    {0xFFFFFFFF, 0}  // Always on
};

static const siren_pattern_step_t s_pattern_pulsed[] = {
    {500, 500}  // 1 Hz
};

static const siren_pattern_step_t s_pattern_temporal3[] = {
    {500, 500},  // 3 pulses
    {500, 500},
    {500, 1500}, // Long pause
    {0, 0}       // End marker
};

static struct {
    bool initialized;
    bool active;
    bool tamper_detected;
    uint8_t pattern;
    TaskHandle_t task;
    uint32_t timeout_ms;
} s_ctx = {0};

static const siren_pattern_step_t *s_current_pattern = NULL;
static size_t s_pattern_index = 0;

esp_err_t siren_control_init(void)
{
    ESP_LOGI(TAG, "Initializing siren control");

    // Configure LEDC timer
    ledc_timer_config_t timer_conf = {
        .speed_mode = SIREN_PWM_MODE,
        .duty_resolution = SIREN_PWM_RESOLUTION,
        .timer_num = SIREN_PWM_TIMER,
        .freq_hz = SIREN_PWM_FREQ_HZ,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    ESP_ERROR_CHECK(ledc_timer_config(&timer_conf));

    // Configure LEDC channel
    ledc_channel_config_t channel_conf = {
        .gpio_num = SIREN_GPIO,
        .speed_mode = SIREN_PWM_MODE,
        .channel = SIREN_PWM_CHANNEL,
        .intr_type = LEDC_INTR_DISABLE,
        .timer_sel = SIREN_PWM_TIMER,
        .duty = 0,
        .hpoint = 0,
    };
    ESP_ERROR_CHECK(ledc_channel_config(&channel_conf));

    // Configure tamper ADC if enabled
    if (SIREN_TAMPER_ADC_CH >= 0) {
        // Would configure ADC channel on expansor
    }

    s_ctx.initialized = true;
    s_ctx.active = false;
    s_ctx.tamper_detected = false;
    
    ESP_LOGI(TAG, "Siren initialized on GPIO %d", SIREN_GPIO);
    return ESP_OK;
}

esp_err_t siren_control_start(siren_pattern_t pattern)
{
    if (!s_ctx.initialized) return ESP_ERR_INVALID_STATE;
    if (s_ctx.active) return ESP_OK; // Already active
    
    s_ctx.pattern = pattern;
    s_ctx.active = true;
    s_ctx.tamper_detected = false;
    s_pattern_index = 0;
    
    switch (pattern) {
        case SIREN_PATTERN_CONTINUOUS:
            s_current_pattern = s_pattern_continuous;
            break;
        case SIREN_PATTERN_PULSED:
            s_current_pattern = s_pattern_pulsed;
            break;
        case SIREN_PATTERN_TEMPORAL3:
            s_current_pattern = s_pattern_temporal3;
            break;
        default:
            s_current_pattern = s_pattern_continuous;
            break;
    }
    
    // Start siren task
    if (!s_ctx.task) {
        xTaskCreate(siren_task, "siren", 4096, NULL, configMAX_PRIORITIES - 2, &s_ctx.task);
    }
    
    ESP_LOGI(TAG, "Siren started with pattern %d", pattern);
    return ESP_OK;
}

esp_err_t siren_control_stop(void)
{
    if (!s_ctx.active) return ESP_OK;
    
    s_ctx.active = false;
    
    // Turn off PWM
    ledc_set_duty(SIREN_PWM_MODE, SIREN_PWM_CHANNEL, 0);
    ledc_update_duty(SIREN_PWM_MODE, SIREN_PWM_CHANNEL);
    
    // Wait for task to finish
    if (s_ctx.task) {
        vTaskDelay(pdMS_TO_TICKS(100));
    }
    
    ESP_LOGI(TAG, "Siren stopped");
    return ESP_OK;
}

void siren_task(void *pvParameters)
{
    while (s_ctx.active) {
        if (!s_current_pattern) {
            // Continuous
            ledc_set_duty(SIREN_PWM_MODE, SIREN_PWM_CHANNEL, 4096); // 50% duty
            ledc_update_duty(SIREN_PWM_MODE, SIREN_PWM_CHANNEL);
            vTaskDelay(pdMS_TO_TICKS(100));
            continue;
        }
        
        const siren_pattern_step_t *step = &s_current_pattern[s_pattern_index];
        
        if (step->on_ms == 0 && step->off_ms == 0) {
            // End of pattern, restart
            s_pattern_index = 0;
            continue;
        }
        
        // ON period
        if (step->on_ms > 0) {
            ledc_set_duty(SIREN_PWM_MODE, SIREN_PWM_CHANNEL, 4096); // 50% duty
            ledc_update_duty(SIREN_PWM_MODE, SIREN_PWM_CHANNEL);
            vTaskDelay(pdMS_TO_TICKS(step->on_ms));
        }
        
        if (!s_ctx.active) break;
        
        // OFF period
        if (step->off_ms > 0) {
            ledc_set_duty(SIREN_PWM_MODE, SIREN_PWM_CHANNEL, 0);
            ledc_update_duty(SIREN_PWM_MODE, SIREN_PWM_CHANNEL);
            vTaskDelay(pdMS_TO_TICKS(step->off_ms));
        }
        
        if (!s_ctx.active) break;
        
        s_pattern_index++;
    }
    
    // Ensure off
    ledc_set_duty(SIREN_PWM_MODE, SIREN_PWM_CHANNEL, 0);
    ledc_update_duty(SIREN_PWM_MODE, SIREN_PWM_CHANNEL);
    s_ctx.task = NULL;
    vTaskDelete(NULL);
}

esp_err_t siren_control_set_timeout(uint32_t timeout_ms)
{
    s_ctx.timeout_ms = timeout_ms;
    return ESP_OK;
}

bool siren_control_is_active(void)
{
    return s_ctx.active;
}

bool siren_control_check_tamper(void)
{
    if (SIREN_TAMPER_ADC_CH < 0) return false;
    
    // Read ADC and check if current draw is abnormal
    // This would be implemented based on hardware design
    return s_ctx.tamper_detected;
}

void siren_control_poll_tamper(void)
{
    if (SIREN_TAMPER_ADC_CH < 0) return;
    
    // Read ADC value from expansor
    // Check if voltage drop indicates tamper (short) or open circuit
    // This is hardware-dependent
}