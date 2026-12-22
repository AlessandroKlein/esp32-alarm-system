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

/* --- Tipos de teclado Wiegand --- */
typedef enum {
    WIEGAND_KEYPAD_TYPE_NUMERIC     = 1,  /* Teclado numérico básico */
    WIEGAND_KEYPAD_TYPE_RFID        = 2,  /* Teclado con RFID (125kHz/13.56MHz) */
    WIEGAND_KEYPAD_TYPE_DISPLAY     = 3,  /* Teclado con pantalla LCD/OLED */
    WIEGAND_KEYPAD_TYPE_FINGERPRINT = 4,  /* Teclado con huella dactilar */
    WIEGAND_KEYPAD_TYPE_FULL        = 5,  /* Todo integrado: teclado+RFID+pantalla+huella */
} wiegand_keypad_type_t;

/* Capacidades del teclado (bitmask) */
#define WIEGAND_CAP_KEYPAD_NUMERIC  (1 << 0)  /* Teclado numérico */
#define WIEGAND_CAP_RFID            (1 << 1)  /* Lector RFID */
#define WIEGAND_CAP_DISPLAY         (1 << 2)  /* Pantalla */
#define WIEGAND_CAP_FINGERPRINT     (1 << 3)  /* Huella dactilar */
#define WIEGAND_CAP_ALL             0x0F

/* Información del dispositivo teclado Wiegand */
typedef struct {
    uint8_t device_id;              /* ID del dispositivo (1-8) */
    wiegand_keypad_type_t type;     /* Tipo de teclado */
    uint8_t capabilities;           /* Bitmask de capacidades */
    bool enabled;                   /* Dispositivo habilitado */
    uint8_t user_id;                /* Usuario asociado por defecto */
    char name[32];                  /* Nombre descriptivo */
} wiegand_keypad_info_t;

/* Datos de evento de teclado (tecla presionada, RFID, huella) */
typedef struct {
    uint8_t device_id;              /* ID del dispositivo teclado */
    uint8_t key;                    /* Tecla presionada (0x00-0x0F, 0x0A=*, 0x0B=#, etc.) */
    bool is_special_key;            /* true si es tecla especial (asterisco, hash, etc) */
    uint32_t rfid_card_number;      /* Número de tarjeta RFID si aplica */
    uint8_t rfid_uid[8];            /* UID de la tarjeta RFID */
    uint8_t rfid_uid_len;           /* Longitud del UID RFID */
    uint8_t fingerprint_id;         /* ID de huella dactilar si aplica */
    bool fingerprint_valid;         /* true si la huella es válida */
    bool access_granted;            /* Acceso concedido */
    uint32_t timestamp;             /* Timestamp del evento */
} wiegand_keypad_event_t;

esp_err_t wiegand_init(void);
esp_err_t wiegand_enroll_card(uint16_t card_id, const uint8_t *uid, uint8_t uid_len, 
                              uint8_t format, uint8_t user_id);
esp_err_t wiegand_get_card_data(wiegand_card_data_t *data, uint32_t timeout_ms);
esp_err_t wiegand_parse_bits(const uint8_t *bits, uint8_t bit_count, 
                             uint8_t format, uint16_t *facility_code, uint32_t *card_number);
esp_err_t wiegand_deinit(void);

/* --- Nuevas funciones para teclados --- */

/* Registrar un teclado Wiegand */
esp_err_t wiegand_keypad_register(uint8_t device_id, wiegand_keypad_type_t type,
                                   uint8_t capabilities, const char *name);

/* Obtener información de un teclado registrado */
esp_err_t wiegand_keypad_get_info(uint8_t device_id, wiegand_keypad_info_t *info);

/* Obtener evento de teclado (tecla, RFID, huella) */
esp_err_t wiegand_keypad_get_event(wiegand_keypad_event_t *event, uint32_t timeout_ms);

/* Enviar comando al teclado (para pantallas: mostrar texto, etc.) */
esp_err_t wiegand_keypad_send_command(uint8_t device_id, uint8_t cmd, 
                                       const uint8_t *data, uint8_t data_len);

/* Configurar acceso por teclado (habilitar/deshabilitar dispositivo) */
esp_err_t wiegand_keypad_set_enabled(uint8_t device_id, bool enabled);

/* Traductores de nivel de voltaje */
typedef enum {
    LEVEL_SHIFTER_NONE       = 0,  /* Sin traductor, conexión directa */
    LEVEL_SHIFTER_74LVC244   = 1,  /* Buffer 8-bit 3.3V tolerant */
    LEVEL_SHIFTER_74AHCT125  = 2,  /* Buffer quad con 3-state */
    LEVEL_SHIFTER_SN74LVC2G14 = 3, /* Schmitt trigger inverter */
} level_shifter_t;

/* Configurar traductor de nivel para líneas Wiegand D0/D1 */
esp_err_t wiegand_level_shifter_config(level_shifter_t type,
                                        uint8_t d0_in_gpio, uint8_t d0_out_gpio,
                                        uint8_t d1_in_gpio, uint8_t d1_out_gpio);

/* Obtener el tipo de traductor de nivel configurado */
level_shifter_t wiegand_level_shifter_get_type(void);

#ifdef __cplusplus
}
#endif