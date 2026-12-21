/*
 * ESP32 Alarm System - DS3231 RTC Driver
 * I2C temperature-compensated RTC with 32kHz output
 */

#include "rtc_abstraction.h"
#include "esp_log.h"
#include "driver/i2c.h"
#include <time.h>

static const char *TAG = "rtc_ds3231";

#define DS3231_I2C_ADDR       0x68
#define DS3231_REG_SECONDS    0x00
#define DS3231_REG_MINUTES    0x01
#define DS3231_REG_HOURS      0x02
#define DS3231_REG_DAY        0x03
#define DS3231_REG_DATE       0x04
#define DS3231_REG_MONTH      0x05
#define DS3231_REG_YEAR       0x06
#define DS3231_REG_TEMP_MSB   0x11
#define DS3231_REG_TEMP_LSB   0x12
#define DS3231_REG_CONTROL    0x0E
#define DS3231_REG_STATUS     0x0F
#define DS3231_REG_AGING      0x10

#define DS3231_CONTROL_EOSC   (1 << 7)  // Enable oscillator
#define DS3231_CONTROL_BBSQW  (1 << 6)  // Battery-backed square wave
#define DS3231_CONTROL_CONV   (1 << 5)  // Convert temperature
#define DS3231_CONTROL_RS2    (1 << 4)  // Rate select 2
#define DS3231_CONTROL_RS1    (1 << 3)  // Rate select 1
#define DS3231_CONTROL_INTCN  (1 << 2)  // Interrupt control
#define DS3231_CONTROL_A2IE   (1 << 1)  // Alarm 2 interrupt enable
#define DS3231_CONTROL_A1IE   (1 << 0)  // Alarm 1 interrupt enable

#define DS3231_STATUS_OSF     (1 << 7)  // Oscillator stop flag
#define DS3231_STATUS_BB32K   (1 << 6)  // Battery-backed 32kHz
#define DS3231_STATUS_CRATE1  (1 << 5)  // Conversion rate 1
#define DS3231_STATUS_CRATE0  (1 << 4)  // Conversion rate 0
#define DS3231_STATUS_EN32K   (1 << 3)  // Enable 32kHz output
#define DS3231_STATUS_BSY     (1 << 2)  // Busy
#define DS3231_STATUS_A2F     (1 << 1)  // Alarm 2 flag
#define DS3231_STATUS_A1F     (1 << 0)  // Alarm 1 flag

static int s_i2c_port = 0;

static esp_err_t ds3231_read_reg(uint8_t reg, uint8_t *value)
{
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (DS3231_I2C_ADDR << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, reg, true);
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (DS3231_I2C_ADDR << 1) | I2C_MASTER_READ, true);
    i2c_master_read_byte(cmd, value, I2C_MASTER_NACK);
    i2c_master_stop(cmd);
    esp_err_t ret = i2c_master_cmd_begin(s_i2c_port, cmd, pdMS_TO_TICKS(100));
    i2c_cmd_link_delete(cmd);
    return ret;
}

static esp_err_t ds3231_write_reg(uint8_t reg, uint8_t value)
{
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (DS3231_I2C_ADDR << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, reg, true);
    i2c_master_write_byte(cmd, value, true);
    i2c_master_stop(cmd);
    esp_err_t ret = i2c_master_cmd_begin(s_i2c_port, cmd, pdMS_TO_TICKS(100));
    i2c_cmd_link_delete(cmd);
    return ret;
}

static esp_err_t ds3231_read_regs(uint8_t reg, uint8_t *buffer, size_t len)
{
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (DS3231_I2C_ADDR << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, reg, true);
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (DS3231_I2C_ADDR << 1) | I2C_MASTER_READ, true);
    if (len > 1) {
        i2c_master_read(cmd, buffer, len - 1, I2C_MASTER_ACK);
    }
    i2c_master_read_byte(cmd, buffer + len - 1, I2C_MASTER_NACK);
    i2c_master_stop(cmd);
    esp_err_t ret = i2c_master_cmd_begin(s_i2c_port, cmd, pdMS_TO_TICKS(100));
    i2c_cmd_link_delete(cmd);
    return ret;
}

// BCD to decimal
static uint8_t bcd2dec(uint8_t bcd)
{
    return ((bcd >> 4) * 10) + (bcd & 0x0F);
}

// Decimal to BCD
static uint8_t dec2bcd(uint8_t dec)
{
    return ((dec / 10) << 4) + (dec % 10);
}

