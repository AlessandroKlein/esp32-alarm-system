/*
 * ESP32 Alarm System - 74LVC138A SPI Decoder Driver
 * Decoder 3-to-8 para selección de canales/zonas
 */

#pragma once

#include "esp_err.h"
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 74LVC138A device info */
typedef struct {
    uint8_t device_id;      /* ID del expansor (1-8) */
    uint8_t cs_gpio;        /* GPIO CS del chip */
    uint8_t enable_gpio;    /* GPIO de enable (/G1, /G2A, /G2B) */
    bool enabled;           /* Dispositivo habilitado */
    bool detected;          /* Detectado */
    uint8_t active_output;  /* Salida activa actual (0-7) */
    char name[32];          /* Nombre descriptivo */
} lvc138a_info_t;

/* Inicializar un dispositivo 74LVC138A */
esp_err_t expansor_74lvc138a_init(uint8_t device_id, uint8_t cs_gpio,
                                   uint8_t enable_gpio);

/* Seleccionar salida activa (0-7) */
esp_err_t expansor_74lvc138a_select_output(uint8_t device_id, uint8_t output);

/* Obtener información del dispositivo */
esp_err_t expansor_74lvc138a_get_info(uint8_t device_id, lvc138a_info_t *info);

/* Habilitar/deshabilitar dispositivo */
esp_err_t expansor_74lvc138a_set_enabled(uint8_t device_id, bool enabled);

/* Deinitializar todos los 74LVC138A */
esp_err_t expansor_74lvc138a_deinit_all(void);

#ifdef __cplusplus
}
#endif
