/*
 * ESP32 Alarm System - MQTT & Home Assistant Integration
 * MQTT client with HA discovery
 */

#include "mqtt_ha.h"
#include "alarm_state_machine.h"
#include "zone_manager.h"
#include "log_buffer.h"
#include "nvs_config.h"
#include "esp_log.h"
#include "esp_event.h"
#include "esp_mac.h"
#include "mqtt_client.h"
#include "cJSON.h"
#include "config_master.h"
#include <string.h>

static const char *TAG = "mqtt_ha";

static esp_mqtt_client_handle_t s_mqtt_client = NULL;
static bool s_connected = false;
static bool s_ha_discovery_sent = false;

// Forward declarations
static void mqtt_event_handler(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data);
static void mqtt_publish_availability_impl(bool online);
static void mqtt_publish_state_impl(void);
static void handle_mqtt_command(const char *topic, int topic_len, const char *data, int data_len);
static const char *get_device_id(void);

esp_err_t mqtt_ha_init(void)
{
    ESP_LOGI(TAG, "Initializing MQTT client");

    // Get broker URI from config
    system_config_t sys_cfg;
    char broker_uri[128] = CONFIG_ALARM_MQTT_BROKER_URI;
    if (nvs_load_system_config(&sys_cfg) == ESP_OK && sys_cfg.mqtt_broker[0]) {
        strncpy(broker_uri, sys_cfg.mqtt_broker, sizeof(broker_uri) - 1);
    }

    esp_mqtt_client_config_t mqtt_cfg = {
        .broker = {
            .address = {
                .uri = broker_uri,
            },
        },
        .credentials = {
            .username = CONFIG_ALARM_MQTT_USERNAME,
            .authentication = {
                .password = CONFIG_ALARM_MQTT_PASSWORD,
            },
        },
        .session = {
            .keepalive = CONFIG_ALARM_MQTT_KEEPALIVE_S,
            .disable_clean_session = false,
        },
        .network = {
            .reconnect_timeout_ms = 5000,
        },
        .task = {
            .priority = 5,
            .stack_size = 6144,
        },
    };

    s_mqtt_client = esp_mqtt_client_init(&mqtt_cfg);
    if (!s_mqtt_client) {
        ESP_LOGE(TAG, "Failed to initialize MQTT client");
        return ESP_FAIL;
    }

    esp_err_t ret = esp_mqtt_client_register_event(s_mqtt_client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to register MQTT event handler: %s", esp_err_to_name(ret));
        return ret;
    }

    ret = esp_mqtt_client_start(s_mqtt_client);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to start MQTT client: %s", esp_err_to_name(ret));
        return ret;
    }

    ESP_LOGI(TAG, "MQTT client started, connecting to %s", broker_uri);
    return ESP_OK;
}

static void mqtt_event_handler(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data)
{
    esp_mqtt_event_handle_t event = event_data;
    
    switch (event_id) {
        case MQTT_EVENT_CONNECTED:
            ESP_LOGI(TAG, "MQTT connected");
            s_connected = true;
            
            // Subscribe to command topic
            char cmd_topic[128];
            snprintf(cmd_topic, sizeof(cmd_topic), "alarm/%s/command", get_device_id());
            esp_mqtt_client_subscribe(s_mqtt_client, cmd_topic, CONFIG_ALARM_MQTT_QOS);
            
            // Send HA discovery if not sent
            if (!s_ha_discovery_sent) {
                ha_publish_discovery();
                s_ha_discovery_sent = true;
            }
            
            // Publish availability
            mqtt_publish_availability_impl(true);
            
            // Publish current state
            mqtt_publish_state_impl();
            break;
            
        case MQTT_EVENT_DISCONNECTED:
            ESP_LOGW(TAG, "MQTT disconnected");
            s_connected = false;
            break;
            
        case MQTT_EVENT_SUBSCRIBED:
            ESP_LOGD(TAG, "MQTT subscribed, msg_id=%d", event->msg_id);
            break;
            
        case MQTT_EVENT_UNSUBSCRIBED:
            ESP_LOGD(TAG, "MQTT unsubscribed, msg_id=%d", event->msg_id);
            break;
            
        case MQTT_EVENT_PUBLISHED:
            ESP_LOGD(TAG, "MQTT published, msg_id=%d", event->msg_id);
            break;
            
        case MQTT_EVENT_DATA:
            ESP_LOGD(TAG, "MQTT data received: %.*s", event->data_len, event->data);
            handle_mqtt_command(event->topic, event->topic_len, event->data, event->data_len);
            break;
            
        case MQTT_EVENT_ERROR:
            ESP_LOGE(TAG, "MQTT error: %s", strerror(event->error_handle->esp_transport_sock_errno));
            break;
            
        default:
            break;
    }
}

