/*
 * ESP32 Alarm System - Expansor SPI Management
 * Generic driver for MCP23S17 (GPIO), MCP3008/3208 (ADC), MAX31855 (Temp)
 */

#include "expansor_spi.h"
#include "eol_adc.h"
#include "zone_manager.h"
#include "esp_log.h"
#include "driver/spi_master.h"
#include "driver/gpio.h"
#include "driver/i2c.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "config_master.h"
#include "expansor_ads1115.h"
#include "expansor_mcp23017.h"
#include "expansor_pcf8575.h"
#include "expansor_74hc165.h"
#include "expansor_74hc595.h"
#include "expansor_74lvc138a.h"
#include <string.h>

static const char *TAG = "expansor";

// Forward declarations for static functions
static void expansor_poll_adc_channels(uint8_t index);
static void expansor_poll_gpio(uint8_t index);
static void expansor_poll_temperature(uint8_t index);
static void expansor_poll_ads1115(uint8_t index);
static void expansor_poll_mcp23017(uint8_t index);
static void expansor_poll_pcf8575(uint8_t index);
static void expansor_poll_74hc165(uint8_t index);
static void expansor_spi_auto_detect(void);

#define EXPANSOR_SPI_HOST       (CONFIG_ALARM_EXPANSOR_SPI_HOST == 2 ? SPI2_HOST : SPI3_HOST)
#define EXPANSOR_SPI_CLK        CONFIG_ALARM_EXPANSOR_SPI_CLK_GPIO
#define EXPANSOR_SPI_MISO       CONFIG_ALARM_EXPANSOR_SPI_MISO_GPIO
#define EXPANSOR_SPI_MOSI       CONFIG_ALARM_EXPANSOR_SPI_MOSI_GPIO
#define EXPANSOR_SPI_SPEED_HZ   CONFIG_ALARM_EXPANSOR_SPI_SPEED_HZ

#define MAX_EXPANSORS           CONFIG_ALARM_MAX_EXPANSORS

// Expansor types
#define EXPANSOR_TYPE_NONE      0
#define EXPANSOR_TYPE_MCP23S17  1  // 16 GPIO
#define EXPANSOR_TYPE_MCP3008   2  // 8-ch 10-bit ADC
#define EXPANSOR_TYPE_MCP3208   3  // 8-ch 12-bit ADC
#define EXPANSOR_TYPE_MAX31855  4  // Thermocouple

// MCP23S17 registers
#define MCP23S17_IODIRA   0x00
#define MCP23S17_IODIRB   0x01
#define MCP23S17_GPPUA    0x0C
#define MCP23S17_GPPUB    0x0D
#define MCP23S17_GPIOA    0x12
#define MCP23S17_GPIOB    0x13
#define MCP23S17_OLATA    0x14
#define MCP23S17_OLATB    0x15
#define MCP23S17_IOCON    0x0A

// MCP3008/3208 commands
#define MCP3008_CMD_START     0x01
#define MCP3008_CMD_SGL_DIFF  0x08
#define MCP3008_CMD_D2        0x00
#define MCP3008_CMD_D1        0x10
#define MCP3008_CMD_D0        0x20

static struct {
    spi_device_handle_t handle;
    bool initialized;
    uint8_t count;
    struct {
        uint8_t type;
        uint8_t address;      // Hardware address (0-7 for MCP23S17, I2C addr for I2C expansors)
        uint8_t cs_gpio;      // Chip select GPIO (SPI only)
        uint8_t zone_base;    // Starting zone ID for this expansor
        bool detected;
    } expansors[MAX_EXPANSORS];
    
    // I2C expansor tracking (separate from SPI)
    struct {
        bool initialized;
        uint8_t count;
        // I2C expansor info would be managed by their respective drivers
    } i2c_expansors;
} s_ctx = {0};

