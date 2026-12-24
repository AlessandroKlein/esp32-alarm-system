/*
 * ESP32 Alarm System - Board Configuration
 * Target-specific pin mappings and hardware definitions
 * Generated from Kconfig or selected at build time
 */

#pragma once

#include "sdkconfig.h"
#include "config_master.h"

#ifdef __cplusplus
extern "C" {
#endif

// =============================================================================
// Target Detection
// =============================================================================
#if CONFIG_IDF_TARGET_ESP32
    #define ALARM_TARGET_ESP32 1
    #define ALARM_TARGET_NAME "ESP32"
    #define ALARM_HAS_DUAL_CORE 1
    #define ALARM_HAS_CAN 1
    #define ALARM_HAS_WIFI 1
    #define ALARM_HAS_BLUETOOTH 1
#elif CONFIG_IDF_TARGET_ESP32S2
    #define ALARM_TARGET_ESP32S2 1
    #define ALARM_TARGET_NAME "ESP32-S2"
    #define ALARM_HAS_DUAL_CORE 0
    #define ALARM_HAS_CAN 0
    #define ALARM_HAS_WIFI 1
    #define ALARM_HAS_BLUETOOTH 0
    #define ALARM_HAS_USB_OTG 1
#elif CONFIG_IDF_TARGET_ESP32S3
    #define ALARM_TARGET_ESP32S3 1
    #define ALARM_TARGET_NAME "ESP32-S3"
    #define ALARM_HAS_DUAL_CORE 1
    #define ALARM_HAS_CAN 1
    #define ALARM_HAS_WIFI 1
    #define ALARM_HAS_BLUETOOTH 1
    #define ALARM_HAS_USB_OTG 1
#elif CONFIG_IDF_TARGET_ESP32C3
    #define ALARM_TARGET_ESP32C3 1
    #define ALARM_TARGET_NAME "ESP32-C3"
    #define ALARM_HAS_DUAL_CORE 0
    #define ALARM_HAS_CAN 0
    #define ALARM_HAS_WIFI 1
    #define ALARM_HAS_BLUETOOTH 1
    #define ALARM_HAS_PSRAM 0
#elif CONFIG_IDF_TARGET_ESP32C6
    #define ALARM_TARGET_ESP32C6 1
    #define ALARM_TARGET_NAME "ESP32-C6"
    #define ALARM_HAS_DUAL_CORE 1
    #define ALARM_HAS_CAN 1
    #define ALARM_HAS_WIFI 1
    #define ALARM_HAS_BLUETOOTH 1
    #define ALARM_HAS_ZIGBEE_THREAD 1
#elif CONFIG_IDF_TARGET_ESP32H2
    #define ALARM_TARGET_ESP32H2 1
    #define ALARM_TARGET_NAME "ESP32-H2"
    #define ALARM_HAS_DUAL_CORE 1
    #define ALARM_HAS_CAN 1
    #define ALARM_HAS_WIFI 0
    #define ALARM_HAS_BLUETOOTH 1
    #define ALARM_HAS_ZIGBEE_THREAD 1
#elif CONFIG_IDF_TARGET_ESP32H4
    #define ALARM_TARGET_ESP32H4 1
    #define ALARM_TARGET_NAME "ESP32-H4"
    #define ALARM_HAS_DUAL_CORE 1
    #define ALARM_HAS_CAN 1
    #define ALARM_HAS_WIFI 0
    #define ALARM_HAS_BLUETOOTH 1
    #define ALARM_HAS_ZIGBEE_THREAD 1
#elif CONFIG_IDF_TARGET_ESP32P4
    #define ALARM_TARGET_ESP32P4 1
    #define ALARM_TARGET_NAME "ESP32-P4"
    #define ALARM_HAS_DUAL_CORE 1
    #define ALARM_HAS_CAN 1
    #define ALARM_HAS_WIFI 0
    #define ALARM_HAS_BLUETOOTH 0
    #define ALARM_HAS_ETHERNET_DUAL 1
#else
    #error "Unsupported target"
#endif

// =============================================================================
// Core Assignment
// =============================================================================
#if ALARM_HAS_DUAL_CORE
    #define ALARM_CORE_ALARM      1  // App Core - Alarm critical tasks
    #define ALARM_CORE_NETWORK    0  // Pro Core - Network/Storage tasks
#else
    #define ALARM_CORE_ALARM      0  // Single core - all tasks on core 0
    #define ALARM_CORE_NETWORK    0
#endif

// =============================================================================
// Default Pin Mappings (can be overridden by Kconfig or board variant)
// =============================================================================

// Siren Output
#ifndef ALARM_PIN_SIREN
    #if CONFIG_IDF_TARGET_ESP32 || CONFIG_IDF_TARGET_ESP32S3
        #define ALARM_PIN_SIREN         2
    #elif CONFIG_IDF_TARGET_ESP32S2
        #define ALARM_PIN_SIREN         2
    #elif CONFIG_IDF_TARGET_ESP32C6 || CONFIG_IDF_TARGET_ESP32H2 || CONFIG_IDF_TARGET_ESP32H4
        #define ALARM_PIN_SIREN         2
    #elif CONFIG_IDF_TARGET_ESP32P4
        #define ALARM_PIN_SIREN         2
    #endif
#endif

// Wiegand
#if CONFIG_ALARM_HAS_WIEGAND
#ifndef ALARM_PIN_WIEGAND_D0
    #define ALARM_PIN_WIEGAND_D0    CONFIG_ALARM_WIEGAND_D0_GPIO
#endif

#ifndef ALARM_PIN_WIEGAND_D1
    #define ALARM_PIN_WIEGAND_D1    CONFIG_ALARM_WIEGAND_D1_GPIO
#endif
#endif

// CAN Bus
#ifndef ALARM_PIN_CAN_TX
    #define ALARM_PIN_CAN_TX        CONFIG_ALARM_CAN_TX_GPIO
#endif

#ifndef ALARM_PIN_CAN_RX
    #define ALARM_PIN_CAN_RX        CONFIG_ALARM_CAN_RX_GPIO
#endif

#ifndef ALARM_PIN_CAN_TERM
    #define ALARM_PIN_CAN_TERM      CONFIG_ALARM_CAN_TERMINATION_GPIO
#endif

// RS-485
#if CONFIG_ALARM_HAS_RS485
#ifndef ALARM_PIN_RS485_TX
    #define ALARM_PIN_RS485_TX      CONFIG_ALARM_RS485_TX_GPIO
#endif

#ifndef ALARM_PIN_RS485_RX
    #define ALARM_PIN_RS485_RX      CONFIG_ALARM_RS485_RX_GPIO
#endif

#ifndef ALARM_PIN_RS485_DE_RE
    #define ALARM_PIN_RS485_DE_RE   CONFIG_ALARM_RS485_DE_RE_GPIO
#endif
#endif

// RF (CC1101)
#ifndef ALARM_PIN_RF_CS
    #define ALARM_PIN_RF_CS         CONFIG_ALARM_RF_CC1101_CS_GPIO
#endif

#ifndef ALARM_PIN_RF_GDO0
    #define ALARM_PIN_RF_GDO0       CONFIG_ALARM_RF_CC1101_GDO0_GPIO
#endif

#ifndef ALARM_PIN_RF_GDO2
    #define ALARM_PIN_RF_GDO2       CONFIG_ALARM_RF_CC1101_GDO2_GPIO
#endif

// Expansor SPI
#if CONFIG_ALARM_HAS_EXPANSOR_SPI
#ifndef ALARM_PIN_EXPANSOR_SPI_CLK
    #define ALARM_PIN_EXPANSOR_SPI_CLK  CONFIG_ALARM_EXPANSOR_SPI_CLK_GPIO
#endif

#ifndef ALARM_PIN_EXPANSOR_SPI_MISO
    #define ALARM_PIN_EXPANSOR_SPI_MISO CONFIG_ALARM_EXPANSOR_SPI_MISO_GPIO
#endif

#ifndef ALARM_PIN_EXPANSOR_SPI_MOSI
    #define ALARM_PIN_EXPANSOR_SPI_MOSI CONFIG_ALARM_EXPANSOR_SPI_MOSI_GPIO
#endif
#endif

// RTC SPI
#if CONFIG_ALARM_HAS_RTC
#ifndef ALARM_PIN_RTC_SPI_CS
    #define ALARM_PIN_RTC_SPI_CS    CONFIG_ALARM_RTC_SPI_CS_GPIO
#endif

#ifndef ALARM_PIN_RTC_SPI_CLK
    #define ALARM_PIN_RTC_SPI_CLK   CONFIG_ALARM_EXPANSOR_SPI_CLK_GPIO  // Shared
#endif

#ifndef ALARM_PIN_RTC_SPI_MISO
    #define ALARM_PIN_RTC_SPI_MISO  CONFIG_ALARM_EXPANSOR_SPI_MISO_GPIO  // Shared
#endif

#ifndef ALARM_PIN_RTC_SPI_MOSI
    #define ALARM_PIN_RTC_SPI_MOSI  CONFIG_ALARM_EXPANSOR_SPI_MOSI_GPIO  // Shared
#endif

// RTC I2C (DS3231)
#ifndef ALARM_PIN_RTC_I2C_SDA
    #define ALARM_PIN_RTC_I2C_SDA   CONFIG_ALARM_RTC_I2C_SDA_GPIO
#endif

#ifndef ALARM_PIN_RTC_I2C_SCL
    #define ALARM_PIN_RTC_I2C_SCL   CONFIG_ALARM_RTC_I2C_SCL_GPIO
#endif
#endif

// Power Monitoring
#if CONFIG_ALARM_HAS_POWER_MONITOR
#ifndef ALARM_PIN_MAINS_DETECT
    #define ALARM_PIN_MAINS_DETECT  CONFIG_ALARM_POWER_MAINS_GPIO
#endif
#endif

// Ethernet (Native EMAC RMII - ESP32, H2, H4, P4 only)
// Native EMAC pins are consistent across targets with EMAC
#if CONFIG_ALARM_HAS_ETHERNET
    #ifndef ALARM_PIN_ETH_MDC
        #define ALARM_PIN_ETH_MDC     23
    #endif
    #ifndef ALARM_PIN_ETH_MDIO
        #define ALARM_PIN_ETH_MDIO    18
    #endif
    #ifndef ALARM_PIN_ETH_PHY_POWER
        #define ALARM_PIN_ETH_PHY_POWER  -1  // Not used, PHY always powered
    #endif
    #ifndef ALARM_PIN_ETH_PHY_ADDR
        #define ALARM_PIN_ETH_PHY_ADDR   0
    #endif
    #ifndef ALARM_PIN_ETH_CLK
        #define ALARM_PIN_ETH_CLK     0
    #endif
    #ifndef ALARM_PIN_ETH_CRS_DV
        #define ALARM_PIN_ETH_CRS_DV  25
    #endif
    #ifndef ALARM_PIN_ETH_RXD0
        #define ALARM_PIN_ETH_RXD0    26
    #endif
    #ifndef ALARM_PIN_ETH_RXD1
        #define ALARM_PIN_ETH_RXD1    27
    #endif
    #ifndef ALARM_PIN_ETH_TX_EN
        #define ALARM_PIN_ETH_TX_EN   22
    #endif
    #ifndef ALARM_PIN_ETH_TXD0
        #define ALARM_PIN_ETH_TXD0    19
    #endif
    #ifndef ALARM_PIN_ETH_TXD1
        #define ALARM_PIN_ETH_TXD1    21
    #endif
#endif

// Ethernet SPI pins (W5500, ENC28J60, DM9051, CH390, KSZ8851SNL)
// Works on ALL targets including S2/S3/C3/C6 (no native EMAC)
#if CONFIG_ALARM_HAS_ETHERNET
    #ifndef ALARM_PIN_ETH_SPI_CS
        #define ALARM_PIN_ETH_SPI_CS   5
    #endif
    #ifndef ALARM_PIN_ETH_SPI_INT
        #define ALARM_PIN_ETH_SPI_INT   4
    #endif
    #ifndef ALARM_PIN_ETH_SPI_RESET
        #define ALARM_PIN_ETH_SPI_RESET  -1
    #endif
#endif

// AP mode button (manual trigger for AP configuration mode)
// GPIO con pull-up, presionar para entrar en modo AP (alarma desconectada de red)
#ifndef ALARM_PIN_AP_BUTTON
    #define ALARM_PIN_AP_BUTTON   0  // GPIO0 (boot button on most dev kits)
#endif

// =============================================================================
// Board Variant Definitions (for custom PCBs)
// =============================================================================
// Define BOARD_VARIANT in CMakeLists.txt or via -DBOARD_VARIANT=xxx

#if defined(BOARD_VARIANT_FORTIS_V1)
    // Fortis v1.0 PCB pinout
    #undef ALARM_PIN_SIREN
    #define ALARM_PIN_SIREN         12
    #undef ALARM_PIN_WIEGAND_D0
    #define ALARM_PIN_WIEGAND_D0    34
    #undef ALARM_PIN_WIEGAND_D1
    #define ALARM_PIN_WIEGAND_D1    35
    #undef ALARM_PIN_CAN_TX
    #define ALARM_PIN_CAN_TX        5
    #undef ALARM_PIN_CAN_RX
    #define ALARM_PIN_CAN_RX        4
    #undef ALARM_PIN_RS485_TX
    #define ALARM_PIN_RS485_TX      17
    #undef ALARM_PIN_RS485_RX
    #define ALARM_PIN_RS485_RX      16
    #undef ALARM_PIN_RS485_DE_RE
    #define ALARM_PIN_RS485_DE_RE   18
    #undef ALARM_PIN_RF_CS
    #define ALARM_PIN_RF_CS         15
    #undef ALARM_PIN_RF_GDO0
    #define ALARM_PIN_RF_GDO0       27
    #undef ALARM_PIN_EXPANSOR_SPI_CLK
    #define ALARM_PIN_EXPANSOR_SPI_CLK  18
    #undef ALARM_PIN_EXPANSOR_SPI_MISO
    #define ALARM_PIN_EXPANSOR_SPI_MISO 19
    #undef ALARM_PIN_EXPANSOR_SPI_MOSI
    #define ALARM_PIN_EXPANSOR_SPI_MOSI 23
    #undef ALARM_PIN_RTC_SPI_CS
    #define ALARM_PIN_RTC_SPI_CS    5

#elif defined(BOARD_VARIANT_FORTIS_V2)
    // Fortis v2.0 PCB pinout (example)
    #undef ALARM_PIN_SIREN
    #define ALARM_PIN_SIREN         13
    // ... other overrides

#endif

// =============================================================================
// GPIO Validation Helpers
// =============================================================================
#define ALARM_GPIO_VALID(gpio)      ((gpio) >= 0 && (gpio) <= 48)
#define ALARM_GPIO_IS_RTC(gpio)     ((gpio) >= 0 && (gpio) <= 17)  // RTC GPIOs on ESP32
#define ALARM_GPIO_IS_INPUT_ONLY(gpio) ((gpio) >= 34 && (gpio) <= 39)  // Input only on ESP32

// =============================================================================
// SPI Host Mapping
// =============================================================================
#define ALARM_SPI_HOST_EXPANSOR     (CONFIG_ALARM_EXPANSOR_SPI_HOST == 2 ? SPI2_HOST : SPI3_HOST)
#define ALARM_SPI_HOST_RTC          (CONFIG_ALARM_RTC_SPI_HOST == 2 ? SPI2_HOST : SPI3_HOST)
#define ALARM_SPI_HOST_RF           (CONFIG_ALARM_RF_CC1101_SPI_HOST == 2 ? SPI2_HOST : SPI3_HOST)

// =============================================================================
// I2C Port Mapping
// =============================================================================
#define ALARM_I2C_PORT_RTC          (CONFIG_ALARM_RTC_I2C_PORT == 0 ? I2C_NUM_0 : I2C_NUM_1)

// =============================================================================
// UART Port Mapping
// =============================================================================
#define ALARM_UART_PORT_RS485       (CONFIG_ALARM_RS485_UART_NUM)

// =============================================================================
// Public API
// =============================================================================

/**
 * @brief Get the target name string
 */
static inline const char *alarm_get_target_name(void)
{
    return ALARM_TARGET_NAME;
}

/**
 * @brief Check if target has dual core
 */
static inline bool alarm_has_dual_core(void)
{
    return ALARM_HAS_DUAL_CORE;
}

/**
 * @brief Check if target has CAN
 */
static inline bool alarm_has_can(void)
{
    return ALARM_HAS_CAN;
}

/**
 * @brief Check if target has WiFi
 */
static inline bool alarm_has_wifi(void)
{
    return ALARM_HAS_WIFI;
}

/**
 * @brief Get siren GPIO
 */
static inline int alarm_get_pin_siren(void)
{
    return ALARM_PIN_SIREN;
}

/**
 * @brief Get Wiegand D0 GPIO
 */
static inline int alarm_get_pin_wiegand_d0(void)
{
    return ALARM_PIN_WIEGAND_D0;
}

/**
 * @brief Get Wiegand D1 GPIO
 */
static inline int alarm_get_pin_wiegand_d1(void)
{
    return ALARM_PIN_WIEGAND_D1;
}

/**
 * @brief Get CAN TX GPIO
 */
static inline int alarm_get_pin_can_tx(void)
{
    return ALARM_PIN_CAN_TX;
}

/**
 * @brief Get CAN RX GPIO
 */
static inline int alarm_get_pin_can_rx(void)
{
    return ALARM_PIN_CAN_RX;
}

/**
 * @brief Get RS-485 TX GPIO
 */
static inline int alarm_get_pin_rs485_tx(void)
{
    return ALARM_PIN_RS485_TX;
}

/**
 * @brief Get RS-485 RX GPIO
 */
static inline int alarm_get_pin_rs485_rx(void)
{
    return ALARM_PIN_RS485_RX;
}

/**
 * @brief Get RS-485 DE/RE GPIO
 */
static inline int alarm_get_pin_rs485_de_re(void)
{
    return ALARM_PIN_RS485_DE_RE;
}

/**
 * @brief Get RF CS GPIO
 */
static inline int alarm_get_pin_rf_cs(void)
{
    return ALARM_PIN_RF_CS;
}

/**
 * @brief Get RF GDO0 GPIO
 */
static inline int alarm_get_pin_rf_gdo0(void)
{
    return ALARM_PIN_RF_GDO0;
}

/**
 * @brief Get Expansor SPI pins
 */
static inline void alarm_get_expansor_spi_pins(int *clk, int *miso, int *mosi)
{
    *clk = ALARM_PIN_EXPANSOR_SPI_CLK;
    *miso = ALARM_PIN_EXPANSOR_SPI_MISO;
    *mosi = ALARM_PIN_EXPANSOR_SPI_MOSI;
}

/**
 * @brief Get RTC SPI pins
 */
static inline void alarm_get_rtc_spi_pins(int *clk, int *miso, int *mosi, int *cs)
{
    *clk = ALARM_PIN_RTC_SPI_CLK;
    *miso = ALARM_PIN_RTC_SPI_MISO;
    *mosi = ALARM_PIN_RTC_SPI_MOSI;
    *cs = ALARM_PIN_RTC_SPI_CS;
}

/**
 * @brief Get RTC I2C pins
 */
static inline void alarm_get_rtc_i2c_pins(int *sda, int *scl)
{
    *sda = ALARM_PIN_RTC_I2C_SDA;
    *scl = ALARM_PIN_RTC_I2C_SCL;
}

/**
 * @brief Get Mains detect GPIO
 */
static inline int alarm_get_pin_mains_detect(void)
{
    return ALARM_PIN_MAINS_DETECT;
}

#ifdef __cplusplus
}
#endif