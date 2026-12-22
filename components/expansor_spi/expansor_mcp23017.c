/*
 * ESP32 Alarm System - MCP23017 I2C GPIO Expansor Driver
 * 16-channel GPIO expansor vía I2C para zonas digitales y relés
 */

#include "expansor_mcp23017.h"
#include "esp_log.h"
#include "driver/i2c.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <string.h>

static const char *TAG = "mcp23017";

#define MCP23017_MAX_DEVICES   8
#define MCP23017_I2C_PORT      I2C_NUM_0
#define MCP23017_I2C_FREQ_HZ   400000

/* Tabla de dispositivos MCP23017 */
static mcp23017_info_t s_mcp23017_devices[MCP23017_MAX_DEVICES] = {0};
static uint8_t s_mcp23017_count = 0;
static bool s_i2c_initialized = false;

/* Escribir un registro del MCP23017 */
static esp_err_t mcp23017_write_reg(uint8_t device_idx, uint8_t reg, uint8_t value)
{
    if (device_idx >= s_mcp23017_count) return ESP_ERR_INVALID_ARG;

    uint8_t i2c_addr = s_mcp23017_devices[device_idx].i2c_addr;
    uint8_t write_buf[2] = {reg, value};

    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (i2c_addr << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write(cmd, write_buf, 2, true);
    i2c_master_stop(cmd);

    esp_err_t ret = i2c_master_cmd_begin(MCP23017_I2C_PORT, cmd, pdMS_TO_TICKS(100));
    i2c_cmd_link_delete(cmd);

    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "MCP23017 error escribiendo reg=0x%02X addr=0x%02X: %s",
                 reg, i2c_addr, esp_err_to_name(ret));
    }

    return ret;
}

/* Leer un registro del MCP23017 */
static esp_err_t mcp23017_read_reg(uint8_t device_idx, uint8_t reg, uint8_t *value)
{
    if (device_idx >= s_mcp23017_count || !value) return ESP_ERR_INVALID_ARG;

    uint8_t i2c_addr = s_mcp23017_devices[device_idx].i2c_addr;

    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (i2c_addr << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, reg, true);
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (i2c_addr << 1) | I2C_MASTER_READ, true);
    i2c_master_read(cmd, value, 1, I2C_MASTER_LAST_NACK);
    i2c_master_stop(cmd);

    esp_err_t ret = i2c_master_cmd_begin(MCP23017_I2C_PORT, cmd, pdMS_TO_TICKS(100));
    i2c_cmd_link_delete(cmd);

    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "MCP23017 error leyendo reg=0x%02X addr=0x%02X: %s",
                 reg, i2c_addr, esp_err_to_name(ret));
    }

    return ret;
}

/* Escribir un registro de 16 bits (dos registros consecutivos) */
static esp_err_t mcp23017_write_reg16(uint8_t device_idx, uint8_t reg_addr, uint16_t value)
{
    esp_err_t ret = mcp23017_write_reg(device_idx, reg_addr, (uint8_t)(value & 0xFF));
    if (ret != ESP_OK) return ret;
    return mcp23017_write_reg(device_idx, reg_addr + 1, (uint8_t)(value >> 8));
}

/* Leer un registro de 16 bits (dos registros consecutivos) */
static esp_err_t mcp23017_read_reg16(uint8_t device_idx, uint8_t reg_addr, uint16_t *value)
{
    uint8_t val_lo, val_hi;
    esp_err_t ret = mcp23017_read_reg(device_idx, reg_addr, &val_lo);
    if (ret != ESP_OK) return ret;
    ret = mcp23017_read_reg(device_idx, reg_addr + 1, &val_hi);
    if (ret != ESP_OK) return ret;
    *value = (uint16_t)val_lo | ((uint16_t)val_hi << 8);
    return ESP_OK;
}

