/*
 * ESP32 Alarm System - SC16IS750 UART-I2C/SPI Bridge Driver
 * Puente UART a I2C/SPI para expansión de periféricos
 */

#pragma once

#include "esp_err.h"
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* SC16IS750 I2C/SPI addresses */
#define SC16IS750_ADDR_BASE   0x48

/* SC16IS750 device info */
typedef struct {
    uint8_t device_id;      /* ID del dispositivo (1-8) */
    uint8_t addr;           /* Dirección I2C o CS SPI */
    bool use_i2c;           /* true=I2C, false=SPI */
    uint8_t sda_gpio;       /* GPIO SDA (si I2C) */
    uint8_t scl_gpio;       /* GPIO SCL (si I2C) */
    bool enabled;           /* Dispositivo habilitado */
    bool detected;          /* Detectado en el bus */
    char name[32];          /* Nombre descriptivo */
} sc16is750_info_t;

/* Inicializar un dispositivo SC16IS750 */
esp_err_t expansor_sc16is750_init(uint8_t device_id, uint8_t addr,
                                   bool use_i2c, uint8_t sda_gpio, uint8_t scl_gpio);

/* Escribir al registro UART del SC16IS750 */
esp_err_t expansor_sc16is750_write_reg(uint8_t device_id, uint8_t reg, uint8_t value);

/* Leer del registro UART del SC16IS750 */
esp_err_t expansor_sc16is750_read_reg(uint8_t device_id, uint8_t reg, uint8_t *value);

/* Enviar datos por UART del SC16IS750 */
esp_err_t expansor_sc16is750_uart_write(uint8_t device_id, const uint8_t *data, uint8_t len);

/* Recibir datos por UART del SC16IS750 */
esp_err_t expansor_sc16is750_uart_read(uint8_t device_id, uint8_t *data, uint8_t *len);

/* Obtener información del dispositivo */
esp_err_t expansor_sc16is750_get_info(uint8_t device_id, sc16is750_info_t *info);

/* Habilitar/deshabilitar dispositivo */
esp_err_t expansor_sc16is750_set_enabled(uint8_t device_id, bool enabled);

/* Deinitializar todos los SC16IS750 */
esp_err_t expansor_sc16is750_deinit_all(void);

#ifdef __cplusplus
}
#endif
