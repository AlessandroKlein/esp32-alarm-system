/*
 * ESP32 Alarm System - Siren Control Header
 */

#pragma once

#include "esp_err.h"
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    SIREN_PATTERN_CONTINUOUS = 0,
    SIREN_PATTERN_PULSED = 1,        // 1 Hz
    SIREN_PATTERN_TEMPORAL3 = 2,     // Fire pattern: 3 pulses, pause, repeat
    SIREN_PATTERN_CUSTOM = 3,
} siren_pattern_t;

esp_err_t siren_control_init(void);
esp_err_t siren_control_start(siren_pattern_t pattern);
esp_err_t siren_control_stop(void);
esp_err_t siren_control_set_timeout(uint32_t timeout_ms);
bool siren_control_is_active(void);
bool siren_control_check_tamper(void);
void siren_control_poll_tamper(void);

#ifdef __cplusplus
}
#endif