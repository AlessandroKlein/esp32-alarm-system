/*
 * ESP32 Alarm System - MQTT Home Assistant Header
 */

#pragma once

#include "esp_err.h"
#include "alarm_types.h"
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t mqtt_ha_init(void);
esp_err_t mqtt_ha_start(void);
esp_err_t mqtt_ha_stop(void);
void mqtt_ha_process(void);
bool mqtt_is_connected(void);

// Publishing functions
void mqtt_publish_zone_state(uint8_t zone_id, zone_state_t state);
void mqtt_publish_event(const alarm_event_t *event);
void mqtt_publish_log_entry(const log_entry_t *entry);
void ha_publish_discovery(void);

#ifdef __cplusplus
}
#endif