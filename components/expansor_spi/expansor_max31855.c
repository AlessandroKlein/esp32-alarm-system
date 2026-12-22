/*
 * ESP32 Alarm System - MAX31855/MAX31865 Temperature Sensor Driver
 * Thermocouple (MAX31855) or RTD (MAX31865) via SPI
 */

#include "expansor_spi.h"
#include "esp_log.h"
#include "driver/spi_master.h"
#include "driver/gpio.h"
#include <string.h>

static const char *TAG = "max31855";

// Forward declarations for internal static functions
static void max31865_write_reg(spi_device_handle_t spi, uint8_t cs_gpio, uint8_t reg, uint8_t value);
static uint8_t max31865_read_reg(spi_device_handle_t spi, uint8_t cs_gpio, uint8_t reg);

esp_err_t expansor_max31855_init_spi(spi_device_handle_t spi_handle, uint8_t cs_gpio)
{
    // Configure CS GPIO
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << cs_gpio),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&io_conf);
    gpio_set_level(cs_gpio, 1);

    // Test communication
    float temp_c, internal_c;
    esp_err_t ret = expansor_max31855_read_temp_spi(spi_handle, cs_gpio, &temp_c, &internal_c);
    if (ret != ESP_OK && ret != ESP_ERR_INVALID_RESPONSE) {
        ESP_LOGW(TAG, "MAX31855 test read failed on CS GPIO %d: %s", cs_gpio, esp_err_to_name(ret));
        return ret;
    }

    ESP_LOGI(TAG, "MAX31855 initialized on CS GPIO %d", cs_gpio);
    return ESP_OK;
}

esp_err_t expansor_max31855_read_temp_spi(spi_device_handle_t spi, uint8_t cs_gpio, 
                                           float *temp_c, float *internal_temp_c)
{
    if (!temp_c) return ESP_ERR_INVALID_ARG;

    gpio_set_level(cs_gpio, 0);
    
    uint8_t rx_data[4] = {0};
    spi_transaction_t trans = {
        .length = 32,
        .rx_buffer = rx_data,
    };
    esp_err_t ret = spi_device_polling_transmit(spi, &trans);
    
    gpio_set_level(cs_gpio, 1);
    
    if (ret != ESP_OK) return ret;
    
    // Check fault bit (bit 0 of byte 3)
    if (rx_data[3] & 0x01) {
        // Fault detected - decode fault type
        uint8_t fault = rx_data[3] >> 1;
        ESP_LOGW(TAG, "MAX31855 fault detected: 0x%02X", fault);
        return ESP_ERR_INVALID_RESPONSE;
    }
    
    // Parse thermocouple temperature (14-bit signed, 0.25°C resolution)
    // Data format: Byte 0-1 = thermocouple temp (14 bits + 2 status bits)
    int16_t temp_raw = (rx_data[0] << 8) | rx_data[1];
    temp_raw >>= 2; // Remove bottom 2 status bits
    *temp_c = temp_raw * 0.25f;
    
    // Parse internal temperature (12-bit signed, 0.0625°C resolution)
    if (internal_temp_c) {
        int16_t internal_raw = (rx_data[2] << 8) | rx_data[3];
        internal_raw >>= 4; // Remove bottom 4 bits
        *internal_temp_c = internal_raw * 0.0625f;
    }
    
    return ESP_OK;
}

esp_err_t expansor_max31865_init_spi(spi_device_handle_t spi_handle, uint8_t cs_gpio, 
                                      uint8_t wires, float r_ref, float r_nominal)
{
    // Configure CS GPIO
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << cs_gpio),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&io_conf);
    gpio_set_level(cs_gpio, 1);

    // Configure MAX31865
    // Configuration register: 0x00
    uint8_t config = 0xC0; // V_BIAS=1, 50Hz filter, single shot
    if (wires == 3) config |= 0x10; // 3-wire
    else if (wires == 4) config |= 0x20; // 4-wire
    
    max31865_write_reg(spi_handle, cs_gpio, 0x00, config);
    
    ESP_LOGI(TAG, "MAX31865 initialized on CS GPIO %d (%d-wire)", cs_gpio, wires);
    return ESP_OK;
}

static void max31865_write_reg(spi_device_handle_t spi, uint8_t cs_gpio, uint8_t reg, uint8_t value)
{
    gpio_set_level(cs_gpio, 0);
    
    uint8_t tx_data[2] = {reg | 0x80, value}; // Write bit = 1
    spi_transaction_t trans = {
        .length = 16,
        .tx_buffer = tx_data,
    };
    spi_device_polling_transmit(spi, &trans);
    
    gpio_set_level(cs_gpio, 1);
}

static uint8_t max31865_read_reg(spi_device_handle_t spi, uint8_t cs_gpio, uint8_t reg)
{
    gpio_set_level(cs_gpio, 0);
    
    uint8_t tx_data[2] = {reg & 0x7F, 0}; // Read bit = 0
    uint8_t rx_data[2] = {0};
    spi_transaction_t trans = {
        .length = 16,
        .tx_buffer = tx_data,
        .rx_buffer = rx_data,
    };
    spi_device_polling_transmit(spi, &trans);
    
    gpio_set_level(cs_gpio, 1);
    return rx_data[1];
}

esp_err_t expansor_max31865_read_temp_spi(spi_device_handle_t spi, uint8_t cs_gpio,
                                           float r_ref, float r_nominal,
                                           float *temp_c, float *rtd_resistance)
{
    if (!temp_c) return ESP_ERR_INVALID_ARG;

    // Trigger single shot conversion
    uint8_t config = max31865_read_reg(spi, cs_gpio, 0x00);
    config |= 0x40; // 1SHOT bit
    max31865_write_reg(spi, cs_gpio, 0x00, config);
    
    // Wait for conversion (max 100ms)
    vTaskDelay(pdMS_TO_TICKS(100));
    
    // Read RTD MSB/LSB registers (0x01, 0x02)
    uint8_t rtd_msb = max31865_read_reg(spi, cs_gpio, 0x01);
    uint8_t rtd_lsb = max31865_read_reg(spi, cs_gpio, 0x02);
    
    uint16_t rtd_adc = (rtd_msb << 8) | rtd_lsb;
    rtd_adc >>= 1; // Remove fault bit
    
    // Calculate resistance: R_RTD = (ADC / 32768) * R_REF
    float resistance = (float)rtd_adc * r_ref / 32768.0f;
    
    if (rtd_resistance) *rtd_resistance = resistance;
    
    // Convert resistance to temperature (Callendar-Van Dusen equation for PT100/PT1000)
    // Simplified linear approximation for PT100: R = R0 * (1 + alpha * T)
    // alpha = 0.00385 for PT100
    float alpha = 0.00385f;
    *temp_c = (resistance / r_nominal - 1.0f) / alpha;
    
    // Check fault register (0x07)
    uint8_t fault = max31865_read_reg(spi, cs_gpio, 0x07);
    if (fault & 0x80) { // Any fault
        ESP_LOGW(TAG, "MAX31865 fault: 0x%02X", fault);
        return ESP_ERR_INVALID_RESPONSE;
    }
    
    return ESP_OK;
}