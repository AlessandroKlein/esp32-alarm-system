/*
 * ESP32 Alarm System - NVS Configuration Header
 */

#pragma once

#include "alarm_types.h"
#include "esp_err.h"
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// User configuration
#define USER_NAME_MAX_LEN 32
#define USER_PIN_HASH_LEN 32  // SHA-256
#define USER_SALT_LEN 16

typedef struct {
    uint8_t user_id;
    char name[USER_NAME_MAX_LEN];
    uint8_t pin_hash[USER_PIN_HASH_LEN];
    uint8_t salt[USER_SALT_LEN];
    uint8_t permissions;  // bitmask: 0=disarm, 1=arm_away, 2=arm_stay, 3=bypass, 4=config, 5=admin
    uint8_t rf_remote_id; // Associated RF remote (0 = none)
    uint16_t wiegand_card_id; // Associated Wiegand card (0 = none)
    bool enabled;
    uint32_t last_used;
    uint32_t created_at;
} user_config_t;

// RF Remote configuration
#define RF_REMOTE_SERIAL_LEN 4
#define RF_REMOTE_NAME_MAX_LEN 32

typedef struct {
    uint8_t remote_id;
    char name[RF_REMOTE_NAME_MAX_LEN];
    uint8_t serial[RF_REMOTE_SERIAL_LEN]; // For rolling code
    uint32_t counter; // Rolling code counter
    uint8_t manufacturer_key[16]; // Keeloq manufacturer key
    uint8_t protocol; // 0=Fixed, 1=Keeloq, 2=HCS301, 3=Custom AES
    uint8_t user_id; // Associated user (0 = none)
    bool enabled;
    int8_t last_rssi;
    uint32_t last_used;
} rf_remote_config_t;

// Wiegand card configuration
#define WIEGAND_UID_MAX_LEN 8

typedef struct {
    uint16_t card_id;
    uint8_t uid[WIEGAND_UID_MAX_LEN];
    uint8_t uid_len;
    uint16_t facility_code;
    uint32_t card_number;
    uint8_t format; // 26, 34, 37, 42, 50 bit
    uint8_t user_id; // Associated user (0 = none)
    bool enabled;
    bool anti_passback; // Track entry/exit
    bool inside; // Current anti-passback state
    uint32_t last_used;
} wiegand_card_config_t;

// System configuration
typedef struct {
    uint32_t magic;
    uint16_t version;
    uint32_t exit_delay_sec;
    uint32_t entry_delay_sec;
    uint32_t siren_timeout_sec;
    uint32_t lockout_minutes;
    uint8_t lockout_attempts;
    bool auto_rearm;
    bool auto_unbypass;
    uint8_t log_level;
    char mqtt_broker[128];
    char mqtt_username[64];
    char mqtt_password[64];
    char ntp_server[64];
    int8_t timezone_offset; // Hours from UTC
    bool dst_enabled;
    uint8_t rtc_type;
    uint16_t crc16;
} system_config_t;

#define SYSTEM_CONFIG_MAGIC 0x53595343 // "SYSC"
#define SYSTEM_CONFIG_VERSION 1

// NVS API
esp_err_t nvs_config_init(void);

esp_err_t nvs_save_alarm_state_persist(const alarm_state_persist_t *state);
esp_err_t nvs_load_alarm_state_persist(alarm_state_persist_t *state);
esp_err_t nvs_save_alarm_state_simple(alarm_state_t state);
esp_err_t nvs_load_alarm_state(alarm_state_t *state);
esp_err_t nvs_save_event_counter(uint32_t counter);
esp_err_t nvs_load_event_counter(uint32_t *counter);
esp_err_t nvs_save_failed_attempts(uint8_t attempts);
esp_err_t nvs_load_failed_attempts(uint8_t *attempts);
esp_err_t nvs_save_bypass_bitmap(uint8_t index, uint32_t bitmap);
esp_err_t nvs_load_bypass_bitmap(uint8_t index, uint32_t *bitmap);

esp_err_t nvs_save_user(uint8_t user_id, const user_config_t *user);
esp_err_t nvs_load_user(uint8_t user_id, user_config_t *user);
esp_err_t nvs_delete_user(uint8_t user_id);

esp_err_t nvs_save_rf_remote(uint8_t remote_id, const rf_remote_config_t *remote);
esp_err_t nvs_load_rf_remote(uint8_t remote_id, rf_remote_config_t *remote);
esp_err_t nvs_delete_rf_remote(uint8_t remote_id);

esp_err_t nvs_save_wiegand_card(uint16_t card_id, const wiegand_card_config_t *card);
esp_err_t nvs_load_wiegand_card(uint16_t card_id, wiegand_card_config_t *card);
esp_err_t nvs_delete_wiegand_card(uint16_t card_id);

esp_err_t nvs_save_system_config(const system_config_t *config);
esp_err_t nvs_load_system_config(system_config_t *config);

uint16_t crc16_calculate(const uint8_t *data, size_t len);
esp_err_t nvs_factory_reset(void);

#ifdef __cplusplus
}
#endif