static void handle_mqtt_command(const char *topic, int topic_len, const char *data, int data_len)
{
    // Parse command topic: alarm/<device_id>/command
    cJSON *json = cJSON_ParseWithLength(data, data_len);
    if (!json) return;
    
    cJSON *cmd = cJSON_GetObjectItem(json, "command");
    if (!cJSON_IsString(cmd)) {
        cJSON_Delete(json);
        return;
    }
    
    if (strcmp(cmd->valuestring, "ARM_AWAY") == 0) {
        cJSON *force = cJSON_GetObjectItem(json, "force");
        alarm_arm(ARM_MODE_AWAY, cJSON_IsTrue(force));
    } else if (strcmp(cmd->valuestring, "ARM_STAY") == 0) {
        cJSON *force = cJSON_GetObjectItem(json, "force");
        alarm_arm(ARM_MODE_STAY, cJSON_IsTrue(force));
    } else if (strcmp(cmd->valuestring, "DISARM") == 0) {
        cJSON *pin = cJSON_GetObjectItem(json, "pin");
        cJSON *user = cJSON_GetObjectItem(json, "user_id");
        if (cJSON_IsString(pin) && cJSON_IsNumber(user)) {
            alarm_disarm(user->valueint, (uint8_t*)pin->valuestring);
        }
    } else if (strcmp(cmd->valuestring, "TRIGGER") == 0) {
        cJSON *zone = cJSON_GetObjectItem(json, "zone_id");
        if (cJSON_IsNumber(zone)) {
            alarm_trigger(zone->valueint, ZONE_RESPONSE_INSTANT);
        }
    }
    
    cJSON_Delete(json);
}

void mqtt_ha_process(void)
{
    // Process any pending MQTT operations
    // The event-driven callback handles most things
    if (s_connected && !s_ha_discovery_sent) {
        ha_publish_discovery();
        s_ha_discovery_sent = true;
    }
}

static void mqtt_publish_availability_impl(bool online)
{
    char topic[128];
    snprintf(topic, sizeof(topic), "alarm/%s/availability", get_device_id());
    
    esp_mqtt_client_publish(s_mqtt_client, topic, online ? "online" : "offline", 
                           0, CONFIG_ALARM_MQTT_QOS, CONFIG_ALARM_MQTT_RETAIN);
}

static void mqtt_publish_state_impl(void)
{
    if (!s_connected) return;
    
    char topic[128];
    snprintf(topic, sizeof(topic), "alarm/%s/state", get_device_id());
    
    const char *state_str;
    switch (alarm_get_state()) {
        case STATE_DISARMED: state_str = "disarmed"; break;
        case STATE_EXIT_DELAY: state_str = "arming"; break;
        case STATE_ARMED_AWAY: state_str = "armed_away"; break;
        case STATE_ARMED_STAY: state_str = "armed_stay"; break;
        case STATE_ENTRY_DELAY: state_str = "pending"; break;
        case STATE_TRIGGERED: state_str = "triggered"; break;
        case STATE_LOCKOUT: state_str = "lockout"; break;
        default: state_str = "unknown"; break;
    }
    
    esp_mqtt_client_publish(s_mqtt_client, topic, state_str, 0, 
                           CONFIG_ALARM_MQTT_QOS, CONFIG_ALARM_MQTT_RETAIN);
}

void mqtt_publish_zone_state(uint8_t zone_id, zone_state_t state)
{
    if (!s_connected) return;
    
    char topic[128];
    snprintf(topic, sizeof(topic), "alarm/%s/zone/%d/state", get_device_id(), zone_id);
    
    const char *state_str;
    switch (state) {
        case ZONE_STATE_NORMAL: state_str = "closed"; break;
        case ZONE_STATE_ALARM: state_str = "open"; break;
        case ZONE_STATE_TAMPER: state_str = "tamper"; break;
        case ZONE_STATE_FAULT: state_str = "fault"; break;
        default: state_str = "unknown"; break;
    }
    
    esp_mqtt_client_publish(s_mqtt_client, topic, state_str, 0,
                           CONFIG_ALARM_MQTT_QOS, CONFIG_ALARM_MQTT_RETAIN);
}

