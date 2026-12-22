/*
 * ESP32 Alarm System - SC16IS750 UART-I2C/SPI Bridge Driver
 * Puente UART a I2C/SPI para expansión de periféricos
 */

#include "expansor_sc16is750.h"
#include "esp_log.h"
#include "driver/i2c.h"
#include "driver/spi_master.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <string.h>

static const char *TAG = "sc16is750";

#define SC16IS750_MAX_DEVICES   8
#define SC16IS750_I2C_PORT      I2C_NUM_0
#define SC16IS750_I2C_FREQ_HZ   400000

/* Registros SC16IS750 */
#define SC16IS750_REG_RHR       0x00  // Receive Holding Register
#define SC16IS750_REG_THR       0x00  // Transmit Holding Register
#define SC16IS750_REG_IER       0x01  // Interrupt Enable Register
#define SC16IS750_REG_FCR       0x02  // FIFO Control Register
#define SC16IS750_REG_LCR       0x03  // Line Control Register
#define SC16IS750_REG_MCR       0x04  // Modem Control Register
#define SC16IS750_REG_LSR       0x05  // Line Status Register
#define SC16IS750_REG_MSR       0x06  // Modem Status Register
#define SC16IS750_REG_SPR       0x07  // Scratchpad Register
#define SC16IS750_REG_TCR       0x06  // Trigger Control Register
#define SC16IS750_REG_TLR       0x07  // Trigger Level Register
#define SC16IS750_REG_TXLVL     0x08  // Transmit FIFO Level
#define SC16IS750_REG_RXLVL     0x09  // Receive FIFO Level
#define SC16IS750_REG_IODIR     0x0A  // I/O Direction
#define SC16IS750_REG_IOSTATE   0x0B  // I/O State
#define SC16IS750_REG_IOINTENA  0x0C  // I/O Interrupt Enable
#define SC16IS750_REG_IOCONTROL 0x0D  // I/O Control
#define SC16IS750_REG_EFCR      0x0E  // Enhanced Feature Control
#define SC16IS750_REG_IIR       0x0F  // Interrupt Identification Register

/* Tabla de dispositivos SC16IS750 */
static sc16is750_info_t s_sc16is750_devices[SC16IS750_MAX_DEVICES] = {0};
static uint8_t s_sc16is750_count = 0;
static bool s_i2c_initialized = false;
static spi_device_handle_t s_spi_handle = NULL;

static esp_err_t sc16is750_write_reg_i2c(uint8_t device_idx, uint8_t reg, uint8_t value)
{
    if (device_idx >= s_sc16is750_count) return ESP_ERR_INVALID_ARG;
    uint8_t i2c_addr = s_sc16is750_devices[device_idx].addr;
    uint8_t write_buf[2] = {reg | 0x80, value}; // Bit 7 = 1 para escritura

    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (i2c_addr << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write(cmd, write_buf, 2, true);
    i2c_master_stop(cmd);
    esp_err_t ret = i2c_master_cmd_begin(SC16IS750_I2C_PORT, cmd, pdMS_TO_TICKS(100));
    i2c_cmd_link_delete(cmd);
    return ret;
}

static esp_err_t sc16is750_read_reg_i2c(uint8_t device_idx, uint8_t reg, uint8_t *value)
{
    if (device_idx >= s_sc16is750_count || !value) return ESP_ERR_INVALID_ARG;
    uint8_t i2c_addr = s_sc16is750_devices[device_idx].addr;
    uint8_t write_buf = reg & 0x7F; // Bit 7 = 0 para lectura

    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (i2c_addr << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, write_buf, true);
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (i2c_addr << 1) | I2C_MASTER_READ, true);
    i2c_master_read(cmd, value, 1, I2C_MASTER_LAST_NACK);
    i2c_master_stop(cmd);
    esp_err_t ret = i2c_master_cmd_begin(SC16IS750_I2C_PORT, cmd, pdMS_TO_TICKS(100));
    i2c_cmd_link_delete(cmd);
    return ret;
}

