/*
 * ESP32 Alarm System - Wiegand Interface Driver
 * Supports 26/34/37/42/50-bit formats, keypad Wiegand
 */

#include "wiegand.h"
#include "alarm_types.h"
#include "nvs_config.h"
#include "log_buffer.h"
#include "esp_log.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "config_master.h"
#include "esp_timer.h"
#include "esp_task_wdt.h"
#include "rtc_abstraction.h"
#include <string.h>

static const char *TAG = "wiegand";

// Forward declarations
static void IRAM_ATTR wiegand_d0_isr(void *arg);
static void IRAM_ATTR wiegand_d1_isr(void *arg);
static void wiegand_task(void *pvParameters);
static void wiegand_process_card(void);
static void wiegand_process_keypad(void);

/* --- Teclados Wiegand --- */
static void wiegand_keypad_task(void *pvParameters);
static void wiegand_keypad_process_event(uint8_t device_id, const uint8_t *bits, uint8_t bit_count);
static bool wiegand_keypad_is_rfid_format(uint8_t bit_count);
static bool wiegand_keypad_is_fingerprint_format(uint8_t bit_count);

// Wiegand format definitions
typedef struct s_wiegand_format {
    uint8_t total_bits;
    uint8_t facility_start;
    uint8_t facility_len;
    uint8_t card_start;
    uint8_t card_len;
    uint8_t parity_bits[4]; // positions of parity bits
    const char *name;
} wiegand_format_t;

static bool wiegand_verify_parity(const wiegand_format_t *fmt);

static const wiegand_format_t s_formats[] = {
    {26, 1, 8, 9, 16, {0, 25, 0, 0}, "Wiegand-26"},
    {34, 1, 16, 17, 16, {0, 33, 0, 0}, "Wiegand-34"},
    {37, 1, 16, 17, 20, {0, 36, 0, 0}, "HID-37 (Corporate 1000)"},
    {42, 1, 16, 17, 24, {0, 41, 0, 0}, "Wiegand-42"},
    {50, 1, 24, 25, 24, {0, 49, 0, 0}, "Wiegand-50"},
};

extern QueueHandle_t g_alarm_event_queue;

#define WIEGAND_D0_GPIO       CONFIG_ALARM_WIEGAND_D0_GPIO
#define WIEGAND_D1_GPIO       CONFIG_ALARM_WIEGAND_D1_GPIO
#define WIEGAND_MAX_BITS      CONFIG_ALARM_WIEGAND_MAX_BITS
#define WIEGAND_GAP_MS        CONFIG_ALARM_WIEGAND_GAP_MS

#define WIEGAND_QUEUE_SIZE    16
#define WIEGAND_MAX_PULSE_US  5000  // Max pulse width
#define WIEGAND_MIN_GAP_US    500   // Min inter-bit gap

#define WIEGAND_MAX_KEYPADS   8
#define WIEGAND_KEYPAD_QUEUE_SIZE 16

static QueueHandle_t s_wiegand_queue = NULL;
static TaskHandle_t s_wiegand_task = NULL;
static bool s_initialized = false;

/* --- Estado de teclados Wiegand --- */
static wiegand_keypad_info_t s_keypads[WIEGAND_MAX_KEYPADS] = {0};
static uint8_t s_keypad_count = 0;
static QueueHandle_t s_keypad_queue = NULL;
static TaskHandle_t s_keypad_task = NULL;
static bool s_keypad_task_running = false;

/* --- Estado de traductor de nivel --- */
static level_shifter_t s_level_shifter_type = LEVEL_SHIFTER_NONE;
static bool s_level_shifter_configured = false;

// Bit buffer for assembling cards
typedef struct {
    uint8_t bits[64];
    uint8_t bit_count;
    uint32_t last_pulse_time;
    bool d0_last;
    bool d1_last;
} wiegand_buffer_t;

static wiegand_buffer_t s_buffer = {0};

