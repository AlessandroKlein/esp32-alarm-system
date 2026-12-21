/*
 * ESP32 Alarm System - Wiegand Header
 */

#pragma once

#include "esp_err.h"
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint16_t card_id;
    uint8_t format;
    uint16_t facility_code;
    uint32_t card_number;
    uint8_t user_id;
    bool access_granted;
    uint8_t uid[8];
    uint8_t uid_len;
} wiegand_card_data_t;

esp_err_t wiegand_init(void);
esp_err_t wiegand_enroll_card(uint16_t card_id, const uint8_t *uid, uint8_t uid_len, 
                              uint8_t format, uint8_t user_id);
esp_err_t wiegand_get_card_data(wiegand_card_data_t *data, uint32_t timeout_ms);
esp_err_t wiegand_parse_bits(const uint8_t *bits, uint8_t bit_count, 
                             uint8_t format, uint16_t *facility_code, uint32_t *card_number);
esp_err_t wiegand_deinit(void);

#ifdef __cplusplus
}
#endif