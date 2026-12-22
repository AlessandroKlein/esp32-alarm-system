/*
 * ESP32 Alarm System - CAN Bus Driver
 * ISO 11898 / CAN 2.0B implementation using ESP32 TWAI driver
 */

#include "can_bus.h"
#include "alarm_types.h"
#include "zone_manager.h"
#include "log_buffer.h"
#include "esp_log.h"
#include "driver/twai.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "config_master.h"
#include "esp_task_wdt.h"
#include <string.h>

static const char *TAG = "can_bus";

#define CAN_TAG_ALARM_STATE     0x100
#define CAN_TAG_ZONE_STATE      0x200
#define CAN_TAG_ZONE_CONFIG     0x300
#define CAN_TAG_HEARTBEAT       0x400
#define CAN_TAG_FIRMWARE        0x500
#define CAN_TAG_COMMAND         0x600

// Protocol: 11-bit ID = zone_id (0-2047) for zone frames
// System frames use fixed IDs above

// Forward declarations
static void can_rx_task(void *pvParameters);
static void can_tx_task(void *pvParameters);
static void process_can_message(const twai_message_t *msg);
static void handle_can_command(uint16_t zone_id, const uint8_t *data, uint8_t len);
static void handle_can_zone_config(uint16_t zone_id, const uint8_t *data, uint8_t len);
static void handle_can_firmware(const uint8_t *data, uint8_t len);

static QueueHandle_t s_can_rx_queue = NULL;
static QueueHandle_t s_can_tx_queue = NULL;
static TaskHandle_t s_can_rx_task = NULL;
static TaskHandle_t s_can_tx_task = NULL;
static bool s_initialized = false;

esp_err_t can_bus_init(void)
{
    const char *transceiver = "desconocido";
#if CONFIG_ALARM_USE_CAN_SN65HVD230
    transceiver = "Waveshare SN65HVD230";
#elif CONFIG_ALARM_USE_CAN_TJA1051
    transceiver = "CJMCU-1051 TJA1051";
#endif
    ESP_LOGI(TAG, "Initializing CAN bus (transceiver: %s)", transceiver);

#if CONFIG_ALARM_CAN_STBY_GPIO >= 0
    gpio_config_t stby_conf = {
        .pin_bit_mask = (1ULL << CONFIG_ALARM_CAN_STBY_GPIO),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&stby_conf);
    gpio_set_level(CONFIG_ALARM_CAN_STBY_GPIO, 0); // Out of standby
    ESP_LOGI(TAG, "CAN STBY on GPIO %d", CONFIG_ALARM_CAN_STBY_GPIO);
#endif

    // TWAI configuration - ESP-IDF 5.x compatible
    twai_general_config_t g_config = TWAI_GENERAL_CONFIG_DEFAULT(
        (gpio_num_t)CONFIG_ALARM_CAN_TX_GPIO,
        (gpio_num_t)CONFIG_ALARM_CAN_RX_GPIO,
        TWAI_MODE_NORMAL
    );
    
    // Set bitrate - ESP-IDF 5.x uses manual timing config
    twai_timing_config_t t_config;
    switch (CONFIG_ALARM_CAN_BITRATE) {
        case 50000:
            t_config = (twai_timing_config_t)TWAI_TIMING_CONFIG_50KBITS();
            break;
        case 100000:
            t_config = (twai_timing_config_t)TWAI_TIMING_CONFIG_100KBITS();
            break;
        case 125000:
            t_config = (twai_timing_config_t)TWAI_TIMING_CONFIG_125KBITS();
            break;
        case 250000:
            t_config = (twai_timing_config_t)TWAI_TIMING_CONFIG_250KBITS();
            break;
        case 500000:
            t_config = (twai_timing_config_t)TWAI_TIMING_CONFIG_500KBITS();
            break;
        case 1000000:
            t_config = (twai_timing_config_t)TWAI_TIMING_CONFIG_1MBITS();
            break;
        default:
            t_config = (twai_timing_config_t)TWAI_TIMING_CONFIG_250KBITS();
            break;
    }

    twai_filter_config_t f_config = TWAI_FILTER_CONFIG_ACCEPT_ALL();

    esp_err_t ret = twai_driver_install(&g_config, &t_config, &f_config);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to install TWAI driver: %s", esp_err_to_name(ret));
        return ret;
    }

    ret = twai_start();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to start TWAI: %s", esp_err_to_name(ret));
        twai_driver_uninstall();
        return ret;
    }

    // Create queues
    s_can_rx_queue = xQueueCreate(32, sizeof(twai_message_t));
    s_can_tx_queue = xQueueCreate(32, sizeof(twai_message_t));
    
    if (!s_can_rx_queue || !s_can_tx_queue) {
        ESP_LOGE(TAG, "Failed to create CAN queues");
        return ESP_FAIL;
    }

    // Create RX task
    xTaskCreatePinnedToCore(can_rx_task, "can_rx", 4096, NULL, 
                           configMAX_PRIORITIES - 3, &s_can_rx_task, 1);

    // Create TX task
    xTaskCreatePinnedToCore(can_tx_task, "can_tx", 4096, NULL, 
                           configMAX_PRIORITIES - 3, &s_can_tx_task, 1);

    s_initialized = true;
    ESP_LOGI(TAG, "CAN bus initialized at %d bps", CONFIG_ALARM_CAN_BITRATE);
    return ESP_OK;
}

