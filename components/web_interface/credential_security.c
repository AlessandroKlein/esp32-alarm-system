/*
 * ESP32 Alarm System - Credential Security
 * PIN hashing (PBKDF2-SHA256), secure storage, token management
 */

#include "credential_security.h"
#include "esp_log.h"
#include "esp_random.h"
#include "mbedtls/pkcs5.h"
#include "mbedtls/sha256.h"
#include "mbedtls/md.h"
#include "mbedtls/base64.h"
#include <string.h>
#include "rtc_abstraction.h"

static const char *TAG = "cred_sec";

#define SALT_LEN        16
#define HASH_LEN        32  // SHA-256
#define PBKDF2_ITERATIONS 100000

esp_err_t credential_hash_pin(const char *pin, const uint8_t *salt, size_t salt_len, 
                               uint8_t *hash, size_t hash_len)
{
    if (!pin || !salt || !hash || hash_len < HASH_LEN) {
        return ESP_ERR_INVALID_ARG;
    }
    
    int ret = mbedtls_pkcs5_pbkdf2_hmac_ext(
        MBEDTLS_MD_SHA256,
        (const unsigned char*)pin, strlen(pin),
        salt, salt_len,
        PBKDF2_ITERATIONS,
        hash_len,
        hash
    );
    
    if (ret != 0) {
        ESP_LOGE(TAG, "PBKDF2 failed: %d", ret);
        return ESP_FAIL;
    }
    
    return ESP_OK;
}

esp_err_t credential_generate_salt(uint8_t *salt, size_t len)
{
    if (!salt || len < SALT_LEN) return ESP_ERR_INVALID_ARG;
    
    // Use hardware RNG
    esp_fill_random(salt, len);
    return ESP_OK;
}

esp_err_t credential_verify_pin(const char *pin, const uint8_t *salt, size_t salt_len,
                                 const uint8_t *stored_hash, size_t hash_len)
{
    if (!pin || !salt || !stored_hash || hash_len != HASH_LEN) {
        return ESP_ERR_INVALID_ARG;
    }
    
    uint8_t computed_hash[HASH_LEN];
    esp_err_t ret = credential_hash_pin(pin, salt, salt_len, computed_hash, HASH_LEN);
    if (ret != ESP_OK) return ret;
    
    // Constant-time comparison
    int diff = 0;
    for (size_t i = 0; i < HASH_LEN; i++) {
        diff |= computed_hash[i] ^ stored_hash[i];
    }
    
    return diff == 0 ? ESP_OK : ESP_ERR_INVALID_ARG;
}

esp_err_t credential_create_user(user_credential_t *cred, const char *name, const char *pin)
{
    if (!cred || !name || !pin) return ESP_ERR_INVALID_ARG;
    if (strlen(name) >= sizeof(cred->name)) return ESP_ERR_INVALID_SIZE;
    if (strlen(pin) < 4 || strlen(pin) > 32) return ESP_ERR_INVALID_ARG;
    
    strncpy(cred->name, name, sizeof(cred->name) - 1);
    cred->name[sizeof(cred->name) - 1] = '\0';
    
    credential_generate_salt(cred->salt, SALT_LEN);
    credential_hash_pin(pin, cred->salt, SALT_LEN, cred->pin_hash, HASH_LEN);
    
    cred->created_at = rtc_get_unix_time();
    cred->last_used = 0;
    cred->failed_attempts = 0;
    cred->locked_until = 0;
    cred->enabled = true;
    
    return ESP_OK;
}

bool credential_check_lockout(const user_credential_t *cred)
{
    if (!cred) return true;
    
    if (cred->locked_until > 0) {
        uint32_t now = rtc_get_unix_time();
        if (now < cred->locked_until) {
            return true; // Still locked
        }
        // Lock expired
    }
    return false;
}

