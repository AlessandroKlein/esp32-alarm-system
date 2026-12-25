/*
 * ESP32 Alarm System - JWT Authentication
 * HS256 token generation and verification
 */

#include "auth_jwt.h"
#include "esp_log.h"
#include "mbedtls/base64.h"
#include "mbedtls/md.h"
#include "mbedtls/sha256.h"
#include "cJSON.h"
#include <string.h>
#include <time.h>
#include "config_master.h"

static const char *TAG = "auth_jwt";

// JWT secret key (would be loaded from NVS in production)
static uint8_t s_jwt_secret[32] = {
    0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08,
    0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x10,
    0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18,
    0x19, 0x1A, 0x1B, 0x1C, 0x1D, 0x1E, 0x1F, 0x20
};

esp_err_t auth_jwt_init(void)
{
    ESP_LOGI(TAG, "JWT auth initialized");
    // Load secret from NVS in production
    return ESP_OK;
}

// Base64URL encode (no padding, +->-, /->_)
static void base64url_encode(const uint8_t *input, size_t input_len, char *output, size_t *output_len)
{
    size_t olen = 0;
    mbedtls_base64_encode((unsigned char*)output, *output_len, &olen, input, input_len);
    
    // Convert to base64url
    for (size_t i = 0; i < olen; i++) {
        if (output[i] == '+') output[i] = '-';
        else if (output[i] == '/') output[i] = '_';
        else if (output[i] == '=') output[i] = '\0';
    }
    *output_len = strlen(output);
}

// Base64URL decode
static int base64url_decode(const char *input, uint8_t *output, size_t *output_len)
{
    // Convert from base64url
    size_t len = strlen(input);
    char *b64 = malloc(len + 4);
    strcpy(b64, input);
    
    for (size_t i = 0; i < len; i++) {
        if (b64[i] == '-') b64[i] = '+';
        else if (b64[i] == '_') b64[i] = '/';
    }
    
    // Add padding
    while (strlen(b64) % 4 != 0) {
        strcat(b64, "=");
    }
    
    size_t olen = 0;
    int ret = mbedtls_base64_decode(output, *output_len, &olen, (const unsigned char*)b64, strlen(b64));
    *output_len = olen;
    free(b64);
    return ret;
}

// HMAC-SHA256
static void hmac_sha256(const uint8_t *key, size_t key_len, const uint8_t *data, size_t data_len, uint8_t *output)
{
    mbedtls_md_context_t ctx;
    mbedtls_md_init(&ctx);
    mbedtls_md_setup(&ctx, mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), 1);
    mbedtls_md_hmac_starts(&ctx, key, key_len);
    mbedtls_md_hmac_update(&ctx, data, data_len);
    mbedtls_md_hmac_finish(&ctx, output);
    mbedtls_md_free(&ctx);
}

esp_err_t auth_jwt_generate(uint8_t user_id, uint8_t permissions, char *token, size_t token_len)
{
    if (!token || token_len < 256) return ESP_ERR_INVALID_ARG;
    
    // Header
    const char *header = "{\"alg\":\"HS256\",\"typ\":\"JWT\"}";
    
    // Payload
    time_t now = time(NULL);
    char payload[256];
    snprintf(payload, sizeof(payload),
        "{\"sub\":%d,\"perm\":%d,\"iat\":%ld,\"exp\":%ld}",
        user_id, permissions, (long)now, (long)(now + CONFIG_ALARM_WEB_SESSION_TIMEOUT_MIN * 60));
    
    // Encode header
    char encoded_header[128];
    size_t header_len = sizeof(encoded_header);
    base64url_encode((uint8_t*)header, strlen(header), encoded_header, &header_len);
    
    // Encode payload
    char encoded_payload[256];
    size_t payload_len = sizeof(encoded_payload);
    base64url_encode((uint8_t*)payload, strlen(payload), encoded_payload, &payload_len);
    
    // Create signing input
    char signing_input[512];
    snprintf(signing_input, sizeof(signing_input), "%s.%s", encoded_header, encoded_payload);
    
    // Sign
    uint8_t signature[32];
    hmac_sha256(s_jwt_secret, 32, (uint8_t*)signing_input, strlen(signing_input), signature);
    
    // Encode signature
    char encoded_sig[64];
    size_t sig_len = sizeof(encoded_sig);
    base64url_encode(signature, 32, encoded_sig, &sig_len);
    
    // Combine
    snprintf(token, token_len, "%s.%s.%s", encoded_header, encoded_payload, encoded_sig);
    
    return ESP_OK;
}

