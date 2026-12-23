/*
 * ESP32 Alarm System - Alarm State Machine Header
 */

#pragma once

#include "alarm_types.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

// State Machine
esp_err_t alarm_state_machine_init(void);
void alarm_state_machine_tick(void);
void alarm_state_machine_handle_event(const alarm_event_t *event);
void alarm_state_machine_handle_config_change(const config_change_t *change);
alarm_state_t alarm_get_state(void);
esp_err_t alarm_arm(arm_mode_t mode, bool force);
esp_err_t alarm_disarm(uint8_t user_id, const uint8_t *pin_hash);
esp_err_t alarm_trigger(uint8_t zone_id, event_type_t type);
void alarm_siren_stop(void);

// Timers
esp_err_t alarm_timers_init(void);
void alarm_start_exit_delay(uint32_t seconds);
void alarm_start_entry_delay(uint32_t seconds);
void alarm_start_siren_timeout(uint32_t seconds);
void alarm_start_lockout(uint32_t minutes);
void alarm_start_auto_rearm(uint32_t seconds);
void alarm_cancel_all_timers(void);

// Zone Response
zone_response_t zone_get_effective_response(uint8_t zone_id, alarm_state_t state);
bool zone_should_trigger(uint8_t zone_id, alarm_state_t state, zone_state_t zone_state);

// Bypass
esp_err_t zone_bypass(uint8_t zone_id, bool bypass);
bool zone_is_bypassed(uint8_t zone_id);
void zone_unbypass_all(void);
uint8_t zone_get_bypassed_count(void);

// Utilities
const char *alarm_state_to_string(alarm_state_t state);
const char *zone_state_to_string(zone_state_t state);
const char *zone_type_to_string(zone_type_t type);

// CRC16 for persistence validation
uint16_t crc16_calculate(const uint8_t *data, size_t len);

#ifdef __cplusplus
}
#endif