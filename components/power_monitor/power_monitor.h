/*
 * ESP32 Alarm System - Power Monitor Header
 */

#pragma once

#include "esp_err.h"
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t power_monitor_init(void);
void power_monitor_poll(void);
bool power_monitor_is_mains_present(void);
float power_monitor_get_battery_voltage(void);
float power_monitor_get_mains_voltage(void);
float power_monitor_estimate_runtime_hours(void);
esp_err_t power_monitor_set_thresholds(float low_v, float critical_v);

#ifdef __cplusplus
}
#endif