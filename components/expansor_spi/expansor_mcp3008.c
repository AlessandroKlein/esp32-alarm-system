/*
 * ESP32 Alarm System - MCP3008/MCP3208 ADC Expansor Driver
 * 8-channel 10/12-bit ADC via SPI
 */

#include "expansor_spi.h"
#include "esp_log.h"
#include "driver/spi_master.h"
#include "driver/gpio.h"
#include <string.h>

static const char *TAG = "mcp3008";

// MCP3008/3208 commands
#define MCP3008_CMD_START     0x01
#define MCP3008_CMD_SGL_DIFF  0x08
#define MCP3008_CMD_D2        0x00
#define MCP3008_CMD_D1        0x10
#define MCP3008_CMD_D0        0x20

// MCP3208 specific
#define MCP3208_CMD_START     0x01
#define MCP3208_CMD_SGL       0x04
#define MCP3208_CMD_CH_SHIFT  6

esp_err_t expansor_mcp3008_init_spi(spi_device_handle_t spi_handle, uint8_t cs_gpio)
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

    // Test communication by reading a channel
    uint16_t test_val;
    esp_err_t ret = expansor_mcp3008_read_channel_spi(spi_handle, cs_gpio, 0, &test_val);
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "MCP3008 test read failed on CS GPIO %d", cs_gpio);
        return ret;
    }

    ESP_LOGI(TAG, "MCP3008 initialized on CS GPIO %d", cs_gpio);
    return ESP_OK;
}

esp_err_t expansor_mcp3208_init_spi(spi_device_handle_t spi_handle, uint8_t cs_gpio)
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
    uint16_t test_val;
    esp_err_t ret = expansor_mcp3208_read_channel_spi(spi_handle, cs_gpio, 0, &test_val);
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "MCP3208 test read failed on CS GPIO %d", cs_gpio);
        return ret;
    }

    ESP_LOGI(TAG, "MCP3208 initialized on CS GPIO %d", cs_gpio);
    return ESP_OK;
}

esp_err_t expansor_mcp3008_read_channel_spi(spi_device_handle_t spi, uint8_t cs_gpio, uint8_t channel, uint16_t *value)
{
    if (channel > 7) return ESP_ERR_INVALID_ARG;
    if (!value) return ESP_ERR_INVALID_ARG;

    gpio_set_level(cs_gpio, 0);
    
    // Build command byte 2: Start + SGL/DIFF + D2 + D1 + D0
    uint8_t cmd_byte2 = MCP3008_CMD_START | MCP3008_CMD_SGL_DIFF;
    if (channel & 4) cmd_byte2 |= MCP3008_CMD_D2;
    if (channel & 2) cmd_byte2 |= MCP3008_CMD_D1;
    if (channel & 1) cmd_byte2 |= MCP3008_CMD_D0;
    
    uint8_t tx_data[3] = {MCP3008_CMD_START, cmd_byte2, 0};
    uint8_t rx_data[3] = {0};
    
    spi_transaction_t trans = {
        .length = 24,
        .tx_buffer = tx_data,
        .rx_buffer = rx_data,
    };
    esp_err_t ret = spi_device_polling_transmit(spi, &trans);
    
    gpio_set_level(cs_gpio, 1);
    
    if (ret != ESP_OK) return ret;
    
    // Result is 10 bits: rx_data[1] (bits 1-0) + rx_data[2] (bits 9-2)
    *value = ((rx_data[1] & 0x03) << 8) | rx_data[2];
    return ESP_OK;
}

esp_err_t expansor_mcp3208_read_channel_spi(spi_device_handle_t spi, uint8_t cs_gpio, uint8_t channel, uint16_t *value)
{
    if (channel > 7) return ESP_ERR_INVALID_ARG;
    if (!value) return ESP_ERR_INVALID_ARG;

    gpio_set_level(cs_gpio, 0);
    
    // MCP3208 command format:
    // Byte 1: Start bit (1) + SGL/DIFF (1) + D2 (1) = 0b00000110 = 0x06 for single-ended
    // Actually: Start=1, SGL/DIFF=1 (single-ended), D2=bit 2 of channel
    uint8_t byte1 = 0x01;  // Start bit
    uint8_t byte2 = 0xC0 | ((channel & 0x04) << 5); // SGL=1, D2=channel[2]
    uint8_t byte3 = (channel & 0x03) << 6; // D1, D0
    
    uint8_t tx_data[3] = {byte1, byte2, byte3};
    uint8_t rx_data[3] = {0};
    
    spi_transaction_t trans = {
        .length = 24,
        .tx_buffer = tx_data,
        .rx_buffer = rx_data,
    };
    esp_err_t ret = spi_device_polling_transmit(spi, &trans);
    
    gpio_set_level(cs_gpio, 1);
    
    if (ret != ESP_OK) return ret;
    
    // Result is 12 bits: rx_data[1] (bits 3-0) + rx_data[2] (bits 11-4)
    *value = ((rx_data[1] & 0x0F) << 8) | rx_data[2];
    return ESP_OK;
}

esp_err_t expansor_mcp3008_read_all_channels_spi(spi_device_handle_t spi, uint8_t cs_gpio, uint16_t *values)
{
    if (!values) return ESP_ERR_INVALID_ARG;
    
    for (int ch = 0; ch < 8; ch++) {
        esp_err_t ret = expansor_mcp3008_read_channel_spi(spi, cs_gpio, ch, &values[ch]);
        if (ret != ESP_OK) return ret;
    }
    return ESP_OK;
}

esp_err_t expansor_mcp3208_read_all_channels_spi(spi_device_handle_t spi, uint8_t cs_gpio, uint16_t *values)
{
    if (!values) return ESP_ERR_INVALID_ARG;
    
    for (int ch = 0; ch < 8; ch++) {
        esp_err_t ret = expansor_mcp3208_read_channel_spi(spi, cs_gpio, ch, &values[ch]);
        if (ret != ESP_OK) return ret;
    }
    return ESP_OK;
}

float expansor_mcp3008_raw_to_voltage(uint16_t raw, float vref)
{
    return (float)raw * vref / 1023.0f;
}

float expansor_mcp3208_raw_to_voltage(uint16_t raw, float vref)
{
    return (float)raw * vref / 4095.0f;
}

float expansor_mcp3008_raw_to_voltage_pct(uint16_t raw)
{
    return (float)raw * 100.0f / 1023.0f;
}

float expansor_mcp3208_raw_to_voltage_pct(uint16_t raw)
{
    return (float)raw * 100.0f / 4095.0f;
}