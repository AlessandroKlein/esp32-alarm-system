/*
 * ESP32 Alarm System - 74LVC138A SPI Decoder Driver
 * Decoder 3-to-8 para selección de canales/zonas
 */

#include "expansor_74lvc138a.h"
#include "esp_log.h"
#include "driver/spi_master.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <string.h>

static const char *TAG = "74lvc138a";

#define LVC138A_MAX_DEVICES   8

/* Tabla de dispositivos 74LVC138A */
static lvc138a_info_t s_lvc138a_devices[LVC138A_MAX_DEVICES] = {0};
static uint8_t s_lvc138a_count = 0;

/* Handle SPI compartido */
static spi_device_handle_t s_spi_handle = NULL;

/* Escribir 3 bits de selección al 74LVC138A vía SPI */
static esp_err_t lvc138a_spi_write(uint8_t cs_gpio, uint8_t data)
{
    if (!s_spi_handle) return ESP_ERR_INVALID_STATE;

    spi_transaction_t trans = {
        .length = 8, // Enviamos 8 bits, solo los 3 LSB son relevantes
        .tx_buffer = &data,
    };

    esp_err_t ret = spi_device_polling_transmit(s_spi_handle, &trans);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "74LVC138A error SPI transmit: %s", esp_err_to_name(ret));
        return ret;
    }

    return ESP_OK;
}

esp_err_t expansor_74lvc138a_init(uint8_t device_id, uint8_t cs_gpio,
                                   uint8_t enable_gpio)
{
    ESP_LOGI(TAG, "Inicializando 74LVC138A device_id=%d CS=%d EN=%d",
             device_id, cs_gpio, enable_gpio);

    if (s_lvc138a_count >= LVC138A_MAX_DEVICES) {
        ESP_LOGE(TAG, "Máximo de dispositivos 74LVC138A alcanzado (%d)", LVC138A_MAX_DEVICES);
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
    gpio_set_level(cs_gpio, 1); // CS inactivo

    /* Configurar enable si se proporciona */
    if (enable_gpio != -1) {
        io_conf.pin_bit_mask = (1ULL << enable_gpio);
        gpio_config(&io_conf);
        gpio_set_level(enable_gpio, 1); // Enable inactivo por defecto
    }

    /* Registrar dispositivo */
    uint8_t idx = s_lvc138a_count;
    s_lvc138a_devices[idx].device_id = device_id;
    s_lvc138a_devices[idx].cs_gpio = cs_gpio;
    s_lvc138a_devices[idx].enable_gpio = enable_gpio;
    s_lvc138a_devices[idx].enabled = true;
    s_lvc138a_devices[idx].detected = false;
    s_lvc138a_devices[idx].active_output = 0;
    snprintf(s_lvc138a_devices[idx].name, sizeof(s_lvc138a_devices[idx].name),
             "74LVC138A #%d", device_id);
    s_lvc138a_count++;

    /* Seleccionar salida 0 por defecto */
    esp_err_t ret = expansor_74lvc138a_select_output(device_id, 0);
    if (ret == ESP_OK) {
        s_lvc138a_devices[idx].detected = true;
        ESP_LOGI(TAG, "74LVC138A detectado (device_id=%d)", device_id);
    } else {
        ESP_LOGW(TAG, "74LVC138A no respondió (device_id=%d)", device_id);
    }

    return ESP_OK;
}

esp_err_t expansor_74lvc138a_select_output(uint8_t device_id, uint8_t output)
{
    if (output > 7) return ESP_ERR_INVALID_ARG;

    uint8_t idx = 0xFF;
    for (uint8_t i = 0; i < s_lvc138a_count; i++) {
        if (s_lvc138a_devices[i].device_id == device_id) {
            idx = i;
            break;
        }
    }
    if (idx == 0xFF) return ESP_ERR_NOT_FOUND;
    if (!s_lvc138a_devices[idx].enabled || !s_lvc138a_devices[idx].detected) {
        return ESP_ERR_INVALID_STATE;
    }

    /* Activar CS (bajo) */
    gpio_set_level(s_lvc138a_devices[idx].cs_gpio, 0);
    esp_rom_delay_us(1);

    /* Enviar los 3 bits de selección (A0, A1, A2) en los 3 LSB */
    uint8_t data = output & 0x07;
    esp_err_t ret = lvc138a_spi_write(s_lvc138a_devices[idx].cs_gpio, data);

    /* Desactivar CS (alto) */
    gpio_set_level(s_lvc138a_devices[idx].cs_gpio, 1);

    if (ret == ESP_OK) {
        s_lvc138a_devices[idx].active_output = output;
    }
    return ret;
}

esp_err_t expansor_74lvc138a_get_info(uint8_t device_id, lvc138a_info_t *info)
{
    if (!info) return ESP_ERR_INVALID_ARG;

    for (uint8_t i = 0; i < s_lvc138a_count; i++) {
        if (s_lvc138a_devices[i].device_id == device_id) {
            memcpy(info, &s_lvc138a_devices[i], sizeof(lvc138a_info_t));
            return ESP_OK;
        }
    }
    return ESP_ERR_NOT_FOUND;
}

esp_err_t expansor_74lvc138a_set_enabled(uint8_t device_id, bool enabled)
{
    for (uint8_t i = 0; i < s_lvc138a_count; i++) {
        if (s_lvc138a_devices[i].device_id == device_id) {
            s_lvc138a_devices[i].enabled = enabled;
            return ESP_OK;
        }
    }
    return ESP_ERR_NOT_FOUND;
}

/* Establecer el handle SPI compartido */
esp_err_t expansor_74lvc138a_set_spi_handle(spi_device_handle_t spi_handle)
{
    s_spi_handle = spi_handle;
    return ESP_OK;
}

esp_err_t expansor_74lvc138a_deinit_all(void)
{
    memset(s_lvc138a_devices, 0, sizeof(s_lvc138a_devices));
    s_lvc138a_count = 0;
    s_spi_handle = NULL;
    ESP_LOGI(TAG, "Todos los 74LVC138A deinitializados");
    return ESP_OK;
}