esp_err_t expansor_sc16is750_init(uint8_t device_id, uint8_t addr,
                                   bool use_i2c, uint8_t sda_gpio, uint8_t scl_gpio)
{
    ESP_LOGI(TAG, "Inicializando SC16IS750 device_id=%d addr=0x%02X %s",
             device_id, addr, use_i2c ? "I2C" : "SPI");

    if (s_sc16is750_count >= SC16IS750_MAX_DEVICES) {
        ESP_LOGE(TAG, "Máximo de dispositivos SC16IS750 alcanzado (%d)", SC16IS750_MAX_DEVICES);
        return ESP_ERR_NO_MEM;
    }

    if (use_i2c && !s_i2c_initialized) {
        i2c_config_t i2c_conf = {
            .mode = I2C_MODE_MASTER,
            .sda_io_num = sda_gpio,
            .scl_io_num = scl_gpio,
            .sda_pullup_en = GPIO_PULLUP_ENABLE,
            .scl_pullup_en = GPIO_PULLUP_ENABLE,
            .master.clk_speed = SC16IS750_I2C_FREQ_HZ,
        };
        esp_err_t ret = i2c_param_config(SC16IS750_I2C_PORT, &i2c_conf);
        if (ret != ESP_OK) return ret;
        ret = i2c_driver_install(SC16IS750_I2C_PORT, I2C_MODE_MASTER, 0, 0, 0);
        if (ret != ESP_OK) return ret;
        s_i2c_initialized = true;
    }

    uint8_t idx = s_sc16is750_count;
    s_sc16is750_devices[idx].device_id = device_id;
    s_sc16is750_devices[idx].addr = addr;
    s_sc16is750_devices[idx].use_i2c = use_i2c;
    s_sc16is750_devices[idx].sda_gpio = sda_gpio;
    s_sc16is750_devices[idx].scl_gpio = scl_gpio;
    s_sc16is750_devices[idx].enabled = true;
    s_sc16is750_devices[idx].detected = false;
    snprintf(s_sc16is750_devices[idx].name, sizeof(s_sc16is750_devices[idx].name),
             "SC16IS750 #%d", device_id);
    s_sc16is750_count++;

    /* Probar comunicación */
    uint8_t test_val;
    esp_err_t ret = expansor_sc16is750_read_reg(device_id, SC16IS750_REG_LSR, &test_val);
    if (ret == ESP_OK) {
        s_sc16is750_devices[idx].detected = true;
        ESP_LOGI(TAG, "SC16IS750 detectado (device_id=%d)", device_id);
    } else {
        ESP_LOGW(TAG, "SC16IS750 no respondió (device_id=%d)", device_id);
    }

    return ESP_OK;
}

esp_err_t expansor_sc16is750_write_reg(uint8_t device_id, uint8_t reg, uint8_t value)
{
    uint8_t idx = 0xFF;
    for (uint8_t i = 0; i < s_sc16is750_count; i++) {
        if (s_sc16is750_devices[i].device_id == device_id) { idx = i; break; }
    }
    if (idx == 0xFF) return ESP_ERR_NOT_FOUND;
    if (!s_sc16is750_devices[idx].enabled || !s_sc16is750_devices[idx].detected) {
        return ESP_ERR_INVALID_STATE;
    }
    return sc16is750_write_reg_i2c(idx, reg, value);
}

esp_err_t expansor_sc16is750_read_reg(uint8_t device_id, uint8_t reg, uint8_t *value)
{
    uint8_t idx = 0xFF;
    for (uint8_t i = 0; i < s_sc16is750_count; i++) {
        if (s_sc16is750_devices[i].device_id == device_id) { idx = i; break; }
    }
    if (idx == 0xFF) return ESP_ERR_NOT_FOUND;
    if (!s_sc16is750_devices[idx].enabled || !s_sc16is750_devices[idx].detected) {
        return ESP_ERR_INVALID_STATE;
    }
    return sc16is750_read_reg_i2c(idx, reg, value);
}

esp_err_t expansor_sc16is750_uart_write(uint8_t device_id, const uint8_t *data, uint8_t len)
{
    for (uint8_t i = 0; i < len; i++) {
        esp_err_t ret = expansor_sc16is750_write_reg(device_id, SC16IS750_REG_THR, data[i]);
        if (ret != ESP_OK) return ret;
        vTaskDelay(pdMS_TO_TICKS(5));
    }
    return ESP_OK;
}

esp_err_t expansor_sc16is750_uart_read(uint8_t device_id, uint8_t *data, uint8_t *len)
{
    if (!data || !len) return ESP_ERR_INVALID_ARG;
    uint8_t count = 0;
    while (count < *len) {
        uint8_t lsr;
        esp_err_t ret = expansor_sc16is750_read_reg(device_id, SC16IS750_REG_LSR, &lsr);
        if (ret != ESP_OK) return ret;
        if (!(lsr & 0x01)) break; // No hay datos
        ret = expansor_sc16is750_read_reg(device_id, SC16IS750_REG_RHR, &data[count]);
        if (ret != ESP_OK) return ret;
        count++;
    }
    *len = count;
    return ESP_OK;
}

esp_err_t expansor_sc16is750_get_info(uint8_t device_id, sc16is750_info_t *info)
{
    if (!info) return ESP_ERR_INVALID_ARG;
    for (uint8_t i = 0; i < s_sc16is750_count; i++) {
        if (s_sc16is750_devices[i].device_id == device_id) {
            memcpy(info, &s_sc16is750_devices[i], sizeof(sc16is750_info_t));
            return ESP_OK;
        }
    }
    return ESP_ERR_NOT_FOUND;
}

esp_err_t expansor_sc16is750_set_enabled(uint8_t device_id, bool enabled)
{
    for (uint8_t i = 0; i < s_sc16is750_count; i++) {
        if (s_sc16is750_devices[i].device_id == device_id) {
            s_sc16is750_devices[i].enabled = enabled;
            return ESP_OK;
        }
    }
    return ESP_ERR_NOT_FOUND;
}

esp_err_t expansor_sc16is750_deinit_all(void)
{
    if (s_i2c_initialized) {
        i2c_driver_delete(SC16IS750_I2C_PORT);
        s_i2c_initialized = false;
    }
    memset(s_sc16is750_devices, 0, sizeof(s_sc16is750_devices));
    s_sc16is750_count = 0;
    ESP_LOGI(TAG, "Todos los SC16IS750 deinitializados");
    return ESP_OK;
}
