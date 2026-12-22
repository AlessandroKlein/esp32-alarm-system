/*
 * ESP32 Alarm System - 74HC595 SPI Shift-Out Driver
 * Shift register de salida para control de relés (8 bits por chip)
 */

#pragma once

#include "esp_err.h"
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 74HC595 device info */
typedef struct {
    uint8_t device_id;      /* ID del expansor (1-8) */
    uint8_t cs_gpio;        /* GPIO CS / RCLK del chip */
    bool enabled;           /* Dispositivo habilitado */
    bool detected;          /* Detectado */
    uint8_t output_data;    /* Último dato escrito (8 bits, 1=relé ON) */
    char name[32];          /* Nombre descriptivo */
} hc595_info_t;

/* Inicializar un dispositivo 74HC595 */
esp_err_t expansor_74hc595_init(uint8_t device_id, uint8_t cs_gpio);

/* Escribir 8 bits al 74HC595 (controla 8 relés) */
esp_err_t expansor_74hc595_write(uint8_t device_id, uint8_t data);

/* Obtener información del dispositivo */
esp_err_t expansor_74hc595_get_info(uint8_t device_id, hc595_info_t *info);

/* Habilitar/deshabilitar dispositivo */
esp_err_t expansor_74hc595_set_enabled(uint8_t device_id, bool enabled);

/* Deinitializar todos los 74HC595 */
esp_err_t expansor_74hc595_deinit_all(void);

#ifdef __cplusplus
}
#endif
