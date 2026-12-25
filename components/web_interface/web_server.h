/*
 * ESP32 Alarm System - Web Server Header
 */

#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t web_server_start(const char *bind_ip);
esp_err_t web_server_stop(void);
esp_err_t web_server_start_ssl(void);

#ifdef __cplusplus
}
#endif