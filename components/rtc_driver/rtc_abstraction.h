/*
 * ESP32 Alarm System - RTC Driver Abstraction Header
 * Unified interface for multiple RTC chips
 */

#pragma once

#include "esp_err.h"
#include <time.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// RTC driver function table
typedef struct {
    esp_err_t (*init)(void);
    esp_err_t (*get_time)(struct tm *time);
    esp_err_t (*set_time)(const struct tm *time);
    esp_err_t (*get_temp)(float *temp);
    bool (*is_running)(void);
    bool (*lost_power)(void);
} rtc_driver_t;

esp_err_t rtc_driver_init(void);
esp_err_t rtc_get_time(struct tm *time);
esp_err_t rtc_set_time(const struct tm *time);
esp_err_t rtc_get_temp(float *temp);
bool rtc_is_running(void);
bool rtc_lost_power(void);

// Get Unix timestamp from RTC
uint32_t rtc_get_unix_time(void);

// Set Unix timestamp to RTC
esp_err_t rtc_set_unix_time(uint32_t timestamp);

// Sync RTC from NTP
esp_err_t rtc_sync_ntp(void);

// Check RTC drift against system time
esp_err_t rtc_check_drift(int *drift_seconds);

// Enable 32kHz output on RTC (if supported)
esp_err_t rtc_enable_32khz_output(bool enable);

#ifdef __cplusplus
}
#endif