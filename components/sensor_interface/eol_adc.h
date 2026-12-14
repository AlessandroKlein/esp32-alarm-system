/*
 * ESP32 Alarm System - EOL/DEOL ADC Header
 */

#pragma once

#include "esp_err.h"
#include "alarm_types.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t eol_adc_init(void);

esp_err_t eol_adc_read_expansor_mcp3008(uint8_t expansor_id, uint8_t channel, uint16_t *raw_value);
esp_err_t eol_adc_read_expansor_mcp3208(uint8_t expansor_id, uint8_t channel, uint16_t *raw_value);
esp_err_t eol_adc_read_ads1115(uint8_t i2c_addr, uint8_t channel, int16_t *raw_value);

float eol_adc_raw_to_voltage_pct(uint16_t raw_value, uint16_t max_value);
uint32_t eol_adc_raw_to_mv(uint16_t raw_value);

esp_err_t eol_adc_read_averaged(uint8_t expansor_id, uint8_t channel, 
                                uint8_t sample_count, uint16_t *avg_raw);
esp_err_t eol_adc_read_deol(uint8_t expansor_id, uint8_t channel, uint16_t *raw_value);

float eol_calculate_expected_voltage(uint16_t r_pullup, uint16_t r_eol, float vcc);
void eol_calculate_deol_voltages(uint16_t r_pullup, uint16_t r1, uint16_t r2, float vcc,
                                 float *v_short, float *v_normal, float *v_alarm, float *v_tamper, float *v_fault);

esp_err_t eol_calibrate_zone(uint8_t zone_id, uint16_t r_pullup, float vcc);
bool eol_check_hysteresis(zone_state_t current_state, zone_state_t new_state, 
                          float voltage_pct, float hysteresis_pct);

#ifdef __cplusplus
}
#endif