static void IRAM_ATTR wiegand_d0_isr(void *arg)
{
    BaseType_t higher_priority = pdFALSE;
    uint32_t now = esp_timer_get_time();
    
    // Record bit 0
    if (s_buffer.bit_count < WIEGAND_MAX_BITS) {
        s_buffer.bits[s_buffer.bit_count] = 0;
        s_buffer.bit_count++;
    }
    s_buffer.last_pulse_time = now;
    
    // Notify task
    if (s_wiegand_task) {
        vTaskNotifyGiveFromISR(s_wiegand_task, &higher_priority);
    }
    portYIELD_FROM_ISR(higher_priority);
}

static void IRAM_ATTR wiegand_d1_isr(void *arg)
{
    BaseType_t higher_priority = pdFALSE;
    uint32_t now = esp_timer_get_time();
    
    // Record bit 1
    if (s_buffer.bit_count < WIEGAND_MAX_BITS) {
        s_buffer.bits[s_buffer.bit_count] = 1;
        s_buffer.bit_count++;
    }
    s_buffer.last_pulse_time = now;
    
    // Notify task
    if (s_wiegand_task) {
        vTaskNotifyGiveFromISR(s_wiegand_task, &higher_priority);
    }
    portYIELD_FROM_ISR(higher_priority);
}

esp_err_t wiegand_init(void)
{
    ESP_LOGI(TAG, "Initializing Wiegand interface");

    // Configure GPIOs
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << WIEGAND_D0_GPIO) | (1ULL << WIEGAND_D1_GPIO),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_NEGEDGE, // Wiegand pulses are active low
    };
    esp_err_t ret = gpio_config(&io_conf);
    if (ret != ESP_OK) return ret;

    // Install ISR service
    gpio_install_isr_service(0);
    
    // Add ISR handlers
    gpio_isr_handler_add(WIEGAND_D0_GPIO, wiegand_d0_isr, NULL);
    gpio_isr_handler_add(WIEGAND_D1_GPIO, wiegand_d1_isr, NULL);

    // Create queue
    s_wiegand_queue = xQueueCreate(WIEGAND_QUEUE_SIZE, sizeof(wiegand_card_data_t));
    if (!s_wiegand_queue) return ESP_FAIL;

    // Create processing task
    xTaskCreatePinnedToCore(wiegand_task, "wiegand", 4096, NULL,
                           configMAX_PRIORITIES - 2, &s_wiegand_task, 1);

    s_initialized = true;
    ESP_LOGI(TAG, "Wiegand initialized on D0=GPIO%d, D1=GPIO%d", 
             WIEGAND_D0_GPIO, WIEGAND_D1_GPIO);
    return ESP_OK;
}

static void wiegand_task(void *pvParameters)
{
    ESP_LOGI(TAG, "Wiegand task started");
    
    while (1) {
        // Wait for bit arrival
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(WIEGAND_GAP_MS));
        
        // Check if gap timeout occurred (card read complete)
        uint32_t now = esp_timer_get_time();
        if (s_buffer.bit_count > 0 && (now - s_buffer.last_pulse_time) >= (WIEGAND_GAP_MS * 1000)) {
            // Process complete card
            wiegand_process_card();
        }
        
        esp_task_wdt_reset();
    }
}