esp_err_t expansor_spi_init(void)
{
    ESP_LOGI(TAG, "Initializing Expansor SPI");

    // Configure SPI bus
    spi_bus_config_t buscfg = {
        .miso_io_num = EXPANSOR_SPI_MISO,
        .mosi_io_num = EXPANSOR_SPI_MOSI,
        .sclk_io_num = EXPANSOR_SPI_CLK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = 64,
    };
    esp_err_t ret = spi_bus_initialize(EXPANSOR_SPI_HOST, &buscfg, SPI_DMA_CH_AUTO);
    if (ret != ESP_OK && ret != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(TAG, "SPI bus init failed: %s", esp_err_to_name(ret));
        return ret;
    }

    // For now, use a single CS for all expansors (daisy-chained or multiplexed)
    // In practice, each expansor would have its own CS GPIO
    spi_device_interface_config_t devcfg = {
        .clock_speed_hz = EXPANSOR_SPI_SPEED_HZ,
        .mode = 0,
        .spics_io_num = -1,  // No default CS, we'll control manually
        .queue_size = 4,
        .flags = SPI_DEVICE_HALFDUPLEX,
    };
    ret = spi_bus_add_device(EXPANSOR_SPI_HOST, &devcfg, &s_ctx.handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "SPI device add failed: %s", esp_err_to_name(ret));
        return ret;
    }

    // Auto-detect expansors
    if (CONFIG_ALARM_EXPANSOR_AUTO_DETECT) {
        expansor_spi_auto_detect();
    }

    s_ctx.initialized = true;
    ESP_LOGI(TAG, "Expansor SPI initialized, found %d expansors", s_ctx.count);
    return ESP_OK;
}

static void expansor_spi_auto_detect(void)
{
    ESP_LOGI(TAG, "Auto-detecting expansors...");
    
    // Try to detect MCP23S17 at address 0
    // Note: This needs the SPI handle, which isn't available during auto_detect
    // We'll skip auto-detect for MCP23S17 for now
    // uint8_t iocon = expansor_mcp23s17_read_reg_spi(s_ctx.handle, 1, 0, MCP23S17_IOCON);
    // if (iocon != 0xFF && iocon != 0x00) {
    //     expansor_add(EXPANSOR_TYPE_MCP23S17, 0, 1); // CS GPIO 1 (example)
    //     ESP_LOGI(TAG, "Detected MCP23S17 at address 0");
    // }

    // Try to detect MCP3008
    uint16_t test_val = 0;
    if (expansor_mcp3008_read_channel(0, 0, &test_val) == ESP_OK) {
        expansor_add(EXPANSOR_TYPE_MCP3008, 0, 2); // CS GPIO 2
        ESP_LOGI(TAG, "Detected MCP3008");
    }

    // Try to detect MCP3208
    if (expansor_mcp3208_read_channel(0, 0, &test_val) == ESP_OK) {
        expansor_add(EXPANSOR_TYPE_MCP3208, 0, 3); // CS GPIO 3
        ESP_LOGI(TAG, "Detected MCP3208");
    }
}

esp_err_t expansor_add(uint8_t type, uint8_t address, uint8_t cs_gpio)
{
    if (s_ctx.count >= MAX_EXPANSORS) {
        ESP_LOGE(TAG, "Max expansors reached");
        return ESP_ERR_NO_MEM;
    }

    // Configure CS GPIO
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << cs_gpio),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&io_conf);
    gpio_set_level(cs_gpio, 1); // Deselect by default

    // Use direct assignment to avoid struct type mismatch
    s_ctx.expansors[s_ctx.count].type = type;
    s_ctx.expansors[s_ctx.count].address = address;
    s_ctx.expansors[s_ctx.count].cs_gpio = cs_gpio;
    s_ctx.expansors[s_ctx.count].zone_base = s_ctx.count * 16; // 16 zones per expansor max
    s_ctx.expansors[s_ctx.count].detected = true;

    // Initialize based on type
    switch (type) {
        case EXPANSOR_TYPE_MCP23S17:
            expansor_mcp23s17_init_spi(s_ctx.handle, address, cs_gpio);
            break;
        case EXPANSOR_TYPE_MCP3008:
        case EXPANSOR_TYPE_MCP3208:
            // No special init needed
            break;
        case EXPANSOR_TYPE_MAX31855:
            break;
        case EXPANSOR_TYPE_ADS1115:
            break;
        case EXPANSOR_TYPE_MCP23017:
            break;
        case EXPANSOR_TYPE_PCF8575:
            break;
        case EXPANSOR_TYPE_74HC165:
            break;
        case EXPANSOR_TYPE_74HC595:
            break;
        case EXPANSOR_TYPE_74LVC138A:
            break;
        case EXPANSOR_TYPE_SC16IS750:
            break;
    }

    s_ctx.count++;
    return ESP_OK;
}

esp_err_t expansor_mcp23s17_read_gpio(uint8_t index, uint16_t *gpio_state)
{
    if (!gpio_state) return ESP_ERR_INVALID_ARG;
    if (index >= s_ctx.count) return ESP_ERR_INVALID_ARG;
    if (s_ctx.expansors[index].type != EXPANSOR_TYPE_MCP23S17) return ESP_ERR_INVALID_ARG;
    
    return expansor_mcp23s17_read_gpio_spi(s_ctx.handle, s_ctx.expansors[index].cs_gpio, s_ctx.expansors[index].address, gpio_state);
}

