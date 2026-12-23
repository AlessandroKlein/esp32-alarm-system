/*
 * ESP32 Alarm System - Zone Configuration Storage Header
 */

#pragma once

#include "alarm_types.h"
#include "esp_err.h"
#include "cJSON.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t zone_config_init(void);
esp_err_t zone_config_save(uint8_t zone_id, const zone_config_t *config);
esp_err_t zone_config_load(uint8_t zone_id, zone_config_t *config);
esp_err_t zone_config_delete(uint8_t zone_id);
esp_err_t zone_config_load_all(void);
esp_err_t zone_config_save_all(void);
esp_err_t zone_config_export_json(cJSON *root);
esp_err_t zone_config_import_json(const cJSON *root);

#ifdef __cplusplus
}
#endif