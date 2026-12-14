/*
 * ESP32 Alarm System - Config Manager Header
 */

#pragma once

#include "esp_err.h"
#include "cJSON.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t config_manager_init(void);
esp_err_t config_manager_backup_now(void);
esp_err_t config_manager_restore_latest(void);
esp_err_t config_manager_restore_from_file(const char *path);
esp_err_t config_manager_list_backups(cJSON *root);
void config_manager_periodic_backup(void);

#ifdef __cplusplus
}
#endif