void can_bus_poll(void)
{
    // Polling not needed - interrupt driven via tasks
    // This function exists for API compatibility
    if (!s_initialized) return;
    
    // Check bus status
    twai_status_info_t status;
    if (twai_get_status_info(&status) == ESP_OK) {
        if (status.state == TWAI_STATE_BUS_OFF) {
            ESP_LOGW(TAG, "CAN bus off, attempting recovery");
            twai_initiate_recovery();
        }
    }
}

esp_err_t can_bus_send_zone_state(uint8_t zone_id, zone_state_t state)
{
    if (!s_initialized || zone_id == 0 || zone_id > 2047) return ESP_ERR_INVALID_ARG;

    twai_message_t msg = {0};
    msg.identifier = CAN_TAG_ZONE_STATE | zone_id;
    msg.extd = 0;
    msg.rtr = 0;
    msg.data_length_code = 2;
    msg.data[0] = state;
    msg.data[1] = zone_id;

    if (xQueueSend(s_can_tx_queue, &msg, pdMS_TO_TICKS(100)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    return ESP_OK;
}

esp_err_t can_bus_send_alarm_state(alarm_state_t state)
{
    if (!s_initialized) return ESP_ERR_INVALID_STATE;

    twai_message_t msg = {0};
    msg.identifier = CAN_TAG_ALARM_STATE;
    msg.extd = 0;
    msg.rtr = 0;
    msg.data_length_code = 4;
    msg.data[0] = state;
    msg.data[1] = 0;
    msg.data[2] = 0;
    msg.data[3] = 0;

    if (xQueueSend(s_can_tx_queue, &msg, pdMS_TO_TICKS(100)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    return ESP_OK;
}

esp_err_t can_bus_send_heartbeat(void)
{
    if (!s_initialized) return ESP_ERR_INVALID_STATE;

    twai_message_t msg = {0};
    msg.identifier = CAN_TAG_HEARTBEAT;
    msg.extd = 0;
    msg.rtr = 0;
    msg.data_length_code = 4;
    msg.data[0] = alarm_get_state();
    msg.data[1] = zone_manager_get_enabled_count();
    msg.data[2] = (uint8_t)(log_buffer_get_event_counter() & 0xFF);
    msg.data[3] = (uint8_t)((log_buffer_get_event_counter() >> 8) & 0xFF);

    if (xQueueSend(s_can_tx_queue, &msg, pdMS_TO_TICKS(100)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    return ESP_OK;
}

esp_err_t can_bus_send_zone_config(uint8_t zone_id, const zone_config_t *config)
{
    if (!s_initialized || !config || zone_id == 0 || zone_id > 2047) return ESP_ERR_INVALID_ARG;

    // Zone config requires multiple frames (too large for single CAN frame)
    // Frame 1: Basic info
    twai_message_t msg = {0};
    msg.identifier = CAN_TAG_ZONE_CONFIG | zone_id;
    msg.extd = 0;
    msg.rtr = 0;
    msg.data_length_code = 8;
    msg.data[0] = 1; // Frame 1
    msg.data[1] = config->type;
    msg.data[2] = config->response;
    msg.data[3] = config->eol_mode;
    msg.data[4] = config->eol_resistance & 0xFF;
    msg.data[5] = (config->eol_resistance >> 8) & 0xFF;
    msg.data[6] = config->debounce_ms & 0xFF;
    msg.data[7] = (config->debounce_ms >> 8) & 0xFF;
    
    xQueueSend(s_can_tx_queue, &msg, pdMS_TO_TICKS(100));

    // Frame 2: Name (first 7 chars)
    msg.data[0] = 2;
    for (int i = 0; i < 7; i++) {
        msg.data[i+1] = config->name[i];
    }
    xQueueSend(s_can_tx_queue, &msg, pdMS_TO_TICKS(100));

    return ESP_OK;
}

// RX Task
void can_rx_task(void *pvParameters)
{
    ESP_LOGI(TAG, "CAN RX task started");
    
    twai_message_t msg;
    
    while (1) {
        if (twai_receive(&msg, pdMS_TO_TICKS(1000)) == ESP_OK) {
            // Process received message
            process_can_message(&msg);
        }
        
        // Feed watchdog
        esp_task_wdt_reset();
    }
}

static void process_can_message(const twai_message_t *msg)
{
    uint16_t frame_type = msg->identifier & 0xF00;
    uint16_t zone_id = msg->identifier & 0x0FF;

    switch (frame_type) {
        case CAN_TAG_COMMAND:
            handle_can_command(zone_id, msg->data, msg->data_length_code);
            break;
        case CAN_TAG_ZONE_CONFIG:
            handle_can_zone_config(zone_id, msg->data, msg->data_length_code);
            break;
        case CAN_TAG_FIRMWARE:
            handle_can_firmware(msg->data, msg->data_length_code);
            break;
        default:
            // Log unknown frame
            ESP_LOGD(TAG, "Unknown CAN frame: ID=0x%03X, DLC=%d", msg->identifier, msg->data_length_code);
            break;
    }
}

static void handle_can_command(uint16_t zone_id, const uint8_t *data, uint8_t len)
{
    if (len < 1) return;
    
    uint8_t cmd = data[0];
    
    switch (cmd) {
        case 0x01: // Arm Away
            if (len >= 2) {
                bool force = data[1];
                alarm_arm(ARM_MODE_AWAY, force);
            }
            break;
        case 0x02: // Arm Stay
            if (len >= 2) {
                bool force = data[1];
                alarm_arm(ARM_MODE_STAY, force);
            }
            break;
        case 0x03: // Disarm
            if (len >= 34) { // user_id + pin_hash
                uint8_t user_id = data[1];
                uint8_t pin_hash[32];
                memcpy(pin_hash, data + 2, 32);
                alarm_disarm(user_id, pin_hash);
            }
            break;
        case 0x04: // Trigger zone
            alarm_trigger(zone_id, ZONE_RESPONSE_INSTANT);
            break;
        case 0x05: // Bypass zone
            zone_bypass(zone_id, true);
            break;
        case 0x06: // Unbypass zone
            zone_bypass(zone_id, false);
            break;
        case 0x0F: // Request status
            can_bus_send_alarm_state(alarm_get_state());
            // Send all zone states
            for (int i = 1; i <= CONFIG_ALARM_MAX_ZONES; i++) {
                zone_config_t config;
                if (zone_manager_get_config(i, &config) == ESP_OK && config.enabled) {
                    can_bus_send_zone_state(i, zone_manager_get_state(i));
                }
            }
            break;
        default:
            ESP_LOGW(TAG, "Unknown CAN command: 0x%02X", cmd);
            break;
    }
}

static void handle_can_zone_config(uint16_t zone_id, const uint8_t *data, uint8_t len)
{
    if (len < 1 || zone_id == 0 || zone_id > CONFIG_ALARM_MAX_ZONES) return;
    
    uint8_t frame_num = data[0];
    
    static zone_config_t pending_config;
    
    if (frame_num == 1 && len >= 8) {
        pending_config.zone_id = zone_id;
        pending_config.type = data[1];
        pending_config.response = data[2];
        pending_config.eol_mode = data[3];
        pending_config.eol_resistance = data[4] | (data[5] << 8);
        pending_config.debounce_ms = data[6] | (data[7] << 8);
    } else if (frame_num == 2 && len >= 8) {
        for (int i = 0; i < 7; i++) {
            pending_config.name[i] = data[i+1];
        }
        pending_config.name[7] = '\0';
        
        // Apply config
        zone_manager_update_config(zone_id, &pending_config);
    }
}

static void handle_can_firmware(const uint8_t *data, uint8_t len)
{
    // Firmware update over CAN - not implemented
    ESP_LOGW(TAG, "CAN firmware update not implemented");
}

// TX Task
void can_tx_task(void *pvParameters)
{
    ESP_LOGI(TAG, "CAN TX task started");
    
    twai_message_t msg;
    TickType_t last_heartbeat = 0;
    const TickType_t heartbeat_interval = pdMS_TO_TICKS(5000); // 5 second heartbeat
    
    while (1) {
        // Send queued messages
        if (xQueueReceive(s_can_tx_queue, &msg, pdMS_TO_TICKS(100)) == pdTRUE) {
            esp_err_t ret = twai_transmit(&msg, pdMS_TO_TICKS(1000));
            if (ret != ESP_OK) {
                ESP_LOGW(TAG, "CAN TX failed: %s", esp_err_to_name(ret));
                // Re-queue?
            }
        }
        
        // Send periodic heartbeat
        TickType_t now = xTaskGetTickCount();
        if (now - last_heartbeat >= heartbeat_interval) {
            can_bus_send_heartbeat();
            last_heartbeat = now;
        }
        
        esp_task_wdt_reset();
    }
}

esp_err_t can_bus_deinit(void)
{
    if (!s_initialized) return ESP_OK;
    
    if (s_can_rx_task) vTaskDelete(s_can_rx_task);
    if (s_can_tx_task) vTaskDelete(s_can_tx_task);
    
    twai_stop();
    twai_driver_uninstall();
    
    if (s_can_rx_queue) vQueueDelete(s_can_rx_queue);
    if (s_can_tx_queue) vQueueDelete(s_can_tx_queue);
    
    s_initialized = false;
    return ESP_OK;
}