static void wiegand_process_card(void)
{
    if (s_buffer.bit_count < 26) {
        // Too few bits, ignore
        ESP_LOGD(TAG, "Wiegand: too few bits (%d)", s_buffer.bit_count);
        s_buffer.bit_count = 0;
        return;
    }

    // Determine format
    const wiegand_format_t *fmt = NULL;
    for (int i = 0; i < sizeof(s_formats)/sizeof(s_formats[0]); i++) {
        if (s_formats[i].total_bits == s_buffer.bit_count) {
            fmt = &s_formats[i];
            break;
        }
    }

    if (!fmt) {
        // Try to match closest format
        for (int i = 0; i < sizeof(s_formats)/sizeof(s_formats[0]); i++) {
            if (s_formats[i].total_bits >= s_buffer.bit_count) {
                fmt = &s_formats[i];
                break;
            }
        }
    }

    if (!fmt) {
        ESP_LOGW(TAG, "Wiegand: unknown format (%d bits)", s_buffer.bit_count);
        s_buffer.bit_count = 0;
        return;
    }

    // Verify parity if format supports it
    if (!wiegand_verify_parity(fmt)) {
        ESP_LOGW(TAG, "Wiegand: parity check failed for %s", fmt->name);
        // Still process but log warning
    }

    // Extract facility code and card number
    uint32_t facility_code = 0;
    uint32_t card_number = 0;
    
    if (fmt->facility_len > 0 && fmt->facility_len <= 32) {
        for (int i = 0; i < fmt->facility_len; i++) {
            int bit_pos = fmt->facility_start + i - 1; // 1-based to 0-based
            if (bit_pos >= 0 && bit_pos < s_buffer.bit_count) {
                facility_code = (facility_code << 1) | s_buffer.bits[bit_pos];
            }
        }
    }
    
    if (fmt->card_len > 0 && fmt->card_len <= 32) {
        for (int i = 0; i < fmt->card_len; i++) {
            int bit_pos = fmt->card_start + i - 1;
            if (bit_pos >= 0 && bit_pos < s_buffer.bit_count) {
                card_number = (card_number << 1) | s_buffer.bits[bit_pos];
            }
        }
    }

    // Build UID
    uint8_t uid[8] = {0};
    uint8_t uid_len = 0;
    
    // Pack facility code and card number into UID
    if (fmt->total_bits <= 32) {
        uint32_t combined = (facility_code << fmt->card_len) | card_number;
        uid[0] = (combined >> 24) & 0xFF;
        uid[1] = (combined >> 16) & 0xFF;
        uid[2] = (combined >> 8) & 0xFF;
        uid[3] = combined & 0xFF;
        uid_len = 4;
    } else {
        // For longer formats, pack more bytes
        // Simplified - just use card number for now
        uid[0] = (card_number >> 24) & 0xFF;
        uid[1] = (card_number >> 16) & 0xFF;
        uid[2] = (card_number >> 8) & 0xFF;
        uid[3] = card_number & 0xFF;
        uid[4] = (facility_code >> 24) & 0xFF;
        uid[5] = (facility_code >> 16) & 0xFF;
        uid[6] = (facility_code >> 8) & 0xFF;
        uid[7] = facility_code & 0xFF;
        uid_len = 8;
    }

    // Check keypad Wiegand (4-bit bursts)
    if (s_buffer.bit_count == 4 || s_buffer.bit_count == 8) {
        wiegand_process_keypad();
        s_buffer.bit_count = 0;
        return;
    }

    // Look up enrolled card
    for (int i = 1; i <= CONFIG_ALARM_MAX_WIEGAND_CARDS; i++) {
        wiegand_card_config_t card;
        if (nvs_load_wiegand_card(i, &card) != ESP_OK || !card.enabled) continue;
        
        if (card.uid_len == uid_len && memcmp(card.uid, uid, uid_len) == 0) {
            // Card matched!
            ESP_LOGI(TAG, "Wiegand card matched: ID=%d, format=%s, facility=%lu, card=%lu",
                     i, fmt->name, facility_code, card_number);
            
            // Update last used
            card.last_used = rtc_get_unix_time();
            
            // Anti-passback check
            bool access_granted = true;
            if (card.anti_passback) {
                // Check if card is already "inside"
                if (card.inside) {
                    ESP_LOGW(TAG, "Anti-passback violation: card %d already inside", i);
                    access_granted = false;
                } else {
                    card.inside = true;
                }
            }
            
            nvs_save_wiegand_card(i, &card);
            
            // Generate event
            wiegand_card_data_t card_data = {
                .card_id = i,
                .format = fmt->total_bits,
                .facility_code = facility_code,
                .card_number = card_number,
                .user_id = card.user_id,
                .access_granted = access_granted,
                .uid_len = uid_len,
            };
            memcpy(card_data.uid, uid, uid_len);
            
            xQueueSend(s_wiegand_queue, &card_data, 0);
            
            // Also send to alarm core
            alarm_event_t event = {
                .timestamp = rtc_get_unix_time(),
                .event_counter = log_buffer_get_event_counter(),
                .type = access_granted ? EVENT_WIEGAND_CARD_USED : EVENT_USER_ACTION,
                .zone_id = 0,
                .user_id = card.user_id,
                .data = i,
                .value = access_granted ? 1 : 0
            };
            xQueueSend(g_alarm_event_queue, &event, 0);
            
            // If authorized user, disarm
            if (access_granted && card.user_id > 0) {
                // Check if user has disarm permission
                user_config_t user;
                if (nvs_load_user(card.user_id, &user) == ESP_OK && user.enabled) {
                    if (user.permissions & (1 << 0)) { // Disarm permission
                        alarm_disarm(card.user_id, NULL); // PIN not needed for card
                    }
                }
            }
            
            s_buffer.bit_count = 0;
            return;
        }
    }

    // Unknown card
    ESP_LOGW(TAG, "Wiegand unknown card: format=%s, facility=%lu, card=%lu, uid_len=%d",
             fmt->name, facility_code, card_number, uid_len);
    
    wiegand_card_data_t card_data = {
        .card_id = 0,
        .format = fmt->total_bits,
        .facility_code = facility_code,
        .card_number = card_number,
        .user_id = 0,
        .access_granted = false,
        .uid_len = uid_len,
    };
    memcpy(card_data.uid, uid, uid_len);
    
    xQueueSend(s_wiegand_queue, &card_data, 0);
    
    alarm_event_t event = {
        .timestamp = rtc_get_unix_time(),
        .event_counter = log_buffer_get_event_counter(),
        .type = EVENT_WIEGAND_CARD_USED,
        .zone_id = 0,
        .user_id = 0,
        .data = 0,
        .value = 0
    };
    xQueueSend(g_alarm_event_queue, &event, 0);
    
    s_buffer.bit_count = 0;
}

