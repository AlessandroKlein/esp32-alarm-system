/*
 * ESP32 Alarm System - PCF8575 I2C GPIO Expansor Driver
 * 16-bit GPIO expansor vía I2C para zonas digitales y relés
 */

#pragma once

#include "esp_err.h"
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* PCF8575 I2C addresses (0x20-0x27) */
#define PCF8575_ADDR_BASE   0x20

/* PCF8575 device info */
typedef struct {
    uint8_t device_id;      /* ID del expansor (1-8) */
    uint8_t i2c_addr;       /* Dirección I2C (0x20-0x27) */
    uint8_t sda_gpio;       /* GPIO SDA */
    uint8_t scl_gpio;       /* GPIO SCL */
    bool enabled;           /* Dispositivo habilitado */
    bool detected;          /* Detectado en el bus */
    uint16_t gpio_state;    /* Estado actual de los 16 GPIO */
    uint16_t direction;     /* Dirección: 0=salida, 1=entrada */
    char name[32];          /* Nombre descriptivo */
} pcf8575_info_t;

/* Inicializar un dispositivo PCF8575 */
esp_err_t expansor_pcf8575_init(uint8_t device_id, uint8_t i2c_addr,
                                 uint8_t sda_gpio, uint8_t scl_gpio);

/* Leer los 16 GPIO del PCF8575 */
esp_err_t expansor_pcf8575_read_gpio(uint8_t device_id, uint16_t *gpio_state);

/* Escribir los 16 GPIO del PCF8575 */
esp_err_t expansor_pcf8575_write_gpio(uint8_t device_id, uint16_t gpio_state);

/* Configurar dirección de los 16 GPIO (0=salida, 1=entrada) */
esp_err_t expansor_pcf8575_set_direction(uint8_t device_id, uint16_t direction);

/* Obtener información del dispositivo */
esp_err_t expansor_pcf8575_get_info(uint8_t device_id, pcf8575_info_t *info);

/* Habilitar/deshabilitar dispositivo */
esp_err_t expansor_pcf8575_set_enabled(uint8_t device_id, bool enabled);

/* Deinitializar todos los PCF8575 */
esp_err_t expansor_pcf8575_deinit_all(void);

#ifdef __cplusplus
}
#endif
