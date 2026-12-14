/*
 * ESP32 Alarm System - RF 433/868 MHz Header
 */

#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t rf_433_init(void);
esp_err_t rf_start_learn_mode(uint32_t timeout_sec);
void rf_stop_learn_mode(void);
esp_err_t rf_transmit(const uint8_t *data, uint8_t len);
esp_err_t rf_433_deinit(void);

#ifdef __cplusplus
}
#endif