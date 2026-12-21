/*
 * ESP32 Alarm System - DS1305/DS1306 RTC Driver
 * SPI RTC with trickle charger and alarms
 */

#include "rtc_abstraction.h"
#include "esp_log.h"
#include "driver/spi_master.h"
#include "driver/gpio.h"
#include <time.h>

static const char *TAG = "rtc_ds1305";

#define DS1305_SPI_HOST       SPI2_HOST
#define DS1305_CS_GPIO        CONFIG_ALARM_RTC_SPI_CS_GPIO

// DS1305 registers
#define DS1305_SEC            0x00
#define DS1305_MIN            0x01
#define DS1305_HOUR           0x02
#define DS1305_DAY            0x03
#define DS1305_DATE           0x04
#define DS1305_MONTH          0x05
#define DS1305_YEAR           0x06
#define DS1305_CTRL           0x07
#define DS1305_TRICKLE        0x08
#define DS1305_ALM0_SEC       0x0A
#define DS1305_ALM0_MIN       0x0B
#define DS1305_ALM0_HOUR      0x0C
#define DS1305_ALM0_DAY       0x0D
#define DS1305_ALM1_SEC       0x0E
#define DS1305_ALM1_MIN       0x0F
#define DS1305_ALM1_HOUR      0x10
#define DS1305_ALM1_DAY       0x11

#define DS1305_READ_BIT       0x80

static spi_device_handle_t s_spi_handle = NULL;

static uint8_t bcd2dec(uint8_t bcd) { return ((bcd >> 4) * 10) + (bcd & 0x0F); }
static uint8_t dec2bcd(uint8_t dec) { return ((dec / 10) << 4) + (dec % 10); }

static esp_err_t ds1305_read_reg(uint8_t reg, uint8_t *value)
{
    if (!s_spi_handle) return ESP_ERR_INVALID_STATE;
    
    uint8_t tx_data[2] = {reg | DS1305_READ_BIT, 0};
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

static esp_err_t ds1305_write_reg(uint8_t reg, uint8_t value)
{
    if (!s_spi_handle) return ESP_ERR_INVALID_STATE;
    
    uint8_t tx_data[2] = {reg, value};
    
    spi_transaction_t trans = {
        .length = 16,
        .tx_buffer = tx_data,
    };
    return spi_device_polling_transmit(s_spi_handle, &trans);
}

esp_err_t rtc_ds1305_init(void)
{
    ESP_LOGI(TAG, "Initializing DS1305 RTC");

    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << DS1305_CS_GPIO),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&io_conf);
    gpio_set_level(DS1305_CS_GPIO, 1);

    spi_device_interface_config_t devcfg = {
        .clock_speed_hz = 1000000,
        .mode = 1,
        .spics_io_num = DS1305_CS_GPIO,
        .queue_size = 2,
    };
    
    esp_err_t ret = spi_bus_add_device(DS1305_SPI_HOST, &devcfg, &s_spi_handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to add SPI device: %s", esp_err_to_name(ret));
        return ret;
    }

    // Enable oscillator
    uint8_t ctrl;
    ds1305_read_reg(DS1305_CTRL, &ctrl);
    ctrl &= ~0x80; // Clear EOSC bit
    ds1305_write_reg(DS1305_CTRL, ctrl);

    // Configure trickle charger if needed
    // ds1305_write_reg(DS1305_TRICKLE, 0xA3); // Example: enabled, 1 diode, 4k ohm

    ESP_LOGI(TAG, "DS1305 initialized successfully");
    return ESP_OK;
}

esp_err_t rtc_ds1305_get_time(struct tm *time)
{
    if (!time) return ESP_ERR_INVALID_ARG;
    
    uint8_t sec, min, hour, day, date, month, year;
    ds1305_read_reg(DS1305_SEC, &sec);
    ds1305_read_reg(DS1305_MIN, &min);
    ds1305_read_reg(DS1305_HOUR, &hour);
    ds1305_read_reg(DS1305_DAY, &day);
    ds1305_read_reg(DS1305_DATE, &date);
    ds1305_read_reg(DS1305_MONTH, &month);
    ds1305_read_reg(DS1305_YEAR, &year);
    
    time->tm_sec = bcd2dec(sec & 0x7F);
    time->tm_min = bcd2dec(min & 0x7F);
    time->tm_hour = bcd2dec(hour & 0x3F);
    time->tm_wday = bcd2dec(day & 0x07) - 1;
    time->tm_mday = bcd2dec(date & 0x3F);
    time->tm_mon = bcd2dec(month & 0x1F) - 1;
    time->tm_year = bcd2dec(year) + 100;
    time->tm_isdst = -1;
    
    return ESP_OK;
}

esp_err_t rtc_ds1305_set_time(const struct tm *time)
{
    if (!time) return ESP_ERR_INVALID_ARG;
    
    ds1305_write_reg(DS1305_SEC, dec2bcd(time->tm_sec));
    ds1305_write_reg(DS1305_MIN, dec2bcd(time->tm_min));
    ds1305_write_reg(DS1305_HOUR, dec2bcd(time->tm_hour));
    ds1305_write_reg(DS1305_DAY, dec2bcd(time->tm_wday + 1));
    ds1305_write_reg(DS1305_DATE, dec2bcd(time->tm_mday));
    ds1305_write_reg(DS1305_MONTH, dec2bcd(time->tm_mon + 1));
    ds1305_write_reg(DS1305_YEAR, dec2bcd(time->tm_year - 100));
    
    ESP_LOGI(TAG, "DS1305 time set: %04d-%02d-%02d %02d:%02d:%02d",
             time->tm_year + 1900, time->tm_mon + 1, time->tm_mday,
             time->tm_hour, time->tm_min, time->tm_sec);
    
    return ESP_OK;
}

esp_err_t rtc_ds1305_get_temp(float *temp)
{
    if (temp) *temp = 0.0f;
    return ESP_ERR_NOT_SUPPORTED; // DS1305 has no temperature sensor
}

bool rtc_ds1305_is_running(void)
{
    uint8_t ctrl;
    ds1305_read_reg(DS1305_CTRL, &ctrl);
    return (ctrl & 0x80) == 0;
}

bool rtc_ds1305_lost_power(void)
{
    // DS1305 doesn't have explicit power-lost flag
    // Could check if time is at default (2000-01-01)
    return false;
}