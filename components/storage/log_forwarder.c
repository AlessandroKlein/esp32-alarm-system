/*
 * ESP32 Alarm System - External Log Forwarder
 * Syslog (UDP), MQTT, HTTP Webhook forwarding
 */

#include "log_forwarder.h"
#include "log_buffer.h"
#include "mqtt_ha.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "lwip/sockets.h"
#include "lwip/netdb.h"
#include "esp_http_client.h"
#include "cJSON.h"
#include "config_master.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include <string.h>
#include <inttypes.h>

static const char *TAG = "log_fwd";

#define FORWARD_QUEUE_SIZE    50
#define SYSLOG_MAX_MSG        1024
#define WEBHOOK_BATCH_MAX     50

static QueueHandle_t s_forward_queue = NULL;
static TaskHandle_t s_forward_task = NULL;
static bool s_initialized = false;

static char s_syslog_server[128] = {0};
static uint16_t s_syslog_port = 514;
static int s_syslog_socket = -1;

static char s_webhook_url[256] = {0};
static uint16_t s_webhook_batch_size = CONFIG_ALARM_WEBHOOK_BATCH_SIZE;
static uint32_t s_webhook_batch_interval_ms = CONFIG_ALARM_WEBHOOK_BATCH_INTERVAL_MS;

typedef struct {
    log_entry_t entry;
    uint8_t forward_mask; // bit 0=MQTT, 1=Syslog, 2=Webhook
} forward_item_t;

// Forward declarations
static void log_forwarder_task(void *pvParameters);
static void forward_to_mqtt(const log_entry_t *entry);
static void forward_to_syslog(const log_entry_t *entry);
static void send_webhook_batch(forward_item_t *batch, uint16_t count);
static const char *event_type_to_string(event_type_t type);
static const char *get_device_id(void);
static const char *get_hostname(void);

esp_err_t log_forwarder_init(void)
{
    ESP_LOGI(TAG, "Initializing log forwarder");

    s_forward_queue = xQueueCreate(FORWARD_QUEUE_SIZE, sizeof(forward_item_t));
    if (!s_forward_queue) return ESP_FAIL;

    // Load config from NVS
    // syslog server
    // webhook URL
    
    // Create UDP socket for syslog
    s_syslog_socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s_syslog_socket < 0) {
        ESP_LOGW(TAG, "Failed to create syslog socket");
    }

    xTaskCreatePinnedToCore(log_forwarder_task, "log_fwd", 6144, NULL, 
                           configMAX_PRIORITIES - 4, &s_forward_task, 0);

    s_initialized = true;
    ESP_LOGI(TAG, "Log forwarder initialized");
    return ESP_OK;
}

esp_err_t log_forwarder_set_syslog(const char *server, uint16_t port)
{
    if (!server) return ESP_ERR_INVALID_ARG;
    
    strncpy(s_syslog_server, server, sizeof(s_syslog_server) - 1);
    s_syslog_port = port;
    ESP_LOGI(TAG, "Syslog server set to %s:%d", server, port);
    return ESP_OK;
}

esp_err_t log_forwarder_set_webhook(const char *url, uint16_t batch_size, uint32_t batch_interval_ms)
{
    if (!url) return ESP_ERR_INVALID_ARG;
    
    strncpy(s_webhook_url, url, sizeof(s_webhook_url) - 1);
    s_webhook_batch_size = batch_size;
    s_webhook_batch_interval_ms = batch_interval_ms;
    ESP_LOGI(TAG, "Webhook set to %s (batch: %d, interval: %lu ms)", url, batch_size, batch_interval_ms);
    return ESP_OK;
}

void log_forwarder_enqueue(const log_entry_t *entry)
{
    if (!s_initialized || !entry) return;
    
    forward_item_t item = {
        .entry = *entry,
        .forward_mask = 0
    };
    
    // Determine where to forward based on config
    if (mqtt_is_connected()) item.forward_mask |= 1;
    if (s_syslog_server[0]) item.forward_mask |= 2;
    if (s_webhook_url[0]) item.forward_mask |= 4;
    
    if (item.forward_mask) {
        xQueueSend(s_forward_queue, &item, 0);
    }
}

