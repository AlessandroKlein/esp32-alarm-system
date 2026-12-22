/*
 * ESP32 Alarm System - 74HC595 SPI Shift-Out Driver
 * Shift register de salida para control de relés (8 bits por chip)
 */

#include "expansor_74hc595.h"
#include "esp_log.h"
#include "driver/spi_master.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <string.h>

static const char *TAG = "74hc595";

#define HC595_MAX_DEVICES   8

/* Tabla de dispositivos 74HC595 */
static hc595_info_t s_hc595_devices[HC595_MAX_DEVICES] = {0};
static uint8_t s_hc595_count = 0;

/* Handle SPI compartido */
static spi_device_handle_t s_spi_handle = NULL;

/* Escribir 8 bits al 74HC595 vía SPI */
static esp_err_t hc595_spi_write(uint8_t cs_gpio, uint8_t data)
{
    if (!s_spi_handle) return ESP_ERR_INVALID_STATE;

    spi_transaction_t trans = {
        .length = 8,
        .tx_buffer = &data,
    };

    esp_err_t ret = spi_device_polling_transmit(s_spi_handle, &trans);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "74HC595 error SPI transmit: %s", esp_err_to_name(ret));
        return ret;
    }

    return ESP_OK;
}

esp_err_t expansor_74hc595_init(uint8_t device_id, uint8_t cs_gpio)
{
    ESP_LOGI(TAG, "Inicializando 74HC595 device_id=%d CS=%d", device_id, cs_gpio);

    if (s_hc595_count >= HC595_MAX_DEVICES) {
        ESP_LOGE(TAG, "Máximo de dispositivos 74HC595 alcanzado (%d)", HC595_MAX_DEVICES);
        return ESP_ERR_NO_MEM;
    }

    /* Configurar CS/RCLK como salida */
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << cs_gpio),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&io_conf);
    gpio_set_level(cs_gpio, 0); // RCLK bajo inicialmente

    /* Registrar dispositivo */
    uint8_t idx = s_hc595_count;
    s_hc595_devices[idx].device_id = device_id;
    s_hc595_devices[idx].cs_gpio = cs_gpio;
    s_hc595_devices[idx].enabled = true;
    s_hc595_devices[idx].detected = false;
    s_hc595_devices[idx].output_data = 0;
    snprintf(s_hc595_devices[idx].name, sizeof(s_hc595_devices[idx].name),
             "74HC595 #%d", device_id);
    s_hc595_count++;

    /* Escribir estado inicial (todos los relés apagados) */
    esp_err_t ret = expansor_74hc595_write(device_id, 0x00);
    if (ret == ESP_OK) {
        s_hc595_devices[idx].detected = true;
        ESP_LOGI(TAG, "74HC595 detectado (device_id=%d)", device_id);
    } else {
        ESP_LOGW(TAG, "74HC595 no respondió (device_id=%d)", device_id);
    }

    return ESP_OK;
}

esp_err_t expansor_74hc595_write(uint8_t device_id, uint8_t data)
{
    uint8_t idx = 0xFF;
    for (uint8_t i = 0; i < s_hc595_count; i++) {
        if (s_hc595_devices[i].device_id == device_id) {
            idx = i;
            break;
        }
    }
    if (idx == 0xFF) return ESP_ERR_NOT_FOUND;
    if (!s_hc595_devices[idx].enabled || !s_hc595_devices[idx].detected) {
        return ESP_ERR_INVALID_STATE;
    }

    /* Activar CS (bajo) para el chip seleccionado */
    gpio_set_level(s_hc595_devices[idx].cs_gpio, 0);
    esp_rom_delay_us(1);

    esp_err_t ret = hc595_spi_write(s_hc595_devices[idx].cs_gpio, data);

    /* Desactivar CS (alto) para hacer latch del dato */
    gpio_set_level(s_hc595_devices[idx].cs_gpio, 1);

    if (ret == ESP_OK) {
        s_hc595_devices[idx].output_data = data;
    }
    return ret;
}

esp_err_t expansor_74hc595_get_info(uint8_t device_id, hc595_info_t *info)
{
    if (!info) return ESP_ERR_INVALID_ARG;

    for (uint8_t i = 0; i < s_hc595_count; i++) {
        if (s_hc595_devices[i].device_id == device_id) {
            memcpy(info, &s_hc595_devices[i], sizeof(hc595_info_t));
            return ESP_OK;
        }
    }
    return ESP_ERR_NOT_FOUND;
}

esp_err_t expansor_74hc595_set_enabled(uint8_t device_id, bool enabled)
{
    for (uint8_t i = 0; i < s_hc595_count; i++) {
        if (s_hc595_devices[i].device_id == device_id) {
            s_hc595_devices[i].enabled = enabled;
            return ESP_OK;
        }
    }
    return ESP_ERR_NOT_FOUND;
}

/* Establecer el handle SPI compartido */
esp_err_t expansor_74hc595_set_spi_handle(spi_device_handle_t spi_handle)
{
    s_spi_handle = spi_handle;
    return ESP_OK;
}

esp_err_t expansor_74hc595_deinit_all(void)
{
    memset(s_hc595_devices, 0, sizeof(s_hc595_devices));
    s_hc595_count = 0;
    s_spi_handle = NULL;
    ESP_LOGI(TAG, "Todos los 74HC595 deinitializados");
    return ESP_OK;
}