esp_err_t expansor_mcp23s17_write_gpio(uint8_t index, uint16_t gpio_state)
{
    if (index >= s_ctx.count) return ESP_ERR_INVALID_ARG;
    if (s_ctx.expansors[index].type != EXPANSOR_TYPE_MCP23S17) return ESP_ERR_INVALID_ARG;
    
    return expansor_mcp23s17_write_gpio_spi(s_ctx.handle, s_ctx.expansors[index].cs_gpio, s_ctx.expansors[index].address, gpio_state);
}

esp_err_t expansor_mcp23s17_set_direction(uint8_t index, uint16_t direction)
{
    if (index >= s_ctx.count) return ESP_ERR_INVALID_ARG;
    if (s_ctx.expansors[index].type != EXPANSOR_TYPE_MCP23S17) return ESP_ERR_INVALID_ARG;
    
    return expansor_mcp23s17_set_direction_spi(s_ctx.handle, s_ctx.expansors[index].cs_gpio, s_ctx.expansors[index].address, direction);
}

// MCP3008 Functions (10-bit ADC)
esp_err_t expansor_mcp3008_read_channel(uint8_t index, uint8_t channel, uint16_t *value)
{
    if (index >= s_ctx.count) return ESP_ERR_INVALID_ARG;
    if (channel > 7) return ESP_ERR_INVALID_ARG;
    if (!value) return ESP_ERR_INVALID_ARG;
    if (s_ctx.expansors[index].type != EXPANSOR_TYPE_MCP3008 && 
        s_ctx.expansors[index].type != EXPANSOR_TYPE_MCP3208) {
        return ESP_ERR_INVALID_ARG;
    }

    gpio_set_level(s_ctx.expansors[index].cs_gpio, 0);
    
    // Build command: Start(1) + SGL/DIFF(1) + D2(1) + D1(1) + D0(1) + 3 don't care
    uint8_t cmd_byte2 = MCP3008_CMD_START | MCP3008_CMD_SGL_DIFF;
    if (channel & 4) cmd_byte2 |= MCP3008_CMD_D2;
    if (channel & 2) cmd_byte2 |= MCP3008_CMD_D1;
    if (channel & 1) cmd_byte2 |= MCP3008_CMD_D0;
    
    uint8_t tx_data[3] = {0x01, cmd_byte2, 0};
    uint8_t rx_data[3] = {0};
    
    spi_transaction_t trans = {
        .length = 24,
        .tx_buffer = tx_data,
        .rx_buffer = rx_data,
    };
    esp_err_t ret = spi_device_polling_transmit(s_ctx.handle, &trans);
    
    gpio_set_level(s_ctx.expansors[index].cs_gpio, 1);
    
    if (ret != ESP_OK) return ret;
    
    // Result is 10 bits: rx_data[1] (2 bits) + rx_data[2] (8 bits)
    *value = ((rx_data[1] & 0x03) << 8) | rx_data[2];
    return ESP_OK;
}

// MCP3208 Functions (12-bit ADC)
esp_err_t expansor_mcp3208_read_channel(uint8_t index, uint8_t channel, uint16_t *value)
{
    if (index >= s_ctx.count) return ESP_ERR_INVALID_ARG;
    if (channel > 7) return ESP_ERR_INVALID_ARG;
    if (!value) return ESP_ERR_INVALID_ARG;
    if (s_ctx.expansors[index].type != EXPANSOR_TYPE_MCP3208) return ESP_ERR_INVALID_ARG;

    gpio_set_level(s_ctx.expansors[index].cs_gpio, 0);
    
    // MCP3208 command format: Start(1) + SGL/DIFF(1) + D2(1) + D1(1) + D0(1) + 3 don't care
    // Actually MCP3208 uses slightly different format
    uint8_t cmd_byte2 = 0x0C | ((channel >> 2) & 0x01); // Start + SGL + D2
    uint8_t cmd_byte3 = (channel & 0x03) << 6; // D1 + D0 + 6 zeros
    
    uint8_t tx_data[3] = {0x01, cmd_byte2, cmd_byte3};
    uint8_t rx_data[3] = {0};
    
    spi_transaction_t trans = {
        .length = 24,
        .tx_buffer = tx_data,
        .rx_buffer = rx_data,
    };
    esp_err_t ret = spi_device_polling_transmit(s_ctx.handle, &trans);
    
    gpio_set_level(s_ctx.expansors[index].cs_gpio, 1);
    
    if (ret != ESP_OK) return ret;
    
    // Result is 12 bits
    *value = ((rx_data[1] & 0x0F) << 8) | rx_data[2];
    return ESP_OK;
}

