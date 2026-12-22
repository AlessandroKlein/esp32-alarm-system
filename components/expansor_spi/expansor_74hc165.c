/*
 * ESP32 Alarm System - 74HC165 SPI Shift-In Driver
 * Shift register de entrada para zonas digitales (8 bits por chip)
 */

#include "expansor_74hc165.h"
#include "esp_log.h"
#include "driver/spi_master.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <string.h>

static const char *TAG = "74hc165";

#define HC165_MAX_DEVICES   8

/* Tabla de dispositivos 74HC165 */
static hc165_info_t s_hc165_devices[HC165_MAX_DEVICES] = {0};
static uint8_t s_hc165_count = 0;

/* Handle SPI compartido (se usa el bus del expansor SPI principal) */
static spi_device_handle_t s_spi_handle = NULL;
static bool s_spi_owned = false;

/* Leer 8 bits del 74HC165 vía SPI */
static esp_err_t hc165_spi_read(uint8_t cs_gpio, uint8_t *data)
{
    if (!s_spi_handle || !data) return ESP_ERR_INVALID_STATE;

    uint8_t tx_buf = 0x00;
    uint8_t rx_buf = 0x00;

    spi_transaction_t trans = {
        .length = 8,
        .rx_buffer = &rx_buf,
        .tx_buffer = &tx_buf,
    };

    esp_err_t ret = spi_device_polling_transmit(s_spi_handle, &trans);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "74HC165 error SPI transmit: %s", esp_err_to_name(ret));
        return ret;
    }

    *data = rx_buf;
    return ESP_OK;
}

esp_err_t expansor_74hc165_init(uint8_t device_id, uint8_t cs_gpio)
{
    ESP_LOGI(TAG, "Inicializando 74HC165 device_id=%d CS=%d", device_id, cs_gpio);

    if (s_hc165_count >= HC165_MAX_DEVICES) {
        ESP_LOGE(TAG, "Máximo de dispositivos 74HC165 alcanzado (%d)", HC165_MAX_DEVICES);
        return ESP_ERR_NO_MEM;
    }

    /* Configurar CS como salida */
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << cs_gpio),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&io_conf);
    gpio_set_level(cs_gpio, 1); // CS inactivo (alto)

    /* Registrar dispositivo */
    uint8_t idx = s_hc165_count;
    s_hc165_devices[idx].device_id = device_id;
    s_hc165_devices[idx].cs_gpio = cs_gpio;
    s_hc165_devices[idx].enabled = true;
    s_hc165_devices[idx].detected = false;
    s_hc165_devices[idx].data = 0;
    snprintf(s_hc165_devices[idx].name, sizeof(s_hc165_devices[idx].name),
             "74HC165 #%d", device_id);
    s_hc165_count++;

    /* Probar lectura */
    uint8_t data;
    esp_err_t ret = expansor_74hc165_read(device_id, &data);
    if (ret == ESP_OK) {
        s_hc165_devices[idx].detected = true;
        s_hc165_devices[idx].data = data;
        ESP_LOGI(TAG, "74HC165 detectado (device_id=%d, data=0x%02X)", device_id, data);
    } else {
        ESP_LOGW(TAG, "74HC165 no respondió (device_id=%d)", device_id);
    }

    return ESP_OK;
}

esp_err_t expansor_74hc165_read(uint8_t device_id, uint8_t *data)
{
    if (!data) return ESP_ERR_INVALID_ARG;

    uint8_t idx = 0xFF;
    for (uint8_t i = 0; i < s_hc165_count; i++) {
        if (s_hc165_devices[i].device_id == device_id) {
            idx = i;
            break;
        }
    }
    if (idx == 0xFF) return ESP_ERR_NOT_FOUND;
    if (!s_hc165_devices[idx].enabled || !s_hc165_devices[idx].detected) {
        return ESP_ERR_INVALID_STATE;
    }

    /* Activar CS (bajo) para el chip seleccionado */
    gpio_set_level(s_hc165_devices[idx].cs_gpio, 0);
    esp_rom_delay_us(1);

    esp_err_t ret = hc165_spi_read(s_hc165_devices[idx].cs_gpio, data);

    /* Desactivar CS (alto) */
    gpio_set_level(s_hc165_devices[idx].cs_gpio, 1);

    if (ret == ESP_OK) {
        s_hc165_devices[idx].data = *data;
    }
    return ret;
}

esp_err_t expansor_74hc165_get_info(uint8_t device_id, hc165_info_t *info)
{
    if (!info) return ESP_ERR_INVALID_ARG;

    for (uint8_t i = 0; i < s_hc165_count; i++) {
        if (s_hc165_devices[i].device_id == device_id) {
            memcpy(info, &s_hc165_devices[i], sizeof(hc165_info_t));
            return ESP_OK;
        }
    }
    return ESP_ERR_NOT_FOUND;
}

esp_err_t expansor_74hc165_set_enabled(uint8_t device_id, bool enabled)
{
    for (uint8_t i = 0; i < s_hc165_count; i++) {
        if (s_hc165_devices[i].device_id == device_id) {
            s_hc165_devices[i].enabled = enabled;
            return ESP_OK;
        }
    }
    return ESP_ERR_NOT_FOUND;
}

/* Establecer el handle SPI compartido (llamado desde expansor_spi_init) */
esp_err_t expansor_74hc165_set_spi_handle(spi_device_handle_t spi_handle)
{
    s_spi_handle = spi_handle;
    s_spi_owned = false;
    return ESP_OK;
}

esp_err_t expansor_74hc165_deinit_all(void)
{
    memset(s_hc165_devices, 0, sizeof(s_hc165_devices));
    s_hc165_count = 0;
    s_spi_handle = NULL;
    s_spi_owned = false;
    ESP_LOGI(TAG, "Todos los 74HC165 deinitializados");
    return ESP_OK;
}