esp_err_t expansor_mcp23017_init(uint8_t device_id, uint8_t i2c_addr,
                                  uint8_t sda_gpio, uint8_t scl_gpio)
{
    ESP_LOGI(TAG, "Inicializando MCP23017 device_id=%d addr=0x%02X SDA=%d SCL=%d",
             device_id, i2c_addr, sda_gpio, scl_gpio);

    if (s_mcp23017_count >= MCP23017_MAX_DEVICES) {
        ESP_LOGE(TAG, "Máximo de dispositivos MCP23017 alcanzado (%d)", MCP23017_MAX_DEVICES);
        return ESP_ERR_NO_MEM;
    }

    if (i2c_addr < 0x20 || i2c_addr > 0x27) {
        ESP_LOGE(TAG, "Dirección I2C inválida 0x%02X, usar 0x20-0x27", i2c_addr);
        return ESP_ERR_INVALID_ARG;
    }

    /* Inicializar bus I2C si no está hecho */
    if (!s_i2c_initialized) {
        i2c_config_t i2c_conf = {
            .mode = I2C_MODE_MASTER,
            .sda_io_num = sda_gpio,
            .scl_io_num = scl_gpio,
            .sda_pullup_en = GPIO_PULLUP_ENABLE,
            .scl_pullup_en = GPIO_PULLUP_ENABLE,
            .master.clk_speed = MCP23017_I2C_FREQ_HZ,
        };
        esp_err_t ret = i2c_param_config(MCP23017_I2C_PORT, &i2c_conf);
        if (ret != ESP_OK) return ret;
        ret = i2c_driver_install(MCP23017_I2C_PORT, I2C_MODE_MASTER, 0, 0, 0);
        if (ret != ESP_OK) return ret;
        s_i2c_initialized = true;
        ESP_LOGI(TAG, "Bus I2C inicializado para MCP23017 (SDA=%d, SCL=%d)", sda_gpio, scl_gpio);
    }

    /* Registrar dispositivo */
    uint8_t idx = s_mcp23017_count;
    s_mcp23017_devices[idx].device_id = device_id;
    s_mcp23017_devices[idx].i2c_addr = i2c_addr;
    s_mcp23017_devices[idx].sda_gpio = sda_gpio;
    s_mcp23017_devices[idx].scl_gpio = scl_gpio;
    s_mcp23017_devices[idx].enabled = true;
    s_mcp23017_devices[idx].detected = false;
    s_mcp23017_devices[idx].gpio_state = 0;
    s_mcp23017_devices[idx].direction = 0xFFFF; // Todos entrada por defecto
    snprintf(s_mcp23017_devices[idx].name, sizeof(s_mcp23017_devices[idx].name),
             "MCP23017 #%d", device_id);
    s_mcp23017_count++;

    /* Configurar IOCON: modo secuencial, deshabilitar modo banco */
    esp_err_t ret = mcp23017_write_reg(idx, MCP23017_REG_IOCON, 0x00);
    if (ret != ESP_OK) return ret;

    /* Configurar todos como entrada por defecto con pull-up */
    ret = mcp23017_write_reg16(idx, MCP23017_REG_IODIRA, 0xFFFF);
    if (ret != ESP_OK) return ret;
    ret = mcp23017_write_reg16(idx, MCP23017_REG_GPPUA, 0xFFFF);
    if (ret != ESP_OK) return ret;

    /* Leer estado inicial */
    ret = mcp23017_read_reg16(idx, MCP23017_REG_GPIOA, &s_mcp23017_devices[idx].gpio_state);
    if (ret != ESP_OK) return ret;

    s_mcp23017_devices[idx].detected = true;
    ESP_LOGI(TAG, "MCP23017 detectado y configurado (device_id=%d, GPIO=0x%04X)",
             device_id, s_mcp23017_devices[idx].gpio_state);

    return ESP_OK;
}

esp_err_t expansor_mcp23017_read_gpio(uint8_t device_id, uint16_t *gpio_state)
{
    if (!gpio_state) return ESP_ERR_INVALID_ARG;

    uint8_t idx = 0xFF;
    for (uint8_t i = 0; i < s_mcp23017_count; i++) {
        if (s_mcp23017_devices[i].device_id == device_id) {
            idx = i;
            break;
        }
    }
    if (idx == 0xFF) return ESP_ERR_NOT_FOUND;
    if (!s_mcp23017_devices[idx].enabled || !s_mcp23017_devices[idx].detected) {
        return ESP_ERR_INVALID_STATE;
    }

    esp_err_t ret = mcp23017_read_reg16(idx, MCP23017_REG_GPIOA, gpio_state);
    if (ret == ESP_OK) {
        s_mcp23017_devices[idx].gpio_state = *gpio_state;
    }
    return ret;
}

