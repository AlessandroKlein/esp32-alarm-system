/*
 * ESP32 Alarm System - DS3234 RTC Driver
 * SPI temperature-compensated RTC with 32kHz output
 */

#include "rtc_abstraction.h"
#include "esp_log.h"
#include "driver/spi_master.h"
#include "driver/gpio.h"
#include <time.h>

static const char *TAG = "rtc_ds3234";

#define DS3234_SPI_HOST       SPI2_HOST
#define DS3234_CS_GPIO        CONFIG_ALARM_RTC_SPI_CS_GPIO

// DS3234 registers (same as DS3231 but SPI)
#define DS3234_REG_SECONDS    0x00
#define DS3234_REG_MINUTES    0x01
#define DS3234_REG_HOURS      0x02
#define DS3234_REG_DAY        0x03
#define DS3234_REG_DATE       0x04
#define DS3234_REG_MONTH      0x05
#define DS3234_REG_YEAR       0x06
#define DS3234_REG_TEMP_MSB   0x11
#define DS3234_REG_TEMP_LSB   0x12
#define DS3234_REG_CONTROL    0x0E
#define DS3234_REG_STATUS     0x0F

#define DS3234_READ_BIT       0x80
#define DS3234_WRITE_BIT      0x00

static spi_device_handle_t s_spi_handle = NULL;

static uint8_t bcd2dec(uint8_t bcd) { return ((bcd >> 4) * 10) + (bcd & 0x0F); }
static uint8_t dec2bcd(uint8_t dec) { return ((dec / 10) << 4) + (dec % 10); }

static esp_err_t ds3234_read_reg(uint8_t reg, uint8_t *value)
{
    if (!s_spi_handle) return ESP_ERR_INVALID_STATE;
    
    uint8_t tx_data[2] = {reg | DS3234_READ_BIT, 0};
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

static esp_err_t ds3234_write_reg(uint8_t reg, uint8_t value)
{
    if (!s_spi_handle) return ESP_ERR_INVALID_STATE;
    
    uint8_t tx_data[2] = {reg | DS3234_WRITE_BIT, value};
    
    spi_transaction_t trans = {
        .length = 16,
        .tx_buffer = tx_data,
    };
    return spi_device_polling_transmit(s_spi_handle, &trans);
}

static esp_err_t ds3234_read_regs(uint8_t reg, uint8_t *buffer, size_t len)
{
    if (!s_spi_handle) return ESP_ERR_INVALID_STATE;
    
    uint8_t *tx_data = malloc(len + 1);
    uint8_t *rx_data = malloc(len + 1);
    if (!tx_data || !rx_data) {
        free(tx_data);
        free(rx_data);
        return ESP_ERR_NO_MEM;
    }
    
    tx_data[0] = reg | DS3234_READ_BIT;
    memset(tx_data + 1, 0, len);
    
    spi_transaction_t trans = {
        .length = (len + 1) * 8,
        .tx_buffer = tx_data,
        .rx_buffer = rx_data,
    };
    esp_err_t ret = spi_device_polling_transmit(s_spi_handle, &trans);
    
    if (ret == ESP_OK) {
        memcpy(buffer, rx_data + 1, len);
    }
    
    free(tx_data);
    free(rx_data);
    return ret;
}

esp_err_t rtc_ds3234_init(void)
{
    ESP_LOGI(TAG, "Initializing DS3234 RTC");

    // Configure CS GPIO
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << DS3234_CS_GPIO),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&io_conf);
    gpio_set_level(DS3234_CS_GPIO, 1);

    // Configure SPI device
    spi_device_interface_config_t devcfg = {
        .clock_speed_hz = 1000000,  // 1 MHz
        .mode = 1,                   // DS3234 uses mode 1 or 3
        .spics_io_num = DS3234_CS_GPIO,
        .queue_size = 2,
    };
    
    esp_err_t ret = spi_bus_add_device(DS3234_SPI_HOST, &devcfg, &s_spi_handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Failed to add SPI device: %s", esp_err_to_name(ret));
        return ret;
    }

    // Check status register
    uint8_t status;
    if (ds3234_read_reg(DS3234_REG_STATUS, &status) == ESP_OK) {
        if (status & 0x80) { // OSF flag
            ESP_LOGW(TAG, "DS3234 oscillator stop flag set");
            ds3234_write_reg(DS3234_REG_STATUS, status & ~0x80);
        }
    }

    // Configure control register
    uint8_t control = 0;
    ds3234_read_reg(DS3234_REG_CONTROL, &control);
    
    // Enable oscillator, battery-backed square wave
    control &= ~(1 << 7); // EOSC = 0 (oscillator enabled)
    control |= (1 << 6);  // BBSQW = 1
    control &= ~((1 << 1) | (1 << 0)); // Disable alarms
    
    ds3234_write_reg(DS3234_REG_CONTROL, control);

    ESP_LOGI(TAG, "DS3234 initialized successfully");
    return ESP_OK;
}

