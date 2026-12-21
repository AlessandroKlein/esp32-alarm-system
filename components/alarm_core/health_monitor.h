/*
 * ESP32 Alarm System - Health Monitor Header
 */

#pragma once

#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t health_monitor_init(void);
esp_err_t health_monitor_register_task(TaskHandle_t task, const char *name);
esp_err_t health_monitor_feed_watchdog(void);
esp_err_t health_monitor_check_all(void);
void health_monitor_print_task_list(void);
bool health_monitor_is_healthy(void);
uint32_t health_monitor_get_min_free_heap(void);
uint32_t health_monitor_get_current_free_heap(void);

#ifdef __cplusplus
}
#endif