/*
 * ESP32 Alarm System - ADS1115 I2C ADC Driver
 * 4-channel 16-bit ADC para EOL/DEOL de alta precisión
 */

#pragma once

#include "esp_err.h"
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ADS1115 I2C addresses (0x48-0x4F) */
#define ADS1115_ADDR_BASE   0x48

/* ADS1115 registers */
#define ADS1115_REG_CONVERSION  0x00
#define ADS1115_REG_CONFIG      0x01
#define ADS1115_REG_LO_THRESH   0x02
#define ADS1115_REG_HI_THRESH   0x03

/* Config register bits */
#define ADS1115_CONFIG_OS_SINGLE       0x8000
#define ADS1115_CONFIG_MUX_DIFF_0_1    0x0000
#define ADS1115_CONFIG_MUX_DIFF_0_3    0x1000
#define ADS1115_CONFIG_MUX_DIFF_1_3    0x2000
#define ADS1115_CONFIG_MUX_DIFF_2_3    0x3000
#define ADS1115_CONFIG_MUX_SINGLE_0    0x4000
#define ADS1115_CONFIG_MUX_SINGLE_1    0x5000
#define ADS1115_CONFIG_MUX_SINGLE_2    0x6000
#define ADS1115_CONFIG_MUX_SINGLE_3    0x7000

#define ADS1115_CONFIG_PGA_6_144V   0x0000
#define ADS1115_CONFIG_PGA_4_096V   0x0200
#define ADS1115_CONFIG_PGA_2_048V   0x0400
#define ADS1115_CONFIG_PGA_1_024V   0x0600
#define ADS1115_CONFIG_PGA_0_512V   0x0800
#define ADS1115_CONFIG_PGA_0_256V   0x0A00

#define ADS1115_CONFIG_MODE_CONTINUOUS 0x0000
#define ADS1115_CONFIG_MODE_SINGLESHOT 0x0100

#define ADS1115_CONFIG_DR_8SPS    0x0000
#define ADS1115_CONFIG_DR_16SPS   0x0020
#define ADS1115_CONFIG_DR_32SPS   0x0040
#define ADS1115_CONFIG_DR_64SPS   0x0060
#define ADS1115_CONFIG_DR_128SPS  0x0080
#define ADS1115_CONFIG_DR_250SPS  0x00A0
#define ADS1115_CONFIG_DR_475SPS  0x00C0
#define ADS1115_CONFIG_DR_860SPS  0x00E0

#define ADS1115_CONFIG_COMP_MODE_WINDOW   0x0010
#define ADS1115_CONFIG_COMP_MODE_TRAD     0x0000
#define ADS1115_CONFIG_COMP_POL_ACTIVE_LOW 0x0000
#define ADS1115_CONFIG_COMP_POL_ACTIVE_HIGH 0x0008
#define ADS1115_CONFIG_COMP_LAT_DISABLE   0x0000
#define ADS1115_CONFIG_COMP_LAT_ENABLE    0x0004
#define ADS1115_CONFIG_COMP_QUE_DISABLE   0x0003

/* Tipos de ganancia para voltaje */
typedef enum {
    ADS1115_GAIN_6_144V = 0,
    ADS1115_GAIN_4_096V = 1,
    ADS1115_GAIN_2_048V = 2,
    ADS1115_GAIN_1_024V = 3,
    ADS1115_GAIN_0_512V = 4,
    ADS1115_GAIN_0_256V = 5,
} ads1115_gain_t;

/* Canales del ADS1115 */
typedef enum {
    ADS1115_CHANNEL_0 = 0,
    ADS1115_CHANNEL_1 = 1,
    ADS1115_CHANNEL_2 = 2,
    ADS1115_CHANNEL_3 = 3,
} ads1115_channel_t;

/* Información de un dispositivo ADS1115 */
typedef struct {
    uint8_t device_id;      /* ID del expansor (1-8) */
    uint8_t i2c_addr;       /* Dirección I2C (0x48-0x4F) */
    uint8_t sda_gpio;       /* GPIO SDA */
    uint8_t scl_gpio;       /* GPIO SCL */
    bool enabled;           /* Dispositivo habilitado */
    bool detected;          /* Detectado en el bus */
    ads1115_gain_t gain;    /* Ganancia configurada */
    char name[32];          /* Nombre descriptivo */
} ads1115_info_t;

/* Inicializar un dispositivo ADS1115 */
esp_err_t expansor_ads1115_init(uint8_t device_id, uint8_t i2c_addr,
                                 uint8_t sda_gpio, uint8_t scl_gpio,
                                 ads1115_gain_t gain);

/* Leer un canal del ADS1115 (valor crudo 16-bit) */
esp_err_t expansor_ads1115_read_channel(uint8_t device_id, ads1115_channel_t channel,
                                         int16_t *raw_value);

/* Leer un canal del ADS1115 y convertir a voltaje (mV) */
esp_err_t expansor_ads1115_read_voltage_mv(uint8_t device_id, ads1115_channel_t channel,
                                            int32_t *voltage_mv);

/* Convertir valor crudo a voltaje (mV) */
int32_t expansor_ads1115_raw_to_mv(int16_t raw_value, ads1115_gain_t gain);

/* Obtener información del dispositivo */
esp_err_t expansor_ads1115_get_info(uint8_t device_id, ads1115_info_t *info);

/* Habilitar/deshabilitar dispositivo */
esp_err_t expansor_ads1115_set_enabled(uint8_t device_id, bool enabled);

/* Deinitializar todos los ADS1115 */
esp_err_t expansor_ads1115_deinit_all(void);

#ifdef __cplusplus
}
#endif
