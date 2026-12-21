/*
 * ESP32 Alarm System - CAN Bus Header
 */

#pragma once

#include "esp_err.h"
#include "alarm_types.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t can_bus_init(void);
void can_bus_poll(void);
esp_err_t can_bus_send_zone_state(uint8_t zone_id, zone_state_t state);
esp_err_t can_bus_send_alarm_state(alarm_state_t state);
esp_err_t can_bus_send_heartbeat(void);
esp_err_t can_bus_send_zone_config(uint8_t zone_id, const zone_config_t *config);
esp_err_t can_bus_deinit(void);

#ifdef __cplusplus
}
#endif