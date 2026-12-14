/*
 * ESP32 Alarm System - DS1302 RTC Driver
 * 3-wire SPI RTC with trickle charger
 */

#include "rtc_abstraction.h"
#include "esp_log.h"
#include "driver/gpio.h"
#include <time.h>

static const char *TAG = "rtc_ds1302";

#define DS1302_SCLK_GPIO      CONFIG_ALARM_RTC_SPI_CLK_GPIO
#define DS1302_IO_GPIO        CONFIG_ALARM_RTC_SPI_MOSI_GPIO  // Shared MOSI/MISO
#define DS1302_CE_GPIO        CONFIG_ALARM_RTC_SPI_CS_GPIO

// DS1302 registers (burst mode addresses)
#define DS1302_SEC            0x80
#define DS1302_MIN            0x82
#define DS1302_HOUR           0x84
#define DS1302_DATE           0x86
#define DS1302_MONTH          0x88
#define DS1302_DAY            0x8A
#define DS1302_YEAR           0x8C
#define DS1302_WP             0x8E
#define DS1302_TRICKLE        0x90
#define DS1302_BURST_READ     0xBF
#define DS1302_BURST_WRITE    0xBE

static void ds1302_write_byte(uint8_t byte)
{
    for (int i = 0; i < 8; i++) {
        gpio_set_level(DS1302_IO_GPIO, (byte >> i) & 1);
        gpio_set_level(DS1302_SCLK_GPIO, 1);
        esp_rom_delay_us(1);
        gpio_set_level(DS1302_SCLK_GPIO, 0);
        esp_rom_delay_us(1);
    }
}

static uint8_t ds1302_read_byte(void)
{
    uint8_t byte = 0;
    gpio_set_direction(DS1302_IO_GPIO, GPIO_MODE_INPUT);
    
    for (int i = 0; i < 8; i++) {
        gpio_set_level(DS1302_SCLK_GPIO, 1);
        esp_rom_delay_us(1);
        byte |= (gpio_get_level(DS1302_IO_GPIO) << i);
        gpio_set_level(DS1302_SCLK_GPIO, 0);
        esp_rom_delay_us(1);
    }
    
    gpio_set_direction(DS1302_IO_GPIO, GPIO_MODE_OUTPUT);
    return byte;
}

static esp_err_t ds1302_write_reg(uint8_t reg, uint8_t value)
{
    gpio_set_level(DS1302_CE_GPIO, 1);
    esp_rom_delay_us(4);
    
    ds1302_write_byte(reg);
    ds1302_write_byte(value);
    
    gpio_set_level(DS1302_CE_GPIO, 0);
    return ESP_OK;
}

static uint8_t ds1302_read_reg(uint8_t reg)
{
    gpio_set_level(DS1302_CE_GPIO, 1);
    esp_rom_delay_us(4);
    
    ds1302_write_byte(reg);
    uint8_t value = ds1302_read_byte();
    
    gpio_set_level(DS1302_CE_GPIO, 0);
    return value;
}

static uint8_t bcd2dec(uint8_t bcd) { return ((bcd >> 4) * 10) + (bcd & 0x0F); }
static uint8_t dec2bcd(uint8_t dec) { return ((dec / 10) << 4) + (dec % 10); }

esp_err_t rtc_ds1302_init(void)
{
    ESP_LOGI(TAG, "Initializing DS1302 RTC");

    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << DS1302_SCLK_GPIO) | (1ULL << DS1302_CE_GPIO),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&io_conf);
    
    // IO pin starts as output
    io_conf.pin_bit_mask = (1ULL << DS1302_IO_GPIO);
    gpio_config(&io_conf);
    
    gpio_set_level(DS1302_SCLK_GPIO, 0);
    gpio_set_level(DS1302_CE_GPIO, 0);

    // Disable write protect
    ds1302_write_reg(DS1302_WP, 0x00);
    
    // Enable oscillator (clear CH bit in seconds register)
    uint8_t sec = ds1302_read_reg(DS1302_SEC);
    sec &= ~0x80;
    ds1302_write_reg(DS1302_SEC, sec);

    // Configure trickle charger if needed
    // ds1302_write_reg(DS1302_TRICKLE, 0xA3);

    ESP_LOGI(TAG, "DS1302 initialized successfully");
    return ESP_OK;
}

esp_err_t rtc_ds1302_get_time(struct tm *time)
{
    if (!time) return ESP_ERR_INVALID_ARG;
    
    // Use burst read for efficiency
    gpio_set_level(DS1302_CE_GPIO, 1);
    esp_rom_delay_us(4);
    
    ds1302_write_byte(DS1302_BURST_READ);
    
    uint8_t sec = ds1302_read_byte();
    uint8_t min = ds1302_read_byte();
    uint8_t hour = ds1302_read_byte();
    uint8_t date = ds1302_read_byte();
    uint8_t month = ds1302_read_byte();
    uint8_t day = ds1302_read_byte();
    uint8_t year = ds1302_read_byte();
    
    gpio_set_level(DS1302_CE_GPIO, 0);
    
    time->tm_sec = bcd2dec(sec & 0x7F);
    time->tm_min = bcd2dec(min & 0x7F);
    time->tm_hour = bcd2dec(hour & 0x3F);
    time->tm_mday = bcd2dec(date & 0x3F);
    time->tm_mon = bcd2dec(month & 0x1F) - 1;
    time->tm_wday = bcd2dec(day & 0x07) - 1;
    time->tm_year = bcd2dec(year) + 100;
    time->tm_isdst = -1;
    
    return ESP_OK;
}

esp_err_t rtc_ds1302_set_time(const struct tm *time)
{
    if (!time) return ESP_ERR_INVALID_ARG;
    
    gpio_set_level(DS1302_CE_GPIO, 1);
    esp_rom_delay_us(4);
    
    ds1302_write_byte(DS1302_BURST_WRITE);
    ds1302_write_byte(dec2bcd(time->tm_sec));
    ds1302_write_byte(dec2bcd(time->tm_min));
    ds1302_write_byte(dec2bcd(time->tm_hour));
    ds1302_write_byte(dec2bcd(time->tm_mday));
    ds1302_write_byte(dec2bcd(time->tm_mon + 1));
    ds1302_write_byte(dec2bcd(time->tm_wday + 1));
    ds1302_write_byte(dec2bcd(time->tm_year - 100));
    ds1302_write_byte(0); // WP register
    
    gpio_set_level(DS1302_CE_GPIO, 0);
    
    ESP_LOGI(TAG, "DS1302 time set: %04d-%02d-%02d %02d:%02d:%02d",
             time->tm_year + 1900, time->tm_mon + 1, time->tm_mday,
             time->tm_hour, time->tm_min, time->tm_sec);
    
    return ESP_OK;
}

esp_err_t rtc_ds1302_get_temp(float *temp)
{
    if (temp) *temp = 0.0f;
    return ESP_ERR_NOT_SUPPORTED;
}

bool rtc_ds1302_is_running(void)
{
    uint8_t sec = ds1302_read_reg(DS1302_SEC);
    return (sec & 0x80) == 0; // CH bit
}

bool rtc_ds1302_lost_power(void)
{
    // DS1302 doesn't have explicit power-lost flag
    return false;
}