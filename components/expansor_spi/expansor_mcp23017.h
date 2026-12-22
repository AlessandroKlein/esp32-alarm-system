/*
 * ESP32 Alarm System - MCP23017 I2C GPIO Expansor Driver
 * 16-channel GPIO expansor vía I2C para zonas digitales y relés
 */

#pragma once

#include "esp_err.h"
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* MCP23017 I2C addresses (0x20-0x27) */
#define MCP23017_ADDR_BASE   0x20

/* MCP23017 registers (Bank 0, sequential mode) */
#define MCP23017_REG_IODIRA   0x00
#define MCP23017_REG_IODIRB   0x01
#define MCP23017_REG_IPOLA    0x02
#define MCP23017_REG_IPOLB    0x03
#define MCP23017_REG_GPINTENA 0x04
#define MCP23017_REG_GPINTENB 0x05
#define MCP23017_REG_DEFVALA  0x06
#define MCP23017_REG_DEFVALB  0x07
#define MCP23017_REG_INTCONA  0x08
#define MCP23017_REG_INTCONB  0x09
#define MCP23017_REG_IOCON    0x0A
#define MCP23017_REG_GPPUA    0x0C
#define MCP23017_REG_GPPUB    0x0D
#define MCP23017_REG_INTFA    0x0E
#define MCP23017_REG_INTFB    0x0F
#define MCP23017_REG_INTCAPA  0x10
#define MCP23017_REG_INTCAPB  0x11
#define MCP23017_REG_GPIOA    0x12
#define MCP23017_REG_GPIOB    0x13
#define MCP23017_REG_OLATA    0x14
#define MCP23017_REG_OLATB    0x15

/* MCP23017 device info */
typedef struct {
    uint8_t device_id;      /* ID del expansor (1-8) */
    uint8_t i2c_addr;       /* Dirección I2C (0x20-0x27) */
    uint8_t sda_gpio;       /* GPIO SDA */
    uint8_t scl_gpio;       /* GPIO SCL */
    bool enabled;           /* Dispositivo habilitado */
    bool detected;          /* Detectado en el bus */
    uint16_t gpio_state;    /* Estado actual de los 16 GPIO */
    uint16_t direction;     /* Dirección: 0=salida, 1=entrada */
    char name[32];          /* Nombre descriptivo */
} mcp23017_info_t;

/* Inicializar un dispositivo MCP23017 */
esp_err_t expansor_mcp23017_init(uint8_t device_id, uint8_t i2c_addr,
                                  uint8_t sda_gpio, uint8_t scl_gpio);

/* Leer los 16 GPIO del MCP23017 */
esp_err_t expansor_mcp23017_read_gpio(uint8_t device_id, uint16_t *gpio_state);

/* Escribir los 16 GPIO del MCP23017 */
esp_err_t expansor_mcp23017_write_gpio(uint8_t device_id, uint16_t gpio_state);

/* Configurar dirección de los 16 GPIO (0=salida, 1=entrada) */
esp_err_t expansor_mcp23017_set_direction(uint8_t device_id, uint16_t direction);

/* Configurar pull-up de los 16 GPIO */
esp_err_t expansor_mcp23017_set_pullup(uint8_t device_id, uint16_t pullup);

/* Obtener información del dispositivo */
esp_err_t expansor_mcp23017_get_info(uint8_t device_id, mcp23017_info_t *info);

/* Habilitar/deshabilitar dispositivo */
esp_err_t expansor_mcp23017_set_enabled(uint8_t device_id, bool enabled);

/* Deinitializar todos los MCP23017 */
esp_err_t expansor_mcp23017_deinit_all(void);

#ifdef __cplusplus
}
#endif
