/*
 * ESP32 Alarm System - MCP23S17 Expansor Driver
 * 16-channel GPIO expansor via SPI
 */

#include "expansor_spi.h"
#include "esp_log.h"
#include "driver/spi_master.h"
#include "driver/gpio.h"
#include <string.h>

static const char *TAG = "mcp23s17";

// MCP23S17 registers
#define MCP23S17_IODIRA   0x00
#define MCP23S17_IODIRB   0x01
#define MCP23S17_IPOLA    0x02
#define MCP23S17_IPOLB    0x03
#define MCP23S17_GPINTENA 0x04
#define MCP23S17_GPINTENB 0x05
#define MCP23S17_DEFVALA  0x06
#define MCP23S17_DEFVALB  0x07
#define MCP23S17_INTCONA  0x08
#define MCP23S17_INTCONB  0x09
#define MCP23S17_IOCON    0x0A
#define MCP23S17_GPPUA    0x0C
#define MCP23S17_GPPUB    0x0D
#define MCP23S17_INTFA    0x0E
#define MCP23S17_INTFB    0x0F
#define MCP23S17_INTCAPA  0x10
#define MCP23S17_INTCAPB  0x11
#define MCP23S17_GPIOA    0x12
#define MCP23S17_GPIOB    0x13
#define MCP23S17_OLATA    0x14
#define MCP23S17_OLATB    0x15

// IOCON configuration
#define IOCON_BANK        0x80  // 1 = separate banks, 0 = sequential
#define IOCON_MIRROR      0x40  // 1 = INT pins internally connected
#define IOCON_SEQOP       0x20  // 1 = sequential operation disabled
#define IOCON_DISSLW      0x10  // 1 = slew rate disabled
#define IOCON_HAEN        0x08  // 1 = hardware address enable
#define IOCON_ODR         0x04  // 1 = open-drain INT
#define IOCON_INTPOL      0x02  // 1 = active-high INT

// Low-level SPI functions (with _spi suffix)
esp_err_t expansor_mcp23s17_init_spi(spi_device_handle_t spi_handle, uint8_t address, uint8_t cs_gpio)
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

    // Initialize device
    // Set IOCON: HAEN=1 (hardware address enable), SEQOP=1
    uint8_t iocon_val = IOCON_HAEN | IOCON_SEQOP;
    expansor_mcp23s17_write_reg_spi(spi_handle, cs_gpio, address, MCP23S17_IOCON, iocon_val);

    // Set all pins as inputs with pull-ups
    expansor_mcp23s17_write_reg_spi(spi_handle, cs_gpio, address, MCP23S17_IODIRA, 0xFF);
    expansor_mcp23s17_write_reg_spi(spi_handle, cs_gpio, address, MCP23S17_IODIRB, 0xFF);
    expansor_mcp23s17_write_reg_spi(spi_handle, cs_gpio, address, MCP23S17_GPPUA, 0xFF);
    expansor_mcp23s17_write_reg_spi(spi_handle, cs_gpio, address, MCP23S17_GPPUB, 0xFF);

    // Clear output latches
    expansor_mcp23s17_write_reg_spi(spi_handle, cs_gpio, address, MCP23S17_OLATA, 0x00);
    expansor_mcp23s17_write_reg_spi(spi_handle, cs_gpio, address, MCP23S17_OLATB, 0x00);

    ESP_LOGI(TAG, "MCP23S17 initialized at address %d, CS GPIO %d", address, cs_gpio);
    return ESP_OK;
}

esp_err_t expansor_mcp23s17_write_reg_spi(spi_device_handle_t spi, uint8_t cs_gpio, uint8_t address, uint8_t reg, uint8_t value)
{
    gpio_set_level(cs_gpio, 0);
    
    // Opcode: 0100 A2 A1 A0 0 (write)
    uint8_t opcode = 0x40 | ((address & 0x07) << 1);
    
    uint8_t tx_data[3] = {opcode, reg, value};
    spi_transaction_t trans = {
        .length = 24,
        .tx_buffer = tx_data,
        .flags = SPI_TRANS_USE_TXDATA,
    };
    spi_device_polling_transmit(spi, &trans);
    
    gpio_set_level(cs_gpio, 1);
    return ESP_OK;
}

uint8_t expansor_mcp23s17_read_reg_spi(spi_device_handle_t spi, uint8_t cs_gpio, uint8_t address, uint8_t reg)
{
    gpio_set_level(cs_gpio, 0);
    
    // Opcode: 0100 A2 A1 A0 1 (read)
    uint8_t opcode = 0x41 | ((address & 0x07) << 1);
    
    uint8_t tx_data[3] = {opcode, reg, 0};
    uint8_t rx_data[3] = {0};
    
    spi_transaction_t trans = {
        .length = 24,
        .tx_buffer = tx_data,
        .rx_buffer = rx_data,
    };
    spi_device_polling_transmit(spi, &trans);
    
    gpio_set_level(cs_gpio, 1);
    return rx_data[2];
}