// MAX31855 Functions (Thermocouple)
esp_err_t expansor_max31855_read_temp(uint8_t index, float *temp_c, float *internal_temp_c)
{
    if (index >= s_ctx.count) return ESP_ERR_INVALID_ARG;
    if (!temp_c) return ESP_ERR_INVALID_ARG;
    if (s_ctx.expansors[index].type != EXPANSOR_TYPE_MAX31855) return ESP_ERR_INVALID_ARG;

    gpio_set_level(s_ctx.expansors[index].cs_gpio, 0);
    
    uint8_t rx_data[4] = {0};
    spi_transaction_t trans = {
        .length = 32,
        .rx_buffer = rx_data,
    };
    esp_err_t ret = spi_device_polling_transmit(s_ctx.handle, &trans);
    
    gpio_set_level(s_ctx.expansors[index].cs_gpio, 1);
    
    if (ret != ESP_OK) return ret;
    
    // Check fault bit
    if (rx_data[3] & 0x01) {
        return ESP_ERR_INVALID_RESPONSE; // Fault detected
    }
    
    // Parse temperature (14-bit signed, 0.25°C resolution)
    int16_t temp_raw = (rx_data[0] << 8) | rx_data[1];
    temp_raw >>= 2; // Remove status bits
    *temp_c = temp_raw * 0.25f;
    
    if (internal_temp_c) {
        int16_t internal_raw = (rx_data[2] << 8) | rx_data[3];
        internal_raw >>= 4;
        *internal_temp_c = internal_raw * 0.0625f;
    }
    
    return ESP_OK;
}

// Poll all expansors for zone states
void expansor_spi_poll_all(void)
{
    if (!s_ctx.initialized) return;

    for (uint8_t i = 0; i < s_ctx.count; i++) {
        switch (s_ctx.expansors[i].type) {
            case EXPANSOR_TYPE_MCP3008:
            case EXPANSOR_TYPE_MCP3208:
                expansor_poll_adc_channels(i);
                break;
            case EXPANSOR_TYPE_MCP23S17:
                expansor_poll_gpio(i);
                break;
            case EXPANSOR_TYPE_MAX31855:
                expansor_poll_temperature(i);
                break;
            case EXPANSOR_TYPE_ADS1115:
                expansor_poll_ads1115(i);
                break;
            case EXPANSOR_TYPE_MCP23017:
                expansor_poll_mcp23017(i);
                break;
            case EXPANSOR_TYPE_PCF8575:
                expansor_poll_pcf8575(i);
                break;
            case EXPANSOR_TYPE_74HC165:
                expansor_poll_74hc165(i);
                break;
            case EXPANSOR_TYPE_74HC595:
                // Output only, no polling needed
                break;
            case EXPANSOR_TYPE_74LVC138A:
                // Output only, no polling needed
                break;
            case EXPANSOR_TYPE_SC16IS750:
                // Handled by UART ISR, no polling needed
                break;
        }
    }
}

static void expansor_poll_adc_channels(uint8_t index)
{
    for (uint8_t ch = 0; ch < 8; ch++) {
        uint16_t raw_value;
        esp_err_t ret;
        
        if (s_ctx.expansors[index].type == EXPANSOR_TYPE_MCP3208) {
            ret = expansor_mcp3208_read_channel(index, ch, &raw_value);
        } else {
            ret = expansor_mcp3008_read_channel(index, ch, &raw_value);
        }
        
        if (ret == ESP_OK) {
            // Find zone mapped to this expansor/channel
            int8_t zone_id = zone_manager_find_by_expansor_channel(
                s_ctx.expansors[index].address, ch);
            
            if (zone_id > 0) {
                float voltage_pct = eol_adc_raw_to_voltage_pct(raw_value, 
                    s_ctx.expansors[index].type == EXPANSOR_TYPE_MCP3208 ? 4095 : 1023);
                zone_manager_process_adc_reading(zone_id, voltage_pct);
            }
        }
    }
}

static void expansor_poll_gpio(uint8_t index)
{
    uint16_t gpio_state;
    if (expansor_mcp23s17_read_gpio(index, &gpio_state) == ESP_OK) {
        // Process digital zone states
        // This would check for zone state changes on GPIO pins
    }
}

static void expansor_poll_temperature(uint8_t index)
{
    float temp_c, internal_c;
    if (expansor_max31855_read_temp(index, &temp_c, &internal_c) == ESP_OK) {
        // Check for fire alarm thresholds
        // Generate events if temp exceeds limits
    }
}