void mqtt_publish_event(const alarm_event_t *event)
{
    if (!s_connected) return;
    
    char topic[128];
    snprintf(topic, sizeof(topic), "alarm/%s/events", get_device_id());
    
    cJSON *json = cJSON_CreateObject();
    cJSON_AddNumberToObject(json, "timestamp", event->timestamp);
    cJSON_AddNumberToObject(json, "counter", event->event_counter);
    cJSON_AddNumberToObject(json, "type", event->type);
    cJSON_AddNumberToObject(json, "zone", event->zone_id);
    cJSON_AddNumberToObject(json, "user", event->user_id);
    cJSON_AddNumberToObject(json, "data", event->data);
    cJSON_AddNumberToObject(json, "value", event->value);
    
    char *str = cJSON_PrintUnformatted(json);
    cJSON_Delete(json);
    
    if (str) {
        esp_mqtt_client_publish(s_mqtt_client, topic, str, 0,
                               CONFIG_ALARM_MQTT_QOS, false);
        free(str);
    }
}

void ha_publish_discovery(void)
{
    if (!s_connected) return;
    
    const char *device_id = get_device_id();
    char topic[128];
    char payload[512];
    
    // Alarm Control Panel discovery
    snprintf(topic, sizeof(topic), "%s/alarm_control_panel/%s/config", 
             CONFIG_ALARM_HA_DISCOVERY_PREFIX, device_id);
    
    snprintf(payload, sizeof(payload),
        "{"
        "\"name\":\"%s\","
        "\"unique_id\":\"%s\","
        "\"state_topic\":\"alarm/%s/state\","
        "\"command_topic\":\"alarm/%s/command\","
        "\"availability_topic\":\"alarm/%s/availability\","
        "\"payload_available\":\"online\","
        "\"payload_not_available\":\"offline\","
        "\"supported_features\":7"  // ARM_AWAY | ARM_STAY | TRIGGER
        "}",
        CONFIG_ALARM_HA_DEVICE_NAME, CONFIG_ALARM_HA_UNIQUE_ID,
        device_id, device_id, device_id);
    
    esp_mqtt_client_publish(s_mqtt_client, topic, payload, 0, 1, true);
    
    // Zone sensors discovery
    for (int i = 1; i <= CONFIG_ALARM_MAX_ZONES; i++) {
        zone_config_t config;
        if (zone_manager_get_config(i, &config) != ESP_OK || !config.enabled) continue;
        
        snprintf(topic, sizeof(topic), "%s/binary_sensor/%s_zone_%d/config",
                 CONFIG_ALARM_HA_DISCOVERY_PREFIX, device_id, i);
        
        const char *device_class = "opening";
        if (config.type == ZONE_TYPE_PIR) device_class = "motion";
        else if (config.type == ZONE_TYPE_SMOKE) device_class = "smoke";
        else if (config.type == ZONE_TYPE_GLASS_BREAK) device_class = "vibration";
        else if (config.type == ZONE_TYPE_WATER) device_class = "moisture";
        else if (config.type == ZONE_TYPE_GAS) device_class = "gas";
        
        snprintf(payload, sizeof(payload),
            "{"
            "\"name\":\"%s\","
            "\"unique_id\":\"%s_zone_%d\","
            "\"state_topic\":\"alarm/%s/zone/%d/state\","
            "\"availability_topic\":\"alarm/%s/availability\","
            "\"payload_available\":\"online\","
            "\"payload_not_available\":\"offline\","
            "\"device_class\":\"%s\","
            "\"payload_on\":\"open\","
            "\"payload_off\":\"closed\""
            "}",
            config.name, device_id, i, device_id, i, device_id, device_class);
        
        esp_mqtt_client_publish(s_mqtt_client, topic, payload, 0, 1, true);
    }
    
    ESP_LOGI(TAG, "Home Assistant discovery published");
}

static const char *get_device_id(void)
{
    // Use MAC address as device ID
    static char device_id[18] = {0};
    if (device_id[0] == 0) {
        uint8_t mac[6];
        esp_efuse_mac_get_default(mac);
        snprintf(device_id, sizeof(device_id), "%02X%02X%02X%02X%02X%02X",
                 mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
    }
    return device_id;
}

esp_err_t mqtt_ha_deinit(void)
{
    if (s_mqtt_client) {
        mqtt_publish_availability_impl(false);
        vTaskDelay(pdMS_TO_TICKS(100));
        esp_mqtt_client_stop(s_mqtt_client);
        esp_mqtt_client_destroy(s_mqtt_client);
        s_mqtt_client = NULL;
    }
    s_connected = false;
    s_ha_discovery_sent = false;
    return ESP_OK;
}

void mqtt_publish_log_entry(const log_entry_t *entry)
{
    if (!s_connected || !entry) return;
    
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
        esp_mqtt_client_publish(s_mqtt_client, topic, str, 0, 1, false);
        free(str);
    }
}

bool mqtt_is_connected(void)
{
    return s_connected;
}