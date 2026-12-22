/*
 * ESP32 Alarm System - 74HC165 SPI Shift-In Driver
 * Shift register de entrada para zonas digitales (8 bits por chip)
 */

#pragma once

#include "esp_err.h"
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 74HC165 device info */
typedef struct {
    uint8_t device_id;      /* ID del expansor (1-8) */
    uint8_t cs_gpio;        /* GPIO CS del chip */
    bool enabled;           /* Dispositivo habilitado */
    bool detected;          /* Detectado */
    uint8_t data;           /* Último dato leído (8 bits) */
    char name[32];          /* Nombre descriptivo */
} hc165_info_t;

/* Inicializar un dispositivo 74HC165 */
esp_err_t expansor_74hc165_init(uint8_t device_id, uint8_t cs_gpio);

/* Leer los 8 bits del 74HC165 */
esp_err_t expansor_74hc165_read(uint8_t device_id, uint8_t *data);

/* Obtener información del dispositivo */
esp_err_t expansor_74hc165_get_info(uint8_t device_id, hc165_info_t *info);

/* Habilitar/deshabilitar dispositivo */
esp_err_t expansor_74hc165_set_enabled(uint8_t device_id, bool enabled);

/* Deinitializar todos los 74HC165 */
esp_err_t expansor_74hc165_deinit_all(void);

#ifdef __cplusplus
}
#endif
