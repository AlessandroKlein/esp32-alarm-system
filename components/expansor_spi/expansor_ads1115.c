/*
 * ESP32 Alarm System - ADS1115 I2C ADC Driver
 * 4-channel 16-bit ADC para EOL/DEOL de alta precisión
 */

#include "expansor_ads1115.h"
#include "esp_log.h"
#include "driver/i2c.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <string.h>

static const char *TAG = "ads1115";

#define ADS1115_MAX_DEVICES   8
#define ADS1115_I2C_PORT      I2C_NUM_0
#define ADS1115_I2C_FREQ_HZ   400000
#define ADS1115_CONVERSION_DELAY_MS 10  // Tiempo para conversión a 128 SPS

/* Tabla de dispositivos ADS1115 */
static ads1115_info_t s_ads1115_devices[ADS1115_MAX_DEVICES] = {0};
static uint8_t s_ads1115_count = 0;
static bool s_i2c_initialized = false;

/* Voltaje de referencia del ADS1115 según ganancia (en mV) */
static const int32_t s_ads1115_vref_mv[] = {
    6144,  // GAIN_6_144V
    4096,  // GAIN_4_096V
    2048,  // GAIN_2_048V
    1024,  // GAIN_1_024V
    512,   // GAIN_0_512V
    256,   // GAIN_0_256V
};

/* Escribir registro de configuración del ADS1115 */
static esp_err_t ads1115_write_config(uint8_t device_idx, uint16_t config)
{
    if (device_idx >= s_ads1115_count) return ESP_ERR_INVALID_ARG;

    uint8_t i2c_addr = s_ads1115_devices[device_idx].i2c_addr;
    uint8_t write_buf[3];

    write_buf[0] = ADS1115_REG_CONFIG;
    write_buf[1] = (config >> 8) & 0xFF;
    write_buf[2] = config & 0xFF;

    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (i2c_addr << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write(cmd, write_buf, 3, true);
    i2c_master_stop(cmd);

    esp_err_t ret = i2c_master_cmd_begin(ADS1115_I2C_PORT, cmd, pdMS_TO_TICKS(100));
    i2c_cmd_link_delete(cmd);

    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "ADS1115 error escribiendo config addr=0x%02X: %s",
                 i2c_addr, esp_err_to_name(ret));
    }

    return ret;
}

/* Leer registro de conversión del ADS1115 */
static esp_err_t ads1115_read_conversion(uint8_t device_idx, int16_t *raw_value)
{
    if (device_idx >= s_ads1115_count || !raw_value) return ESP_ERR_INVALID_ARG;

    uint8_t i2c_addr = s_ads1115_devices[device_idx].i2c_addr;
    uint8_t read_buf[2];

    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (i2c_addr << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, ADS1115_REG_CONVERSION, true);
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (i2c_addr << 1) | I2C_MASTER_READ, true);
    i2c_master_read(cmd, read_buf, 2, I2C_MASTER_LAST_NACK);
    i2c_master_stop(cmd);

    esp_err_t ret = i2c_master_cmd_begin(ADS1115_I2C_PORT, cmd, pdMS_TO_TICKS(100));
    i2c_cmd_link_delete(cmd);

    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "ADS1115 error leyendo conversión addr=0x%02X: %s",
                 i2c_addr, esp_err_to_name(ret));
        return ret;
    }

    *raw_value = (int16_t)((read_buf[0] << 8) | read_buf[1]);
    return ESP_OK;
}

esp_err_t expansor_ads1115_init(uint8_t device_id, uint8_t i2c_addr,
                                 uint8_t sda_gpio, uint8_t scl_gpio,
                                 ads1115_gain_t gain)
{
    ESP_LOGI(TAG, "Inicializando ADS1115 device_id=%d addr=0x%02X SDA=%d SCL=%d",
             device_id, i2c_addr, sda_gpio, scl_gpio);

    if (s_ads1115_count >= ADS1115_MAX_DEVICES) {
        ESP_LOGE(TAG, "Máximo de dispositivos ADS1115 alcanzado (%d)", ADS1115_MAX_DEVICES);
        return ESP_ERR_NO_MEM;
    }

    if (i2c_addr < 0x48 || i2c_addr > 0x4F) {
        ESP_LOGE(TAG, "Dirección I2C inválida 0x%02X, usar 0x48-0x4F", i2c_addr);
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
            .master.clk_speed = ADS1115_I2C_FREQ_HZ,
        };
        esp_err_t ret = i2c_param_config(ADS1115_I2C_PORT, &i2c_conf);
        if (ret != ESP_OK) return ret;
        ret = i2c_driver_install(ADS1115_I2C_PORT, I2C_MODE_MASTER, 0, 0, 0);
        if (ret != ESP_OK) return ret;
        s_i2c_initialized = true;
        ESP_LOGI(TAG, "Bus I2C inicializado para ADS1115 (SDA=%d, SCL=%d)", sda_gpio, scl_gpio);
    }

    /* Registrar dispositivo */
    uint8_t idx = s_ads1115_count;
    s_ads1115_devices[idx].device_id = device_id;
    s_ads1115_devices[idx].i2c_addr = i2c_addr;
    s_ads1115_devices[idx].sda_gpio = sda_gpio;
    s_ads1115_devices[idx].scl_gpio = scl_gpio;
    s_ads1115_devices[idx].enabled = true;
    s_ads1115_devices[idx].detected = false;
    s_ads1115_devices[idx].gain = gain;
    snprintf(s_ads1115_devices[idx].name, sizeof(s_ads1115_devices[idx].name),
             "ADS1115 #%d", device_id);
    s_ads1115_count++;

    /* Probar comunicación */
    uint16_t config = ADS1115_CONFIG_OS_SINGLE |
                      ADS1115_CONFIG_MUX_SINGLE_0 |
                      (gain << 9) |  // PGA bits están en bits 14:12, shift 9 para enum
                      ADS1115_CONFIG_MODE_SINGLESHOT |
                      ADS1115_CONFIG_DR_128SPS |
                      ADS1115_CONFIG_COMP_QUE_DISABLE;

    esp_err_t ret = ads1115_write_config(idx, config);
    if (ret == ESP_OK) {
        s_ads1115_devices[idx].detected = true;
        ESP_LOGI(TAG, "ADS1115 detectado y configurado (device_id=%d)", device_id);
    } else {
        ESP_LOGW(TAG, "ADS1115 no respondió (device_id=%d, addr=0x%02X)",
                 device_id, i2c_addr);
    }

    return ESP_OK;
}