static bool wiegand_verify_parity(const wiegand_format_t *fmt)
{
    if (!fmt->parity_bits[0]) return true; // No parity defined
    
    // Wiegand-26: bit 1 (even parity of first 12 bits), bit 26 (odd parity of last 12 bits)
    // Wiegand-34: bit 1 (even parity of first 16 bits), bit 34 (odd parity of last 16 bits)
    
    for (int p = 0; p < 4 && fmt->parity_bits[p]; p++) {
        uint8_t parity_pos = fmt->parity_bits[p] - 1; // 1-based to 0-based
        if (parity_pos >= s_buffer.bit_count) continue;
        
        // Calculate expected parity
        int sum = 0;
        if (parity_pos == 0) {
            // First bit - even parity of first half
            for (int i = 1; i < s_buffer.bit_count / 2; i++) {
                sum += s_buffer.bits[i];
            }
            bool expected = (sum % 2) == 0; // Even parity
            if (s_buffer.bits[0] != expected) return false;
        } else if (parity_pos == s_buffer.bit_count - 1) {
            // Last bit - odd parity of second half
            for (int i = s_buffer.bit_count / 2; i < s_buffer.bit_count - 1; i++) {
                sum += s_buffer.bits[i];
            }
            bool expected = (sum % 2) == 1; // Odd parity
            if (s_buffer.bits[parity_pos] != expected) return false;
        }
    }
    
    return true;
}

