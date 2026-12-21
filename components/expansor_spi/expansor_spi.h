/*
 * ESP32 Alarm System - Expansor SPI Header
 */

#pragma once

#include "esp_err.h"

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

esp_err_t expansor_spi_init(void);
esp_err_t expansor_add(uint8_t type, uint8_t address, uint8_t cs_gpio);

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