esp_err_t rtc_ds3231_init(void)
{
    ESP_LOGI(TAG, "Initializing DS3231 RTC");

    s_i2c_port = CONFIG_ALARM_RTC_I2C_PORT;
    
    // Check if I2C already initialized
    // If not, initialize it
    i2c_config_t conf = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = CONFIG_ALARM_RTC_I2C_SDA_GPIO,
        .scl_io_num = CONFIG_ALARM_RTC_I2C_SCL_GPIO,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = 100000,
    };
    
    // Try to install driver (may already be installed)
    i2c_driver_install(s_i2c_port, conf.mode, 0, 0, 0);
    i2c_param_config(s_i2c_port, &conf);

    // Read status register to check oscillator stop flag
    uint8_t status;
    if (ds3231_read_reg(DS3231_REG_STATUS, &status) == ESP_OK) {
        if (status & DS3231_STATUS_OSF) {
            ESP_LOGW(TAG, "DS3231 oscillator stop flag set - RTC lost power");
            // Clear OSF flag
            ds3231_write_reg(DS3231_REG_STATUS, status & ~DS3231_STATUS_OSF);
        }
        
        // Enable 32kHz output if configured
        if (CONFIG_ALARM_RTC_32KHZ_OUTPUT) {
            ds3231_write_reg(DS3231_REG_STATUS, status | DS3231_STATUS_EN32K);
        }
    }

    // Configure control register
    uint8_t control = 0;
    ds3231_read_reg(DS3231_REG_CONTROL, &control);
    
    // Enable oscillator, disable alarms, enable 32kHz output on battery
    control &= ~(DS3231_CONTROL_EOSC | DS3231_CONTROL_A1IE | DS3231_CONTROL_A2IE | DS3231_CONTROL_INTCN);
    control |= DS3231_CONTROL_BBSQW;
    
    // Set square wave rate to 1Hz (RS1=0, RS2=0)
    control &= ~(DS3231_CONTROL_RS1 | DS3231_CONTROL_RS2);
    
    ds3231_write_reg(DS3231_REG_CONTROL, control);

    ESP_LOGI(TAG, "DS3231 initialized successfully");
    return ESP_OK;
}

esp_err_t rtc_ds3231_get_time(struct tm *time)
{
    if (!time) return ESP_ERR_INVALID_ARG;
    
    uint8_t buffer[7];
    esp_err_t ret = ds3231_read_regs(DS3231_REG_SECONDS, buffer, 7);
    if (ret != ESP_OK) return ret;
    
    time->tm_sec = bcd2dec(buffer[0] & 0x7F);
    time->tm_min = bcd2dec(buffer[1] & 0x7F);
    
    // Hours register: bit 6 = 12/24 hour mode
    uint8_t hours_reg = buffer[2];
    if (hours_reg & 0x40) {
        // 12-hour mode
        time->tm_hour = bcd2dec(hours_reg & 0x1F);
        if (hours_reg & 0x20) time->tm_hour += 12; // PM
    } else {
        // 24-hour mode
        time->tm_hour = bcd2dec(hours_reg & 0x3F);
    }
    
    time->tm_wday = bcd2dec(buffer[3] & 0x07) - 1; // 0-6, Sunday=0
    time->tm_mday = bcd2dec(buffer[4] & 0x3F);
    time->tm_mon = bcd2dec(buffer[5] & 0x1F) - 1; // 0-11
    time->tm_year = bcd2dec(buffer[6]) + 100; // Years since 1900 (2000-2099)
    
    time->tm_isdst = -1;
    
    return ESP_OK;
}

esp_err_t rtc_ds3231_set_time(const struct tm *time)
{
    if (!time) return ESP_ERR_INVALID_ARG;
    
    uint8_t buffer[7];
    buffer[0] = dec2bcd(time->tm_sec);
    buffer[1] = dec2bcd(time->tm_min);
    buffer[2] = dec2bcd(time->tm_hour); // 24-hour mode
    buffer[3] = dec2bcd(time->tm_wday + 1); // 1-7, Sunday=1
    buffer[4] = dec2bcd(time->tm_mday);
    buffer[5] = dec2bcd(time->tm_mon + 1);
    buffer[6] = dec2bcd(time->tm_year - 100); // Years since 2000
    
    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (DS3231_I2C_ADDR << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, DS3231_REG_SECONDS, true);
    i2c_master_write(cmd, buffer, 7, true);
    i2c_master_stop(cmd);
    esp_err_t ret = i2c_master_cmd_begin(s_i2c_port, cmd, pdMS_TO_TICKS(100));
    i2c_cmd_link_delete(cmd);
    
    if (ret == ESP_OK) {
        ESP_LOGI(TAG, "DS3231 time set: %04d-%02d-%02d %02d:%02d:%02d",
                 time->tm_year + 1900, time->tm_mon + 1, time->tm_mday,
                 time->tm_hour, time->tm_min, time->tm_sec);
    }
    
    return ret;
}

esp_err_t rtc_ds3231_get_temp(float *temp)
{
    if (!temp) return ESP_ERR_INVALID_ARG;
    
    uint8_t msb, lsb;
    esp_err_t ret = ds3231_read_reg(DS3231_REG_TEMP_MSB, &msb);
    if (ret != ESP_OK) return ret;
    
    ret = ds3231_read_reg(DS3231_REG_TEMP_LSB, &lsb);
    if (ret != ESP_OK) return ret;
    
    // Temperature is 10-bit signed value, 0.25°C resolution
    int16_t temp_raw = (msb << 8) | (lsb >> 6);
    *temp = temp_raw * 0.25f;
    
    return ESP_OK;
}

bool rtc_ds3231_is_running(void)
{
    uint8_t status;
    if (ds3231_read_reg(DS3231_REG_STATUS, &status) != ESP_OK) {
        return false;
    }
    return (status & DS3231_STATUS_OSF) == 0;
}

bool rtc_ds3231_lost_power(void)
{
    uint8_t status;
    if (ds3231_read_reg(DS3231_REG_STATUS, &status) != ESP_OK) {
        return true; // Assume lost power if can't read
    }
    return (status & DS3231_STATUS_OSF) != 0;
}