static void log_forwarder_task(void *pvParameters)
{
    ESP_LOGI(TAG, "Log forwarder task started");
    
    forward_item_t batch[WEBHOOK_BATCH_MAX];
    uint16_t batch_count = 0;
    TickType_t batch_start = xTaskGetTickCount();
    
    TickType_t last_wake = xTaskGetTickCount();
    
    while (1) {
        forward_item_t item;
        TickType_t wait_time = pdMS_TO_TICKS(100);
        
        // Check if webhook batch should be sent
        if (batch_count > 0 && (xTaskGetTickCount() - batch_start) >= pdMS_TO_TICKS(s_webhook_batch_interval_ms)) {
            send_webhook_batch(batch, batch_count);
            batch_count = 0;
            batch_start = xTaskGetTickCount();
        }
        
        if (xQueueReceive(s_forward_queue, &item, wait_time) == pdTRUE) {
            // Forward to MQTT
            if (item.forward_mask & 1) {
                forward_to_mqtt(&item.entry);
            }
            
            // Forward to Syslog
            if (item.forward_mask & 2) {
                forward_to_syslog(&item.entry);
            }
            
            // Queue for Webhook batch
            if (item.forward_mask & 4) {
                if (batch_count < WEBHOOK_BATCH_MAX) {
                    batch[batch_count++] = item;
                    if (batch_count == 1) batch_start = xTaskGetTickCount();
                }
                
                if (batch_count >= s_webhook_batch_size) {
                    send_webhook_batch(batch, batch_count);
                    batch_count = 0;
                }
            }
        }
        
        // Flush webhook batch periodically even if not full
        if (batch_count > 0 && (xTaskGetTickCount() - batch_start) >= pdMS_TO_TICKS(s_webhook_batch_interval_ms)) {
            send_webhook_batch(batch, batch_count);
            batch_count = 0;
        }
    }
}

static void forward_to_mqtt(const log_entry_t *entry)
{
    if (!mqtt_is_connected()) return;
    
    char topic[128];
    snprintf(topic, sizeof(topic), "alarm/%s/events", get_device_id());
    
    cJSON *json = cJSON_CreateObject();
    cJSON_AddNumberToObject(json, "timestamp", entry->timestamp);
    cJSON_AddNumberToObject(json, "counter", entry->event_counter);
    cJSON_AddNumberToObject(json, "type", entry->type);
    cJSON_AddNumberToObject(json, "zone", entry->zone_id);
    cJSON_AddNumberToObject(json, "user", entry->user_id);
    cJSON_AddNumberToObject(json, "data", entry->data);
    cJSON_AddNumberToObject(json, "value", entry->value);
    
    char *str = cJSON_PrintUnformatted(json);
    cJSON_Delete(json);
    
    if (str) {
        mqtt_publish_log_entry(entry);
        free(str);
    }
}

static void forward_to_syslog(const log_entry_t *entry)
{
    if (s_syslog_socket < 0 || !s_syslog_server[0]) return;
    
    // Resolve hostname
    struct addrinfo hints = {0}, *res;
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    
    char port_str[8];
    snprintf(port_str, sizeof(port_str), "%d", s_syslog_port);
    
    if (getaddrinfo(s_syslog_server, port_str, &hints, &res) != 0) {
        return;
    }
    
    // Build RFC 5424 syslog message
    // <PRI>VERSION TIMESTAMP HOSTNAME APP-NAME PROCID MSGID STRUCTURED-DATA MSG
    char msg[SYSLOG_MAX_MSG];
    const char *event_type_str = event_type_to_string(entry->type);
    
    int pri = 13 * 8 + 6; // facility=13 (local0), severity=6 (informational)
    const char *hostname = get_hostname();
    snprintf(msg, sizeof(msg),
        "<%d>1 %" PRIu32 " %s alarm-system %" PRIu16 " - - "
        "type=%s zone=%" PRIu8 " user=%" PRIu8 " data=%" PRIu32 " value=%" PRId32,
        pri,
        entry->timestamp,
        hostname,
        entry->event_counter,
        event_type_str,
        entry->zone_id,
        entry->user_id,
        entry->data,
        entry->value
    );
    
    sendto(s_syslog_socket, msg, strlen(msg), 0, res->ai_addr, res->ai_addrlen);
    freeaddrinfo(res);
}