esp_err_t expansor_ads1115_read_channel(uint8_t device_id, ads1115_channel_t channel,
                                         int16_t *raw_value)
{
    /* Buscar dispositivo por device_id */
    uint8_t idx = 0xFF;
    for (uint8_t i = 0; i < s_ads1115_count; i++) {
        if (s_ads1115_devices[i].device_id == device_id) {
            idx = i;
            break;
        }
    }
    if (idx == 0xFF) return ESP_ERR_NOT_FOUND;
    if (!s_ads1115_devices[idx].enabled || !s_ads1115_devices[idx].detected) {
        return ESP_ERR_INVALID_STATE;
    }
    if (!raw_value) return ESP_ERR_INVALID_ARG;

    /* Construir configuración para el canal solicitado */
    uint16_t mux;
    switch (channel) {
        case ADS1115_CHANNEL_0: mux = ADS1115_CONFIG_MUX_SINGLE_0; break;
        case ADS1115_CHANNEL_1: mux = ADS1115_CONFIG_MUX_SINGLE_1; break;
        case ADS1115_CHANNEL_2: mux = ADS1115_CONFIG_MUX_SINGLE_2; break;
        case ADS1115_CHANNEL_3: mux = ADS1115_CONFIG_MUX_SINGLE_3; break;
        default: return ESP_ERR_INVALID_ARG;
    }

    uint16_t config = ADS1115_CONFIG_OS_SINGLE |
                      mux |
                      (s_ads1115_devices[idx].gain << 9) |
                      ADS1115_CONFIG_MODE_SINGLESHOT |
                      ADS1115_CONFIG_DR_128SPS |
                      ADS1115_CONFIG_COMP_QUE_DISABLE;

    esp_err_t ret = ads1115_write_config(idx, config);
    if (ret != ESP_OK) return ret;

    /* Esperar tiempo de conversión */
    vTaskDelay(pdMS_TO_TICKS(ADS1115_CONVERSION_DELAY_MS));

    ret = ads1115_read_conversion(idx, raw_value);
    return ret;
}

esp_err_t expansor_ads1115_read_voltage_mv(uint8_t device_id, ads1115_channel_t channel,
                                            int32_t *voltage_mv)
{
    if (!voltage_mv) return ESP_ERR_INVALID_ARG;

    int16_t raw_value;
    esp_err_t ret = expansor_ads1115_read_channel(device_id, channel, &raw_value);
    if (ret != ESP_OK) return ret;

    /* Buscar gain para convertir */
    uint8_t idx = 0xFF;
    for (uint8_t i = 0; i < s_ads1115_count; i++) {
        if (s_ads1115_devices[i].device_id == device_id) {
            idx = i;
            break;
        }
    }
    if (idx == 0xFF) return ESP_ERR_NOT_FOUND;

    *voltage_mv = expansor_ads1115_raw_to_mv(raw_value, s_ads1115_devices[idx].gain);
    return ESP_OK;
}

int32_t expansor_ads1115_raw_to_mv(int16_t raw_value, ads1115_gain_t gain)
{
    /* ADS1115 es 16-bit signed, rango -32768 a 32767 */
    /* Voltaje = (raw / 32768) * vref */
    int32_t vref = s_ads1115_vref_mv[gain];
    int32_t voltage = ((int32_t)raw_value * vref) / 32768;
    return voltage;
}

esp_err_t expansor_ads1115_get_info(uint8_t device_id, ads1115_info_t *info)
{
    if (!info) return ESP_ERR_INVALID_ARG;

    for (uint8_t i = 0; i < s_ads1115_count; i++) {
        if (s_ads1115_devices[i].device_id == device_id) {
            memcpy(info, &s_ads1115_devices[i], sizeof(ads1115_info_t));
            return ESP_OK;
        }
    }
    return ESP_ERR_NOT_FOUND;
}

esp_err_t expansor_ads1115_set_enabled(uint8_t device_id, bool enabled)
{
    for (uint8_t i = 0; i < s_ads1115_count; i++) {
        if (s_ads1115_devices[i].device_id == device_id) {
            s_ads1115_devices[i].enabled = enabled;
            return ESP_OK;
        }
    }
    return ESP_ERR_NOT_FOUND;
}

esp_err_t expansor_ads1115_deinit_all(void)
{
    if (s_i2c_initialized) {
        i2c_driver_delete(ADS1115_I2C_PORT);
        s_i2c_initialized = false;
    }
    memset(s_ads1115_devices, 0, sizeof(s_ads1115_devices));
    s_ads1115_count = 0;
    ESP_LOGI(TAG, "Todos los ADS1115 deinitializados");
    return ESP_OK;
}
