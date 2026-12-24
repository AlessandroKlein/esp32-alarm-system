/*
 * ESP32 Alarm System - Expansor SPI Header
 *
 * Provides a unified interface for SPI/I2C expansors (MCP23S17, MCP3008,
 * MCP3208, MAX31855, ADS1115, MCP23017, PCF8575, 74HC165, 74HC595,
 * 74LVC138A, SC16IS750). Used for zone inputs, siren outputs, and ADC
 * reading across all ESP32 targets.
 */

#pragma once

#include "esp_err.h"
#include "driver/spi_master.h"
#include "driver/gpio.h"
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint8_t type;
    uint8_t address;
    uint8_t cs_gpio;
    uint8_t zone_base;
    bool detected;
} expansor_info_t;

#define EXPANSOR_TYPE_NONE      0
#define EXPANSOR_TYPE_MCP23S17  1
#define EXPANSOR_TYPE_MCP3008   2
#define EXPANSOR_TYPE_MCP3208   3
#define EXPANSOR_TYPE_MAX31855  4
#define EXPANSOR_TYPE_ADS1115   5   // I2C ADC
#define EXPANSOR_TYPE_MCP23017  6   // I2C GPIO
#define EXPANSOR_TYPE_PCF8575   7   // I2C GPIO
#define EXPANSOR_TYPE_74HC165   8   // SPI shift register input
#define EXPANSOR_TYPE_74HC595   9   // SPI shift register output
#define EXPANSOR_TYPE_74LVC138A 10  // SPI decoder
#define EXPANSOR_TYPE_SC16IS750 11  // UART-I2C/SPI bridge

esp_err_t expansor_spi_init(void);
esp_err_t expansor_add(uint8_t type, uint8_t address, uint8_t cs_gpio);

// Low-level SPI functions (for use by expansor_spi.c)
esp_err_t expansor_mcp23s17_init_spi(spi_device_handle_t spi_handle, uint8_t address, uint8_t cs_gpio);
esp_err_t expansor_mcp23s17_write_reg_spi(spi_device_handle_t spi, uint8_t cs_gpio, uint8_t address, uint8_t reg, uint8_t value);
uint8_t expansor_mcp23s17_read_reg_spi(spi_device_handle_t spi, uint8_t cs_gpio, uint8_t address, uint8_t reg);
esp_err_t expansor_mcp23s17_read_gpio_spi(spi_device_handle_t spi, uint8_t cs_gpio, uint8_t address, uint16_t *gpio_state);
esp_err_t expansor_mcp23s17_write_gpio_spi(spi_device_handle_t spi, uint8_t cs_gpio, uint8_t address, uint16_t gpio_state);
esp_err_t expansor_mcp23s17_set_direction_spi(spi_device_handle_t spi, uint8_t cs_gpio, uint8_t address, uint16_t direction);

esp_err_t expansor_mcp3008_init_spi(spi_device_handle_t spi_handle, uint8_t cs_gpio);
esp_err_t expansor_mcp3208_init_spi(spi_device_handle_t spi_handle, uint8_t cs_gpio);
esp_err_t expansor_mcp3008_read_channel_spi(spi_device_handle_t spi, uint8_t cs_gpio, uint8_t channel, uint16_t *value);
esp_err_t expansor_mcp3208_read_channel_spi(spi_device_handle_t spi, uint8_t cs_gpio, uint8_t channel, uint16_t *value);

esp_err_t expansor_max31855_init_spi(spi_device_handle_t spi_handle, uint8_t cs_gpio);
esp_err_t expansor_max31855_read_temp_spi(spi_device_handle_t spi, uint8_t cs_gpio, float *temp_c, float *internal_temp_c);
esp_err_t expansor_max31865_init_spi(spi_device_handle_t spi_handle, uint8_t cs_gpio, uint8_t wires, float r_ref, float r_nominal);
esp_err_t expansor_max31865_read_temp_spi(spi_device_handle_t spi, uint8_t cs_gpio, float r_ref, float r_nominal, float *temp_c, float *rtd_resistance);

// Public API (uses index from expansor_spi context)
esp_err_t expansor_mcp23s17_read_gpio(uint8_t index, uint16_t *gpio_state);
esp_err_t expansor_mcp23s17_write_gpio(uint8_t index, uint16_t gpio_state);
esp_err_t expansor_mcp23s17_set_direction(uint8_t index, uint16_t direction);

esp_err_t expansor_mcp3008_read_channel(uint8_t index, uint8_t channel, uint16_t *value);
esp_err_t expansor_mcp3208_read_channel(uint8_t index, uint8_t channel, uint16_t *value);

esp_err_t expansor_max31855_read_temp(uint8_t index, float *temp_c, float *internal_temp_c);

void expansor_spi_poll_all(void);
uint8_t expansor_spi_get_count(void);
esp_err_t expansor_spi_get_info(uint8_t index, expansor_info_t *info);
esp_err_t expansor_spi_deinit(void);

#ifdef __cplusplus
}
#endif