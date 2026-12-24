/*
 * ESP32 Alarm System - Ethernet Driver
 * Soporte para PHY MAC nativa (RMII/MII) y chips controlados por SPI.
 * Solo un chip Ethernet activo a la vez (configurado en config_master.h).
 */

#pragma once

#include "esp_err.h"
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Inicializa la interfaz Ethernet según el chip seleccionado.
 *
 * Lee los defines CONFIG_ALARM_HAS_ETH_* y CONFIG_ALARM_ETH_* para decidir
 * qué chip inicializar. Si no hay ningún chip seleccionado (ALARM_ETH_NONE o
 * ALARM_USE_ETHERNET=0), retorna ESP_OK sin hacer nada.
 */
esp_err_t eth_init(void);

/**
 * @brief Detiene y libera la interfaz Ethernet.
 */
esp_err_t eth_deinit(void);

/**
 * @brief Indica si la interfaz Ethernet está inicializada y lista.
 */
bool eth_is_initialized(void);

/**
 * @brief Indica si Ethernet tiene enlace activo (link up).
 */
bool eth_is_connected(void);

/**
 * @brief Obtiene el nombre del chip Ethernet activo (para logs/UI).
 */
const char *eth_get_chip_name(void);

#ifdef __cplusplus
}
#endif