bool auth_jwt_verify(const char *token, uint8_t *out_user_id, uint8_t *out_permissions)
{
    if (!token) return false;
    
    // Split token
    const char *dot1 = strchr(token, '.');
    const char *dot2 = strrchr(token, '.');
    if (!dot1 || !dot2 || dot1 == dot2) return false;
    
    size_t header_len = dot1 - token;
    size_t payload_len = dot2 - dot1 - 1;
    size_t sig_len = strlen(dot2 + 1);
    
    if (header_len >= 128 || payload_len >= 256 || sig_len >= 64) return false;
    
    // Recreate signing input
    char signing_input[512];
    snprintf(signing_input, sizeof(signing_input), "%.*s.%.*s", 
             (int)header_len, token, (int)payload_len, dot1 + 1);
    
    // Verify signature
    uint8_t expected_sig[32];
    hmac_sha256(s_jwt_secret, 32, (uint8_t*)signing_input, strlen(signing_input), expected_sig);
    
    char expected_sig_b64[64];
    size_t expected_sig_len = sizeof(expected_sig_b64);
    base64url_encode(expected_sig, 32, expected_sig_b64, &expected_sig_len);
    
    if (strncmp(dot2 + 1, expected_sig_b64, sig_len) != 0) {
        ESP_LOGW(TAG, "JWT signature verification failed");
        return false;
    }
    
    // Decode payload
    char payload_b64[256];
    strncpy(payload_b64, dot1 + 1, payload_len);
    payload_b64[payload_len] = '\0';
    
    uint8_t payload_decoded[256];
    size_t decoded_len = sizeof(payload_decoded);
    if (base64url_decode(payload_b64, payload_decoded, &decoded_len) != 0) {
        return false;
    }
    payload_decoded[decoded_len] = '\0';
    
    // Parse JSON payload
    cJSON *json = cJSON_Parse((char*)payload_decoded);
    if (!json) return false;
    
    cJSON *sub = cJSON_GetObjectItem(json, "sub");
    cJSON *perm = cJSON_GetObjectItem(json, "perm");
    cJSON *exp = cJSON_GetObjectItem(json, "exp");
    
    bool valid = false;
    if (cJSON_IsNumber(sub) && cJSON_IsNumber(perm) && cJSON_IsNumber(exp)) {
        // Check expiration
        time_t now = time(NULL);
        if (exp->valueint > now) {
            if (out_user_id) *out_user_id = sub->valueint;
            if (out_permissions) *out_permissions = perm->valueint;
            valid = true;
        }
    }
    
    cJSON_Delete(json);
    return valid;
}

esp_err_t auth_jwt_set_secret(const uint8_t *secret, size_t len)
{
    if (!secret || len != 32) return ESP_ERR_INVALID_ARG;
    memcpy(s_jwt_secret, secret, 32);
    return ESP_OK;
}

bool auth_jwt_verify_from_req(httpd_req_t *req, uint8_t *out_user_id, uint8_t *out_permissions)
{
    if (!req) return false;

    /* Get Authorization header */
    char buf[256];
    size_t buf_len = sizeof(buf);
    esp_err_t ret = httpd_req_get_hdr_value_str(req, "Authorization", buf, buf_len);
    if (ret != ESP_OK) return false;

    /* Expect "Bearer <token>" */
    if (strncmp(buf, "Bearer ", 7) != 0) return false;

    const char *token = buf + 7;
    return auth_jwt_verify(token, out_user_id, out_permissions);
}