esp_err_t expansor_mcp23017_write_gpio(uint8_t device_id, uint16_t gpio_state)
{
    uint8_t idx = 0xFF;
    for (uint8_t i = 0; i < s_mcp23017_count; i++) {
        if (s_mcp23017_devices[i].device_id == device_id) {
            idx = i;
            break;
        }
    }
    if (idx == 0xFF) return ESP_ERR_NOT_FOUND;
    if (!s_mcp23017_devices[idx].enabled || !s_mcp23017_devices[idx].detected) {
        return ESP_ERR_INVALID_STATE;
    }

    esp_err_t ret = mcp23017_write_reg16(idx, MCP23017_REG_OLATA, gpio_state);
    if (ret == ESP_OK) {
        s_mcp23017_devices[idx].gpio_state = gpio_state;
    }
    return ret;
}

esp_err_t expansor_mcp23017_set_direction(uint8_t device_id, uint16_t direction)
{
    uint8_t idx = 0xFF;
    for (uint8_t i = 0; i < s_mcp23017_count; i++) {
        if (s_mcp23017_devices[i].device_id == device_id) {
            idx = i;
            break;
        }
    }
    if (idx == 0xFF) return ESP_ERR_NOT_FOUND;
    if (!s_mcp23017_devices[idx].enabled || !s_mcp23017_devices[idx].detected) {
        return ESP_ERR_INVALID_STATE;
    }

    esp_err_t ret = mcp23017_write_reg16(idx, MCP23017_REG_IODIRA, direction);
    if (ret == ESP_OK) {
        s_mcp23017_devices[idx].direction = direction;
    }
    return ret;
}

esp_err_t expansor_mcp23017_set_pullup(uint8_t device_id, uint16_t pullup)
{
    uint8_t idx = 0xFF;
    for (uint8_t i = 0; i < s_mcp23017_count; i++) {
        if (s_mcp23017_devices[i].device_id == device_id) {
            idx = i;
            break;
        }
    }
    if (idx == 0xFF) return ESP_ERR_NOT_FOUND;
    if (!s_mcp23017_devices[idx].enabled || !s_mcp23017_devices[idx].detected) {
        return ESP_ERR_INVALID_STATE;
    }

    return mcp23017_write_reg16(idx, MCP23017_REG_GPPUA, pullup);
}

esp_err_t expansor_mcp23017_get_info(uint8_t device_id, mcp23017_info_t *info)
{
    if (!info) return ESP_ERR_INVALID_ARG;

    for (uint8_t i = 0; i < s_mcp23017_count; i++) {
        if (s_mcp23017_devices[i].device_id == device_id) {
            memcpy(info, &s_mcp23017_devices[i], sizeof(mcp23017_info_t));
            return ESP_OK;
        }
    }
    return ESP_ERR_NOT_FOUND;
}

esp_err_t expansor_mcp23017_set_enabled(uint8_t device_id, bool enabled)
{
    for (uint8_t i = 0; i < s_mcp23017_count; i++) {
        if (s_mcp23017_devices[i].device_id == device_id) {
            s_mcp23017_devices[i].enabled = enabled;
            return ESP_OK;
        }
    }
    return ESP_ERR_NOT_FOUND;
}

esp_err_t expansor_mcp23017_deinit_all(void)
{
    if (s_i2c_initialized) {
        i2c_driver_delete(MCP23017_I2C_PORT);
        s_i2c_initialized = false;
    }
    memset(s_mcp23017_devices, 0, sizeof(s_mcp23017_devices));
    s_mcp23017_count = 0;
    ESP_LOGI(TAG, "Todos los MCP23017 deinitializados");
    return ESP_OK;
}
