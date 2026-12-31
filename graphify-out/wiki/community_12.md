# JWT Auth

Comunidad **12**: JWT Auth

Nodos: 32

## Nodos

### Funciones / símbolos llamables

- **auth_jwt_generate()** — `components/web_interface/auth_jwt.c`L85
- **auth_jwt_init()** — `components/web_interface/auth_jwt.c`L26
- **auth_jwt_set_secret()** — `components/web_interface/auth_jwt.c`L196
- **auth_jwt_verify()** — `components/web_interface/auth_jwt.c`L128
- **base64url_decode()** — `components/web_interface/auth_jwt.c`L49
- **base64url_encode()** — `components/web_interface/auth_jwt.c`L34
- **credential_change_pin()** — `components/web_interface/credential_security.c`L135
- **credential_check_lockout()** — `components/web_interface/credential_security.c`L96
- **credential_check_rate_limit()** — `components/web_interface/credential_security.c`L209
- **credential_create_user()** — `components/web_interface/credential_security.c`L75
- **credential_generate_random_pin()** — `components/web_interface/credential_security.c`L191
- **credential_generate_salt()** — `components/web_interface/credential_security.c`L46
- **credential_generate_token()** — `components/web_interface/credential_security.c`L153
- **credential_hash_pin()** — `components/web_interface/credential_security.c`L22
- **credential_record_failed_attempt()** — `components/web_interface/credential_security.c`L110
- **credential_record_success()** — `components/web_interface/credential_security.c`L124
- **credential_reset_rate_limit()** — `components/web_interface/credential_security.c`L233
- **credential_safe_memcmp()** — `components/web_interface/credential_security.c`L169
- **credential_secure_zero()** — `components/web_interface/credential_security.c`L181
- **credential_verify_pin()** — `components/web_interface/credential_security.c`L55
- **hmac_sha256()** — `components/web_interface/auth_jwt.c`L74

### Otros símbolos

- **auth_jwt.c** — `components/web_interface/auth_jwt.c`L1
- **base64**
- **credential_security.c** — `components/web_interface/credential_security.c`L1
- **credential_security.h** — `components/web_interface/credential_security.h`L1
- **esp_err_t**
- **esp_err_t**
- **esp_random**
- **md**
- **pkcs5**
- **sha256**
- **user_credential_t** — `components/web_interface/credential_security.h`L17

## Conexiones con otras comunidades

### → Comm Protocols Core (comunidad 2)

- **credential_security.h** imports **stdbool** `L8`
- **credential_security.h** imports **esp_err** `L7`
- **auth_jwt.c** imports **auth_jwt.h** `L6`
- **auth_jwt.c** imports **cjson** `L11`

### → RF/Wiegand Protocols (comunidad 3)

- **auth_jwt.c** imports **esp_log** `L7`
- **credential_security.c** imports **esp_log** `L7`

### → RTC Driver (comunidad 7)

- **auth_jwt.c** imports **time** `L13`
- **credential_security.c** imports **rtc_abstraction.h** `L14`

### → RS485 Modbus (comunidad 13)

- **auth_jwt.c** imports **config_master.h** `L14`

### → Zone Bypass Manager (comunidad 16)

- **auth_jwt.c** imports **string** `L12`
- **credential_security.c** imports **string** `L13`

## Regresar al índice

[Volver al índice](./index.md)