/*
 * ESP32 Alarm System - JWT Authentication Header
 */

#pragma once

#include "esp_err.h"
#include <stdbool.h>
#include "esp_http_server.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t auth_jwt_init(void);
esp_err_t auth_jwt_generate(uint8_t user_id, uint8_t permissions, char *token, size_t token_len);
bool auth_jwt_verify(const char *token, uint8_t *out_user_id, uint8_t *out_permissions);
bool auth_jwt_verify_from_req(httpd_req_t *req, uint8_t *out_user_id, uint8_t *out_permissions);

#ifdef __cplusplus
}
#endif