/*
 * ESP32 Alarm System - Log Forwarder Header
 */

#pragma once

#include "esp_err.h"
#include "alarm_types.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t log_forwarder_init(void);
esp_err_t log_forwarder_set_syslog(const char *server, uint16_t port);
esp_err_t log_forwarder_set_webhook(const char *url, uint16_t batch_size, uint32_t batch_interval_ms);
void log_forwarder_enqueue(const log_entry_t *entry);

#ifdef __cplusplus
}
#endif