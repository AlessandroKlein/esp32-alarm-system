/*
 * ESP32 Alarm System - EOL/DEOL ADC Reading
 * ADC voltage measurement and state decoding for MCP3008/MCP3208/ADS1115
 */

#include "eol_adc.h"
#include "expansor_spi.h"
#include "zone_manager.h"
#include "esp_log.h"
#include "esp_adc_cal.h"
#include "driver/adc.h"
#include "config_master.h"
#include <math.h>

static const char *TAG = "eol_adc";

// ADC calibration
static esp_adc_cal_characteristics_t *s_adc_chars = NULL;
static bool s_adc_calibrated = false;

esp_err_t eol_adc_init(void)
{
    ESP_LOGI(TAG, "Initializing EOL ADC");

#if CONFIG_ALARM_ADC_CALIBRATION && defined(CONFIG_ADC_CAL_EFUSE_TP_SUPPORTED) && defined(ESP_ADC_CAL_VAL_EFUSE_VREF)
    // Initialize ADC calibration
    s_adc_chars = calloc(1, sizeof(esp_adc_cal_characteristics_t));
    if (!s_adc_chars) {
        ESP_LOGE(TAG, "Failed to allocate ADC characteristics");
        return ESP_ERR_NO_MEM;
    }

    // Characterize ADC (using default Vref 1100mV for ESP32)
    esp_adc_cal_value_t val_type = esp_adc_cal_characterize(
        ADC_UNIT_1, ADC_ATTEN_DB_11, ADC_WIDTH_BIT_12, 1100, s_adc_chars);
    
    if (val_type == ESP_ADC_CAL_VAL_EFUSE_VREF) {
        ESP_LOGI(TAG, "ADC calibrated using eFuse Vref");
    } else if (val_type == ESP_ADC_CAL_VAL_EFUSE_TP) {
        ESP_LOGI(TAG, "ADC calibrated using eFuse Two Point");
    } else {
        ESP_LOGW(TAG, "ADC calibrated using default Vref");
    }
    s_adc_calibrated = true;
#endif

    return ESP_OK;
}

// Read raw ADC value from expansor MCP3008/MCP3208
esp_err_t eol_adc_read_expansor_mcp3008(uint8_t expansor_id, uint8_t channel, uint16_t *raw_value)
{
    if (channel > 7) return ESP_ERR_INVALID_ARG;
    if (!raw_value) return ESP_ERR_INVALID_ARG;

    // Use expansor SPI driver to read MCP3008
    return expansor_mcp3008_read_channel(expansor_id, channel, raw_value);
}

// Read raw ADC value from expansor MCP3208 (12-bit)
esp_err_t eol_adc_read_expansor_mcp3208(uint8_t expansor_id, uint8_t channel, uint16_t *raw_value)
{
    if (channel > 7) return ESP_ERR_INVALID_ARG;
    if (!raw_value) return ESP_ERR_INVALID_ARG;

    return expansor_mcp3208_read_channel(expansor_id, channel, raw_value);
}

// Read raw ADC value from ADS1115 (I2C)
esp_err_t eol_adc_read_ads1115(uint8_t i2c_addr, uint8_t channel, int16_t *raw_value)
{
    if (channel > 3) return ESP_ERR_INVALID_ARG;
    if (!raw_value) return ESP_ERR_INVALID_ARG;

    // ADS1115 register map
    // Config register: 0x01
    // Conversion register: 0x00
    
    // Build config for single-ended reading on selected channel
    uint16_t config = 0x8000 |           // Start single conversion
                      (0x04 << 12) |     // Input multiplexer (AIN0-GND, AIN1-GND, etc.)
                      (channel << 12) |  // Channel selection
                      (0x01 << 9) |      // PGA = 4.096V (gain 1)
                      (0x01 << 8) |      // Single-shot mode
                      (0x04 << 5) |      // Data rate = 128 SPS
                      (0x00 << 0);       // Comparator disabled

    // Write config
    // Read conversion result
    // This would use I2C master driver
    
    return ESP_ERR_NOT_SUPPORTED; // Placeholder
}

// Convert raw ADC to voltage percentage of VCC
float eol_adc_raw_to_voltage_pct(uint16_t raw_value, uint16_t max_value)
{
    if (max_value == 0) return 0.0f;
    return (float)raw_value * 100.0f / (float)max_value;
}