static void send_webhook_batch(forward_item_t *batch, uint16_t count)
{
    if (count == 0 || !s_webhook_url[0]) return;
    
    cJSON *root = cJSON_CreateArray();
    for (uint16_t i = 0; i < count; i++) {
        cJSON *json = cJSON_CreateObject();
        cJSON_AddNumberToObject(json, "timestamp", batch[i].entry.timestamp);
        cJSON_AddNumberToObject(json, "counter", batch[i].entry.event_counter);
        cJSON_AddNumberToObject(json, "type", batch[i].entry.type);
        cJSON_AddNumberToObject(json, "zone", batch[i].entry.zone_id);
        cJSON_AddNumberToObject(json, "user", batch[i].entry.user_id);
        cJSON_AddNumberToObject(json, "data", batch[i].entry.data);
        cJSON_AddNumberToObject(json, "value", batch[i].entry.value);
        cJSON_AddItemToArray(root, json);
    }
    
    char *payload = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    
    if (!payload) return;
    
    esp_http_client_config_t config = {
        .url = s_webhook_url,
        .method = HTTP_METHOD_POST,
        .timeout_ms = 5000,
    };
    
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (!client) {
        free(payload);
        return;
    }
    
    esp_http_client_set_header(client, "Content-Type", "application/json");
    esp_http_client_set_post_field(client, payload, strlen(payload));
    
    esp_err_t ret = esp_http_client_perform(client);
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "Webhook send failed: %s", esp_err_to_name(ret));
    }
    
    free(payload);
    esp_http_client_cleanup(client);
}

static const char *event_type_to_string(event_type_t type)
{
    switch (type) {
        case EVENT_STATE_CHANGE: return "state_change";
        case EVENT_ZONE_TRIGGER: return "zone_trigger";
        case EVENT_ZONE_TAMPER: return "zone_tamper";
        case EVENT_ZONE_FAULT: return "zone_fault";
        case EVENT_ZONE_RESTORE: return "zone_restore";
        case EVENT_ARM: return "arm";
        case EVENT_DISARM: return "disarm";
        case EVENT_ARM_FAILED: return "arm_failed";
        case EVENT_BYPASS: return "bypass";
        case EVENT_UNBYPASS: return "unbypass";
        case EVENT_FORCE_ARM: return "force_arm";
        case EVENT_USER_ACTION: return "user_action";
        case EVENT_POWER_MAINS_LOST: return "mains_lost";
        case EVENT_POWER_MAINS_RESTORED: return "mains_restored";
        case EVENT_POWER_BATTERY_LOW: return "battery_low";
        case EVENT_POWER_BATTERY_CRITICAL: return "battery_critical";
        case EVENT_SIREN_START: return "siren_start";
        case EVENT_SIREN_STOP: return "siren_stop";
        case EVENT_SIREN_TAMPER: return "siren_tamper";
        case EVENT_RF_REMOTE_USED: return "rf_remote";
        case EVENT_WIEGAND_CARD_USED: return "wiegand_card";
        case EVENT_KEYPAD_PIN_USED: return "keypad_pin";
        case EVENT_CONFIG_CHANGE: return "config_change";
        case EVENT_FIRMWARE_UPDATE: return "firmware_update";
        case EVENT_SYSTEM_BOOT: return "system_boot";
        case EVENT_SYSTEM_ERROR: return "system_error";
        case EVENT_COMM_CAN_ERROR: return "can_error";
        case EVENT_COMM_RS485_ERROR: return "rs485_error";
        case EVENT_COMM_RF_ERROR: return "rf_error";
        case EVENT_COMM_MQTT_ERROR: return "mqtt_error";
        case EVENT_NTP_SYNC: return "ntp_sync";
        case EVENT_RTC_ERROR: return "rtc_error";
        case EVENT_LOCKOUT_START: return "lockout_start";
        case EVENT_LOCKOUT_END: return "lockout_end";
        case EVENT_AUTO_REARM: return "auto_rearm";
        default: return "unknown";
    }
}

static const char *get_device_id(void)
{
    static char device_id[18] = {0};
    if (device_id[0] == 0) {
        uint8_t mac[6];
        esp_efuse_mac_get_default(mac);
        snprintf(device_id, sizeof(device_id), "%02X%02X%02X%02X%02X%02X",
                 mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    }
    return device_id;
}

static const char *get_hostname(void)
{
    static char hostname[32] = {0};
    if (hostname[0] == 0) {
        snprintf(hostname, sizeof(hostname), "alarm-%s", get_device_id());
    }
    return hostname;
}