static void wiegand_process_keypad(void)
{
    // Keypad Wiegand: 4 bits per key press
    // Common formats: 4-bit (single key), 8-bit (key + facility)
    
    uint8_t key = 0;
    for (int i = 0; i < s_buffer.bit_count && i < 4; i++) {
        key = (key << 1) | s_buffer.bits[i];
    }
    
    ESP_LOGI(TAG, "Wiegand keypad: key=%d (0x%X)", key, key);
    
    // Map keypad codes to actions
    // This depends on keypad configuration
    switch (key) {
        case 0x0B: // * key often used for disarm
        case 0x0D: // # key
            // Would trigger keypad handler
            break;
        default:
            // Numeric key
            break;
    }
    
    // Generate keypad event
    alarm_event_t event = {
        .timestamp = rtc_get_unix_time(),
        .event_counter = log_buffer_get_event_counter(),
        .type = EVENT_KEYPAD_PIN_USED,
        .zone_id = 0,
        .user_id = 0,
        .data = key,
        .value = 0
    };
    xQueueSend(g_alarm_event_queue, &event, 0);
}

esp_err_t wiegand_enroll_card(uint16_t card_id, const uint8_t *uid, uint8_t uid_len, 
                              uint8_t format, uint8_t user_id)
{
    if (card_id == 0 || card_id > CONFIG_ALARM_MAX_WIEGAND_CARDS) return ESP_ERR_INVALID_ARG;
    if (!uid || uid_len == 0 || uid_len > 8) return ESP_ERR_INVALID_ARG;
    
    wiegand_card_config_t card = {
        .card_id = card_id,
        .format = format,
        .facility_code = 0, // Will be parsed on read
        .card_number = 0,
        .user_id = user_id,
        .enabled = true,
        .anti_passback = false,
        .inside = false,
        .uid_len = uid_len,
        .last_used = 0,
    };
    memcpy(card.uid, uid, uid_len);
    
    return nvs_save_wiegand_card(card_id, &card);
}

esp_err_t wiegand_get_card_data(wiegand_card_data_t *data, uint32_t timeout_ms)
{
    if (!data) return ESP_ERR_INVALID_ARG;
    
    if (xQueueReceive(s_wiegand_queue, data, pdMS_TO_TICKS(timeout_ms)) == pdTRUE) {
        return ESP_OK;
    }
    return ESP_ERR_TIMEOUT;
}

esp_err_t wiegand_deinit(void)
{
    if (!s_initialized) return ESP_OK;
    
    s_initialized = false;
    
    if (s_wiegand_task) vTaskDelete(s_wiegand_task);
    
    gpio_isr_handler_remove(WIEGAND_D0_GPIO);
    gpio_isr_handler_remove(WIEGAND_D1_GPIO);
    gpio_uninstall_isr_service();
    
    if (s_wiegand_queue) vQueueDelete(s_wiegand_queue);
    
    return ESP_OK;
}

// Parse raw bits into facility code and card number
esp_err_t wiegand_parse_bits(const uint8_t *bits, uint8_t bit_count, 
                             uint8_t format, uint16_t *facility_code, uint32_t *card_number)
{
    if (!bits || bit_count < 26 || !facility_code || !card_number) {
        return ESP_ERR_INVALID_ARG;
    }
    
    const wiegand_format_t *fmt = NULL;
    for (int i = 0; i < sizeof(s_formats)/sizeof(s_formats[0]); i++) {
        if (s_formats[i].total_bits == bit_count || s_formats[i].total_bits == format) {
            fmt = &s_formats[i];
            break;
        }
    }
    
    if (!fmt) return ESP_ERR_NOT_SUPPORTED;
    
    *facility_code = 0;
    *card_number = 0;
    
    for (int i = 0; i < fmt->facility_len; i++) {
        int bit_pos = fmt->facility_start + i - 1;
        if (bit_pos >= 0 && bit_pos < bit_count) {
            *facility_code = (*facility_code << 1) | bits[bit_pos];
        }
    }
    
    for (int i = 0; i < fmt->card_len; i++) {
        int bit_pos = fmt->card_start + i - 1;
        if (bit_pos >= 0 && bit_pos < bit_count) {
            *card_number = (*card_number << 1) | bits[bit_pos];
        }
    }
    
    return ESP_OK;
}