// I2C ADC Polling
static void expansor_poll_ads1115(uint8_t index)
{
    for (uint8_t ch = 0; ch < 4; ch++) {
        int16_t raw_value;
        if (expansor_ads1115_read_channel(index, ch, &raw_value) == ESP_OK) {
            // Find zone mapped to this expansor/channel
            int8_t zone_id = zone_manager_find_by_expansor_channel(
                s_ctx.expansors[index].address, ch);
            
            if (zone_id > 0) {
                // ADS1115 is 16-bit signed, convert to percentage
                // Full scale depends on gain, but we use raw_to_voltage_pct with max_value
                // For EOL, we typically use 4.096V range = 32767 max
                float voltage_pct = eol_adc_raw_to_voltage_pct(raw_value + 32768, 65535);
                zone_manager_process_adc_reading(zone_id, voltage_pct);
            }
        }
    }
}

// I2C GPIO Polling - MCP23017
static void expansor_poll_mcp23017(uint8_t index)
{
    uint16_t gpio_state;
    if (expansor_mcp23017_read_gpio(index, &gpio_state) == ESP_OK) {
        // Process digital zone states from GPIO
        // Check each bit for zone state changes
        for (uint8_t pin = 0; pin < 16; pin++) {
            int8_t zone_id = zone_manager_find_by_expansor_channel(
                s_ctx.expansors[index].address, pin);
            if (zone_id > 0) {
                bool pin_state = (gpio_state & (1 << pin)) != 0;
                zone_state_t state = pin_state ? ZONE_STATE_ALARM : ZONE_STATE_NORMAL;
                zone_manager_process_adc_reading(zone_id, state == ZONE_STATE_ALARM ? 100.0f : 0.0f);
            }
        }
    }
}

// I2C GPIO Polling - PCF8575
static void expansor_poll_pcf8575(uint8_t index)
{
    uint16_t gpio_state;
    if (expansor_pcf8575_read_gpio(index, &gpio_state) == ESP_OK) {
        // Process digital zone states from GPIO
        for (uint8_t pin = 0; pin < 16; pin++) {
            int8_t zone_id = zone_manager_find_by_expansor_channel(
                s_ctx.expansors[index].address, pin);
            if (zone_id > 0) {
                bool pin_state = (gpio_state & (1 << pin)) != 0;
                zone_state_t state = pin_state ? ZONE_STATE_ALARM : ZONE_STATE_NORMAL;
                zone_manager_process_adc_reading(zone_id, state == ZONE_STATE_ALARM ? 100.0f : 0.0f);
            }
        }
    }
}

// SPI Shift Register Input Polling - 74HC165
static void expansor_poll_74hc165(uint8_t index)
{
    uint8_t data;
    if (expansor_74hc165_read(index, &data) == ESP_OK) {
        for (uint8_t pin = 0; pin < 8; pin++) {
            int8_t zone_id = zone_manager_find_by_expansor_channel(
                s_ctx.expansors[index].address, pin);
            if (zone_id > 0) {
                bool pin_state = (data & (1 << pin)) != 0;
                zone_state_t state = pin_state ? ZONE_STATE_ALARM : ZONE_STATE_NORMAL;
                zone_manager_process_adc_reading(zone_id, state == ZONE_STATE_ALARM ? 100.0f : 0.0f);
            }
        }
    }
}

// SPI Shift Register Output Polling - 74HC595 (no polling needed, output only)
// static void expansor_poll_74hc595(uint8_t index) { }

// SPI Decoder Polling - 74LVC138A (no polling needed, output only)
// static void expansor_poll_74lvc138a(uint8_t index) { }

// UART Bridge Polling - SC16IS750 (handled by UART ISR)
// static void expansor_poll_sc16is750(uint8_t index) { }

uint8_t expansor_spi_get_count(void)
{
    return s_ctx.count;
}

esp_err_t expansor_spi_get_info(uint8_t index, expansor_info_t *info)
{
    if (index >= s_ctx.count || !info) return ESP_ERR_INVALID_ARG;
    
    info->type = s_ctx.expansors[index].type;
    info->address = s_ctx.expansors[index].address;
    info->cs_gpio = s_ctx.expansors[index].cs_gpio;
    info->zone_base = s_ctx.expansors[index].zone_base;
    info->detected = s_ctx.expansors[index].detected;
    
    return ESP_OK;
}

esp_err_t expansor_spi_deinit(void)
{
    if (!s_ctx.initialized) return ESP_OK;
    
    spi_bus_remove_device(s_ctx.handle);
    // spi_bus_free(EXPANSOR_SPI_HOST); // Might be shared
    
    s_ctx.initialized = false;
    return ESP_OK;
}