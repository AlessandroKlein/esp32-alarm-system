/*
 * ESP32 Alarm System - PCF2129/PCF2127 RTC Driver
 * SPI temperature-compensated RTC with battery switchover
 */

#include "rtc_abstraction.h"
#include "esp_log.h"
#include "driver/spi_master.h"
#include "driver/gpio.h"
#include <time.h>

static const char *TAG = "rtc_pcf2129";

#define PCF2129_SPI_HOST      SPI2_HOST
#define PCF2129_CS_GPIO       CONFIG_ALARM_RTC_SPI_CS_GPIO

// PCF2129 registers
#define PCF2129_CTRL1         0x00
#define PCF2129_CTRL2         0x01
#define PCF2129_SECONDS       0x02
#define PCF2129_MINUTES       0x03
#define PCF2129_HOURS         0x04
#define PCF2129_DAYS          0x05
#define PCF2129_WEEKDAYS      0x06
#define PCF2129_MONTHS        0x07
#define PCF2129_YEARS         0x08
#define PCF2129_TEMP          0x09
#define PCF2129_BAT_SW        0x0A

#define PCF2129_READ_BIT      0x80

static spi_device_handle_t s_spi_handle = NULL;

static uint8_t bcd2dec(uint8_t bcd) { return ((bcd >> 4) * 10) + (bcd & 0x0F); }
static uint8_t dec2bcd(uint8_t dec) { return ((dec / 10) << 4) + (dec % 10); }

static esp_err_t pcf2129_read_reg(uint8_t reg, uint8_t *value)
{
    if (!s_spi_handle) return ESP_ERR_INVALID_STATE;
    
    uint8_t tx_data[2] = {reg | PCF2129_READ_BIT, 0};
    uint8_t rx_data[2] = {0};
    
    spi_transaction_t trans = {
        .length = 16,
        .tx_buffer = tx_data,
        .rx_buffer = rx_data,
    };
    esp_err_t ret = spi_device_polling_transmit(s_spi_handle, &trans);
    if (ret == ESP_OK) *value = rx_data[1];
    return ret;
}

static esp_err_t pcf2129_write_reg(uint8_t reg, uint8_t value)
{
    if (!s_spi_handle) return ESP_ERR_INVALID_STATE;
    
    uint8_t tx_data[2] = {reg, value};
    
    spi_transaction_t trans = {
        .length = 16,
        .tx_buffer = tx_data,
    };
    return spi_device_polling_transmit(s_spi_handle, &trans);
}

esp_err_t rtc_pcf2129_init(void)
{
    ESP_LOGI(TAG, "Initializing PCF2129 RTC");

    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << PCF2129_CS_GPIO),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&io_conf);
    gpio_set_level(PCF2129_CS_GPIO, 1);

    spi_device_interface_config_t devcfg = {
        .clock_speed_hz = 1000000,
        .mode = 0,
        .spics_io_num = PCF2129_CS_GPIO,
        .queue_size = 2,
    };
    
    esp_err_t ret = spi_bus_add_device(PCF2129_SPI_HOST, &devcfg, &s_spi_handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to add SPI device: %s", esp_err_to_name(ret));
        return ret;
    }

    // Check control registers
    uint8_t ctrl1, ctrl2;
    pcf2129_read_reg(PCF2129_CTRL1, &ctrl1);
    pcf2129_read_reg(PCF2129_CTRL2, &ctrl2);
    
    // Enable oscillator, disable stop bit
    ctrl1 &= ~0x80; // STOP = 0
    pcf2129_write_reg(PCF2129_CTRL1, ctrl1);
    
    // Enable battery switchover
    ctrl2 |= 0x80; // BSE = 1
    pcf2129_write_reg(PCF2129_CTRL2, ctrl2);

    ESP_LOGI(TAG, "PCF2129 initialized successfully");
    return ESP_OK;
}

esp_err_t rtc_pcf2129_get_time(struct tm *time)
{
    if (!time) return ESP_ERR_INVALID_ARG;
    
    uint8_t seconds, minutes, hours, days, weekdays, months, years;
    pcf2129_read_reg(PCF2129_SECONDS, &seconds);
    pcf2129_read_reg(PCF2129_MINUTES, &minutes);
    pcf2129_read_reg(PCF2129_HOURS, &hours);
    pcf2129_read_reg(PCF2129_DAYS, &days);
    pcf2129_read_reg(PCF2129_WEEKDAYS, &weekdays);
    pcf2129_read_reg(PCF2129_MONTHS, &months);
    pcf2129_read_reg(PCF2129_YEARS, &years);
    
    time->tm_sec = bcd2dec(seconds & 0x7F);
    time->tm_min = bcd2dec(minutes & 0x7F);
    time->tm_hour = bcd2dec(hours & 0x3F);
    time->tm_mday = bcd2dec(days & 0x3F);
    time->tm_wday = bcd2dec(weekdays & 0x07) - 1;
    time->tm_mon = bcd2dec(months & 0x1F) - 1;
    time->tm_year = bcd2dec(years) + 100;
    time->tm_isdst = -1;
    
    return ESP_OK;
}

esp_err_t rtc_pcf2129_set_time(const struct tm *time)
{
    if (!time) return ESP_ERR_INVALID_ARG;
    
    pcf2129_write_reg(PCF2129_SECONDS, dec2bcd(time->tm_sec));
    pcf2129_write_reg(PCF2129_MINUTES, dec2bcd(time->tm_min));
    pcf2129_write_reg(PCF2129_HOURS, dec2bcd(time->tm_hour));
    pcf2129_write_reg(PCF2129_DAYS, dec2bcd(time->tm_mday));
    pcf2129_write_reg(PCF2129_WEEKDAYS, dec2bcd(time->tm_wday + 1));
    pcf2129_write_reg(PCF2129_MONTHS, dec2bcd(time->tm_mon + 1));
    pcf2129_write_reg(PCF2129_YEARS, dec2bcd(time->tm_year - 100));
    
    ESP_LOGI(TAG, "PCF2129 time set: %04d-%02d-%02d %02d:%02d:%02d",
             time->tm_year + 1900, time->tm_mon + 1, time->tm_mday,
             time->tm_hour, time->tm_min, time->tm_sec);
    
    return ESP_OK;
}

esp_err_t rtc_pcf2129_get_temp(float *temp)
{
    if (!temp) return ESP_ERR_INVALID_ARG;
    
    uint8_t temp_reg;
    pcf2129_read_reg(PCF2129_TEMP, &temp_reg);
    
    // Temperature in 0.5°C steps, offset by -40°C
    *temp = (int8_t)temp_reg * 0.5f;
    
    return ESP_OK;
}

bool rtc_pcf2129_is_running(void)
{
    uint8_t ctrl1;
    pcf2129_read_reg(PCF2129_CTRL1, &ctrl1);
    return (ctrl1 & 0x80) == 0; // STOP bit
}

bool rtc_pcf2129_lost_power(void)
{
    uint8_t ctrl1;
    pcf2129_read_reg(PCF2129_CTRL1, &ctrl1);
    return (ctrl1 & 0x40) != 0; // POR flag
}