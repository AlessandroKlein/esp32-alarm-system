/*
 * ESP32 Alarm System - Zone Manager Header
 */

#pragma once

#include "alarm_types.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t zone_manager_init(void);
esp_err_t zone_manager_get_config(uint8_t zone_id, zone_config_t *config);
esp_err_t zone_manager_update_config(uint8_t zone_id, const zone_config_t *config);
esp_err_t zone_manager_set_enabled(uint8_t zone_id, bool enabled);
zone_state_t zone_manager_get_state(uint8_t zone_id);
esp_err_t zone_manager_set_state(uint8_t zone_id, zone_state_t state);
zone_state_t zone_decode_eol_voltage(uint8_t zone_id, float voltage_vcc_pct);
void zone_manager_process_adc_reading(uint8_t zone_id, float voltage_vcc_pct);
esp_err_t zone_manager_get_all_states(zone_state_t *states, uint8_t max_zones);
esp_err_t zone_manager_get_all_configs(zone_config_t *configs, uint8_t max_zones);
int8_t zone_manager_find_by_expansor_channel(uint8_t expansor_id, uint8_t adc_channel);
uint8_t zone_manager_get_enabled_count(void);
esp_err_t zone_manager_validate_config(const zone_config_t *config);

// Bypass bitmap functions
esp_err_t zone_manager_restore_bypass_bitmap(uint8_t index, uint32_t bitmap);
uint32_t zone_manager_get_bypass_bitmap(uint8_t index);

#ifdef __cplusplus
}
#endif