esp_err_t expansor_mcp23s17_read_gpio_spi(spi_device_handle_t spi, uint8_t cs_gpio, uint8_t address, uint16_t *gpio_state)
{
    if (!gpio_state) return ESP_ERR_INVALID_ARG;
    
    uint8_t gpioa = expansor_mcp23s17_read_reg_spi(spi, cs_gpio, address, MCP23S17_GPIOA);
    uint8_t gpiob = expansor_mcp23s17_read_reg_spi(spi, cs_gpio, address, MCP23S17_GPIOB);
    
    *gpio_state = (gpiob << 8) | gpioa;
    return ESP_OK;
}

esp_err_t expansor_mcp23s17_write_gpio_spi(spi_device_handle_t spi, uint8_t cs_gpio, uint8_t address, uint16_t gpio_state)
{
    expansor_mcp23s17_write_reg_spi(spi, cs_gpio, address, MCP23S17_GPIOA, gpio_state & 0xFF);
    expansor_mcp23s17_write_reg_spi(spi, cs_gpio, address, MCP23S17_GPIOB, (gpio_state >> 8) & 0xFF);
    
    // Also update output latches
    expansor_mcp23s17_write_reg_spi(spi, cs_gpio, address, MCP23S17_OLATA, gpio_state & 0xFF);
    expansor_mcp23s17_write_reg_spi(spi, cs_gpio, address, MCP23S17_OLATB, (gpio_state >> 8) & 0xFF);
    return ESP_OK;
}

esp_err_t expansor_mcp23s17_set_direction_spi(spi_device_handle_t spi, uint8_t cs_gpio, uint8_t address, uint16_t direction)
{
    // direction: 1 = input, 0 = output
    expansor_mcp23s17_write_reg_spi(spi, cs_gpio, address, MCP23S17_IODIRA, direction & 0xFF);
    expansor_mcp23s17_write_reg_spi(spi, cs_gpio, address, MCP23S17_IODIRB, (direction >> 8) & 0xFF);
    return ESP_OK;
}

esp_err_t expansor_mcp23s17_set_pullup(spi_device_handle_t spi, uint8_t cs_gpio, uint8_t address, uint16_t pullup)
{
    expansor_mcp23s17_write_reg_spi(spi, cs_gpio, address, MCP23S17_GPPUA, pullup & 0xFF);
    expansor_mcp23s17_write_reg_spi(spi, cs_gpio, address, MCP23S17_GPPUB, (pullup >> 8) & 0xFF);
    return ESP_OK;
}

esp_err_t expansor_mcp23s17_setup_interrupts(spi_device_handle_t spi, uint8_t cs_gpio, uint8_t address, 
                                              uint16_t int_enable, uint16_t int_default, uint16_t int_control)
{
    // int_enable: which pins generate interrupts
    // int_default: default value for comparison (when INTCON=1)
    // int_control: 0 = interrupt on change, 1 = interrupt on mismatch with default
    
    expansor_mcp23s17_write_reg_spi(spi, cs_gpio, address, MCP23S17_GPINTENA, int_enable & 0xFF);
    expansor_mcp23s17_write_reg_spi(spi, cs_gpio, address, MCP23S17_GPINTENB, (int_enable >> 8) & 0xFF);
    
    expansor_mcp23s17_write_reg_spi(spi, cs_gpio, address, MCP23S17_DEFVALA, int_default & 0xFF);
    expansor_mcp23s17_write_reg_spi(spi, cs_gpio, address, MCP23S17_DEFVALB, (int_default >> 8) & 0xFF);
    
    expansor_mcp23s17_write_reg_spi(spi, cs_gpio, address, MCP23S17_INTCONA, int_control & 0xFF);
    expansor_mcp23s17_write_reg_spi(spi, cs_gpio, address, MCP23S17_INTCONB, (int_control >> 8) & 0xFF);
    
    return ESP_OK;
}

esp_err_t expansor_mcp23s17_read_interrupt(spi_device_handle_t spi, uint8_t cs_gpio, uint8_t address, 
                                            uint16_t *int_flags, uint16_t *captured_values)
{
    if (int_flags) {
        uint8_t intfa = expansor_mcp23s17_read_reg_spi(spi, cs_gpio, address, MCP23S17_INTFA);
        uint8_t intfb = expansor_mcp23s17_read_reg_spi(spi, cs_gpio, address, MCP23S17_INTFB);
        *int_flags = (intfb << 8) | intfa;
    }
    
    if (captured_values) {
        uint8_t capta = expansor_mcp23s17_read_reg_spi(spi, cs_gpio, address, MCP23S17_INTCAPA);
        uint8_t captb = expansor_mcp23s17_read_reg_spi(spi, cs_gpio, address, MCP23S17_INTCAPB);
        *captured_values = (captb << 8) | capta;
    }
    
    return ESP_OK;
}

esp_err_t expansor_mcp23s17_read_olat(spi_device_handle_t spi, uint8_t cs_gpio, uint8_t address, uint16_t *olat)
{
    if (!olat) return ESP_ERR_INVALID_ARG;
    
    uint8_t olata = expansor_mcp23s17_read_reg_spi(spi, cs_gpio, address, MCP23S17_OLATA);
    uint8_t olatb = expansor_mcp23s17_read_reg_spi(spi, cs_gpio, address, MCP23S17_OLATB);
    
    *olat = (olatb << 8) | olata;
    return ESP_OK;
}