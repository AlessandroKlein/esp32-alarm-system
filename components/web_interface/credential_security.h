/*
 * ESP32 Alarm System - Credential Security Header
 */

#pragma once

#include "esp_err.h"
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SALT_LEN        16
#define HASH_LEN        32

typedef struct {
    char name[32];
    uint8_t salt[SALT_LEN];
    uint8_t pin_hash[HASH_LEN];
    uint32_t created_at;
    uint32_t last_used;
    uint32_t locked_until;
    uint16_t failed_attempts;
    bool enabled;
} user_credential_t;

esp_err_t credential_hash_pin(const char *pin, const uint8_t *salt, size_t salt_len, 
                               uint8_t *hash, size_t hash_len);
esp_err_t credential_generate_salt(uint8_t *salt, size_t len);
esp_err_t credential_verify_pin(const char *pin, const uint8_t *salt, size_t salt_len,
                                 const uint8_t *stored_hash, size_t hash_len);
esp_err_t credential_create_user(user_credential_t *cred, const char *name, const char *pin);
bool credential_check_lockout(const user_credential_t *cred);
esp_err_t credential_record_failed_attempt(user_credential_t *cred);
esp_err_t credential_record_success(user_credential_t *cred);
esp_err_t credential_change_pin(user_credential_t *cred, const char *old_pin, const char *new_pin);
esp_err_t credential_generate_token(char *token, size_t token_len);
int credential_safe_memcmp(const void *a, const void *b, size_t len);
void credential_secure_zero(void *ptr, size_t len);
esp_err_t credential_generate_random_pin(char *pin, size_t len);
bool credential_check_rate_limit(void);
void credential_reset_rate_limit(void);

#ifdef __cplusplus
}
#endif