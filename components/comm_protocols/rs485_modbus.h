/*
 * ESP32 Alarm System - RS-485 Modbus RTU Header
 */

#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t rs485_modbus_init(void);
void rs485_modbus_poll(void);
esp_err_t rs485_send_custom_frame(uint8_t dest_addr, uint8_t cmd, const uint8_t *data, uint8_t data_len);
esp_err_t rs485_deinit(void);

#ifdef __cplusplus
}
#endif