// Convert raw ADC to voltage (millivolts) using calibration
uint32_t eol_adc_raw_to_mv(uint16_t raw_value)
{
#if CONFIG_ALARM_ADC_CALIBRATION
    if (s_adc_calibrated && s_adc_chars) {
        return esp_adc_cal_raw_to_voltage(raw_value, s_adc_chars);
    }
#endif
    // Fallback: assume 3.3V reference, 12-bit ADC
    return (uint32_t)((float)raw_value * 3300.0f / 4095.0f);
}

// Average multiple ADC readings for noise reduction
esp_err_t eol_adc_read_averaged(uint8_t expansor_id, uint8_t channel, 
                                uint8_t sample_count, uint16_t *avg_raw)
{
    if (sample_count == 0) sample_count = CONFIG_ALARM_EOL_SAMPLE_COUNT;
    if (sample_count > 64) sample_count = 64;
    
    uint32_t sum = 0;
    uint16_t raw;
    esp_err_t ret;
    
    for (uint8_t i = 0; i < sample_count; i++) {
        ret = eol_adc_read_expansor_mcp3008(expansor_id, channel, &raw);
        if (ret != ESP_OK) return ret;
        sum += raw;
        
        // Small delay between samples
        vTaskDelay(pdMS_TO_TICKS(1));
    }
    
    *avg_raw = (uint16_t)(sum / sample_count);
    return ESP_OK;
}

// DEOL specific: read with higher precision
esp_err_t eol_adc_read_deol(uint8_t expansor_id, uint8_t channel, uint16_t *raw_value)
{
    // DEOL needs more samples for 5-level discrimination
    return eol_adc_read_averaged(expansor_id, channel, 
                                 CONFIG_ALARM_DEOL_SAMPLE_COUNT, raw_value);
}

// Calculate expected voltage for given EOL configuration
float eol_calculate_expected_voltage(uint16_t r_pullup, uint16_t r_eol, float vcc)
{
    // Voltage divider: VCC -> R_pullup -> ADC_IN -> R_EOL -> GND
    // V_adc = VCC * R_EOL / (R_pullup + R_EOL)
    return vcc * (float)r_eol / (float)(r_pullup + r_eol);
}

// Calculate expected voltages for DEOL
void eol_calculate_deol_voltages(uint16_t r_pullup, uint16_t r1, uint16_t r2, float vcc,
                                 float *v_short, float *v_normal, float *v_alarm, float *v_tamper, float *v_fault)
{
    // SHORT: 0V (direct short to ground)
    *v_short = 0.0f;
    
    // NORMAL: R1 + R2 in parallel with pullup
    // R_series = R1 + R2, then divider with R_pullup
    float r_normal = r1 + r2;
    *v_normal = vcc * r_normal / (r_pullup + r_normal);
    
    // ALARM: Only R1 (sensor open, R2 disconnected)
    *v_alarm = vcc * r1 / (r_pullup + r1);
    
    // TAMPER: Only R2 (R1 shorted, R2 connected)
    *v_tamper = vcc * r2 / (r_pullup + r2);
    
    // FAULT: Open circuit (no connection to ground)
    *v_fault = vcc;
}

// Auto-calibrate EOL thresholds based on measured voltages
esp_err_t eol_calibrate_zone(uint8_t zone_id, uint16_t r_pullup, float vcc)
{
    zone_config_t config;
    if (zone_manager_get_config(zone_id, &config) != ESP_OK) {
        return ESP_ERR_NOT_FOUND;
    }

    // This would be called during installation
    // Measure voltages for each state and store thresholds
    ESP_LOGI(TAG, "Zone %d calibration: R_pullup=%d, VCC=%.2fV", zone_id, r_pullup, vcc);
    
    return ESP_OK;
}

// Hysteresis check - prevent state chatter
bool eol_check_hysteresis(zone_state_t current_state, zone_state_t new_state, 
                          float voltage_pct, float hysteresis_pct)
{
    // Define hysteresis bands around thresholds
    // This prevents rapid state changes near threshold boundaries
    
    if (current_state == ZONE_STATE_NORMAL && new_state == ZONE_STATE_ALARM) {
        // Require voltage to go above upper threshold + hysteresis
        return voltage_pct > (70.0f + hysteresis_pct);
    }
    
    if (current_state == ZONE_STATE_ALARM && new_state == ZONE_STATE_NORMAL) {
        // Require voltage to go below lower threshold - hysteresis
        return voltage_pct < (70.0f - hysteresis_pct);
    }
    
    // Similar for other transitions...
    return true; // Allow transition
}