esp_err_t rtc_ds3234_get_time(struct tm *time)
{
    if (!time) return ESP_ERR_INVALID_ARG;
    
    uint8_t buffer[7];
    esp_err_t ret = ds3234_read_regs(DS3234_REG_SECONDS, buffer, 7);
    if (ret != ESP_OK) return ret;
    
    time->tm_sec = bcd2dec(buffer[0] & 0x7F);
    time->tm_min = bcd2dec(buffer[1] & 0x7F);
    time->tm_hour = bcd2dec(buffer[2] & 0x3F); // 24-hour mode
    time->tm_wday = bcd2dec(buffer[3] & 0x07) - 1;
    time->tm_mday = bcd2dec(buffer[4] & 0x3F);
    time->tm_mon = bcd2dec(buffer[5] & 0x1F) - 1;
    time->tm_year = bcd2dec(buffer[6]) + 100;
    time->tm_isdst = -1;
    
    return ESP_OK;
}

esp_err_t rtc_ds3234_set_time(const struct tm *time)
{
    if (!time) return ESP_ERR_INVALID_ARG;
    
    uint8_t buffer[7];
    buffer[0] = dec2bcd(time->tm_sec);
    buffer[1] = dec2bcd(time->tm_min);
    buffer[2] = dec2bcd(time->tm_hour);
    buffer[3] = dec2bcd(time->tm_wday + 1);
    buffer[4] = dec2bcd(time->tm_mday);
    buffer[5] = dec2bcd(time->tm_mon + 1);
    buffer[6] = dec2bcd(time->tm_year - 100);
    
    // Write all registers in one transaction
    uint8_t *tx_data = malloc(8);
    if (!tx_data) return ESP_ERR_NO_MEM;
    
    tx_data[0] = DS3234_REG_SECONDS | DS3234_WRITE_BIT;
    memcpy(tx_data + 1, buffer, 7);
    
    spi_transaction_t trans = {
        .length = 64,
        .tx_buffer = tx_data,
    };
    esp_err_t ret = spi_device_polling_transmit(s_spi_handle, &trans);
    free(tx_data);
    
    if (ret == ESP_OK) {
        ESP_LOGI(TAG, "DS3234 time set: %04d-%02d-%02d %02d:%02d:%02d",
                 time->tm_year + 1900, time->tm_mon + 1, time->tm_mday,
                 time->tm_hour, time->tm_min, time->tm_sec);
    }
    
    return ret;
}

esp_err_t rtc_ds3234_get_temp(float *temp)
{
    if (!temp) return ESP_ERR_INVALID_ARG;
    
    uint8_t msb, lsb;
    esp_err_t ret = ds3234_read_reg(DS3234_REG_TEMP_MSB, &msb);
    if (ret != ESP_OK) return ret;
    
    ret = ds3234_read_reg(DS3234_REG_TEMP_LSB, &lsb);
    if (ret != ESP_OK) return ret;
    
    int16_t temp_raw = (msb << 8) | (lsb >> 6);
    *temp = temp_raw * 0.25f;
    
    return ESP_OK;
}

bool rtc_ds3234_is_running(void)
{
    uint8_t status;
    if (ds3234_read_reg(DS3234_REG_STATUS, &status) != ESP_OK) {
        return false;
    }
    return (status & 0x80) == 0; // OSF flag
}

bool rtc_ds3234_lost_power(void)
{
    uint8_t status;
    if (ds3234_read_reg(DS3234_REG_STATUS, &status) != ESP_OK) {
        return true;
    }
    return (status & 0x80) != 0; // OSF flag
}