esp_err_t credential_record_failed_attempt(user_credential_t *cred)
{
    if (!cred) return ESP_ERR_INVALID_ARG;
    
    cred->failed_attempts++;
    
    if (cred->failed_attempts >= 5) {
        cred->locked_until = rtc_get_unix_time() + 300; // 5 minute lockout
        ESP_LOGW(TAG, "User %s locked out for 5 minutes", cred->name);
    }
    
    return ESP_OK;
}

esp_err_t credential_record_success(user_credential_t *cred)
{
    if (!cred) return ESP_ERR_INVALID_ARG;
    
    cred->failed_attempts = 0;
    cred->locked_until = 0;
    cred->last_used = rtc_get_unix_time();
    
    return ESP_OK;
}

esp_err_t credential_change_pin(user_credential_t *cred, const char *old_pin, const char *new_pin)
{
    if (!cred || !old_pin || !new_pin) return ESP_ERR_INVALID_ARG;
    
    // Verify old PIN
    esp_err_t ret = credential_verify_pin(old_pin, cred->salt, SALT_LEN, cred->pin_hash, HASH_LEN);
    if (ret != ESP_OK) {
        return ESP_ERR_INVALID_ARG; // Wrong old PIN
    }
    
    // Generate new salt and hash
    credential_generate_salt(cred->salt, SALT_LEN);
    credential_hash_pin(new_pin, cred->salt, SALT_LEN, cred->pin_hash, HASH_LEN);
    
    return ESP_OK;
}

// Secure token generation for API sessions
esp_err_t credential_generate_token(char *token, size_t token_len)
{
    if (!token || token_len < 32) return ESP_ERR_INVALID_ARG;
    
    uint8_t random_bytes[24];
    esp_fill_random(random_bytes, sizeof(random_bytes));
    
    // Base64 encode
    size_t olen = 0;
    mbedtls_base64_encode((unsigned char*)token, token_len, &olen, random_bytes, sizeof(random_bytes));
    token[olen] = '\0';
    
    return ESP_OK;
}

// Constant-time memory comparison
int credential_safe_memcmp(const void *a, const void *b, size_t len)
{
    const uint8_t *pa = a;
    const uint8_t *pb = b;
    int diff = 0;
    for (size_t i = 0; i < len; i++) {
        diff |= pa[i] ^ pb[i];
    }
    return diff;
}

// Secure memory zero
void credential_secure_zero(void *ptr, size_t len)
{
    if (!ptr) return;
    volatile uint8_t *p = (volatile uint8_t*)ptr;
    while (len--) {
        *p++ = 0;
    }
}

// Generate random PIN for enrollment (6 digits)
esp_err_t credential_generate_random_pin(char *pin, size_t len)
{
    if (!pin || len < 7) return ESP_ERR_INVALID_ARG;
    
    uint32_t pin_val = esp_random() % 1000000;
    snprintf(pin, len, "%06lu", pin_val);
    return ESP_OK;
}

// Rate limiting for authentication attempts
#define MAX_ATTEMPTS_PER_MINUTE 10

static struct {
    uint32_t timestamps[MAX_ATTEMPTS_PER_MINUTE];
    int count;
    int head;
} s_rate_limiter = {0};

bool credential_check_rate_limit(void)
{
    uint32_t now = rtc_get_unix_time();
    
    // Clean old entries
    int valid = 0;
    for (int i = 0; i < MAX_ATTEMPTS_PER_MINUTE; i++) {
        if (s_rate_limiter.timestamps[i] > now - 60) {
            valid++;
        }
    }
    
    if (valid >= MAX_ATTEMPTS_PER_MINUTE) {
        return false; // Rate limited
    }
    
    // Add current attempt
    s_rate_limiter.timestamps[s_rate_limiter.head] = now;
    s_rate_limiter.head = (s_rate_limiter.head + 1) % MAX_ATTEMPTS_PER_MINUTE;
    if (s_rate_limiter.count < MAX_ATTEMPTS_PER_MINUTE) s_rate_limiter.count++;
    
    return true;
}

void credential_reset_rate_limit(void)
{
    memset(&s_rate_limiter, 0, sizeof(s_rate_limiter));
}