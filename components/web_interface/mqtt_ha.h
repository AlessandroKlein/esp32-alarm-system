/*
 * ESP32 Alarm System - MQTT Home Assistant Header
 */

#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t mqtt_ha_init(void);
esp_err_t mqtt_ha_start(void);
esp_err_t mqtt_ha_stop(void);
bool mqtt_is_connected(void);

#ifdef __cplusplus
}
#endif