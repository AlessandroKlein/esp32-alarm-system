/*
 * ESP32 Alarm System - RTC Driver Abstraction
 * Unified interface for multiple RTC chips
 */

#include "rtc_abstraction.h"
#include "esp_log.h"
#include "driver/i2c.h"
#include "driver/spi_master.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <string.h>
#include <time.h>
#include <sys/time.h>
#include "config_master.h"
#include "lwip/apps/sntp.h"
#include "esp_task_wdt.h"
static const char *TAG = "rtc_drv";

static rtc_driver_t *s_current_driver = NULL;
static bool s_initialized = false;

// Forward declarations of driver implementations
extern esp_err_t rtc_ds3234_init(void);
extern esp_err_t rtc_ds3234_get_time(struct tm *time);
extern esp_err_t rtc_ds3234_set_time(const struct tm *time);
extern esp_err_t rtc_ds3234_get_temp(float *temp);
extern bool rtc_ds3234_is_running(void);
extern bool rtc_ds3234_lost_power(void);

extern esp_err_t rtc_pcf2129_init(void);
extern esp_err_t rtc_pcf2129_get_time(struct tm *time);
extern esp_err_t rtc_pcf2129_set_time(const struct tm *time);
extern esp_err_t rtc_pcf2129_get_temp(float *temp);
extern bool rtc_pcf2129_is_running(void);
extern bool rtc_pcf2129_lost_power(void);

extern esp_err_t rtc_ds1305_init(void);
extern esp_err_t rtc_ds1305_get_time(struct tm *time);
extern esp_err_t rtc_ds1305_set_time(const struct tm *time);
extern esp_err_t rtc_ds1305_get_temp(float *temp);
extern bool rtc_ds1305_is_running(void);
extern bool rtc_ds1305_lost_power(void);

extern esp_err_t rtc_ds1302_init(void);
extern esp_err_t rtc_ds1302_get_time(struct tm *time);
extern esp_err_t rtc_ds1302_set_time(const struct tm *time);
extern esp_err_t rtc_ds1302_get_temp(float *temp);
extern bool rtc_ds1302_is_running(void);
extern bool rtc_ds1302_lost_power(void);

extern esp_err_t rtc_ds3231_init(void);
extern esp_err_t rtc_ds3231_get_time(struct tm *time);
extern esp_err_t rtc_ds3231_set_time(const struct tm *time);
extern esp_err_t rtc_ds3231_get_temp(float *temp);
extern bool rtc_ds3231_is_running(void);
extern bool rtc_ds3231_lost_power(void);

esp_err_t rtc_driver_init(void)
{
    ESP_LOGI(TAG, "Initializing RTC driver");

    // Select driver based on Kconfig
#if CONFIG_ALARM_RTC_DS3234
    static rtc_driver_t ds3234_driver = {
        .init = rtc_ds3234_init,
        .get_time = rtc_ds3234_get_time,
        .set_time = rtc_ds3234_set_time,
        .get_temp = rtc_ds3234_get_temp,
        .is_running = rtc_ds3234_is_running,
        .lost_power = rtc_ds3234_lost_power,
    };
    s_current_driver = &ds3234_driver;
    ESP_LOGI(TAG, "Selected DS3234 (SPI) RTC driver");
#elif CONFIG_ALARM_RTC_PCF2129
    static rtc_driver_t pcf2129_driver = {
        .init = rtc_pcf2129_init,
        .get_time = rtc_pcf2129_get_time,
        .set_time = rtc_pcf2129_set_time,
        .get_temp = rtc_pcf2129_get_temp,
        .is_running = rtc_pcf2129_is_running,
        .lost_power = rtc_pcf2129_lost_power,
    };
    s_current_driver = &pcf2129_driver;
    ESP_LOGI(TAG, "Selected PCF2129 (SPI) RTC driver");
#elif CONFIG_ALARM_RTC_DS1305
    static rtc_driver_t ds1305_driver = {
        .init = rtc_ds1305_init,
        .get_time = rtc_ds1305_get_time,
        .set_time = rtc_ds1305_set_time,
        .get_temp = rtc_ds1305_get_temp,
        .is_running = rtc_ds1305_is_running,
        .lost_power = rtc_ds1305_lost_power,
    };
    s_current_driver = &ds1305_driver;
    ESP_LOGI(TAG, "Selected DS1305 (SPI) RTC driver");
#elif CONFIG_ALARM_RTC_DS1302
    static rtc_driver_t ds1302_driver = {
        .init = rtc_ds1302_init,
        .get_time = rtc_ds1302_get_time,
        .set_time = rtc_ds1302_set_time,
        .get_temp = rtc_ds1302_get_temp,
        .is_running = rtc_ds1302_is_running,
        .lost_power = rtc_ds1302_lost_power,
    };
    s_current_driver = &ds1302_driver;
    ESP_LOGI(TAG, "Selected DS1302 (SPI) RTC driver");
#elif CONFIG_ALARM_RTC_DS3231
    static rtc_driver_t ds3231_driver = {
        .init = rtc_ds3231_init,
        .get_time = rtc_ds3231_get_time,
        .set_time = rtc_ds3231_set_time,
        .get_temp = rtc_ds3231_get_temp,
        .is_running = rtc_ds3231_is_running,
        .lost_power = rtc_ds3231_lost_power,
    };
    s_current_driver = &ds3231_driver;
    ESP_LOGI(TAG, "Selected DS3231 (I2C) RTC driver");
#else
    ESP_LOGW(TAG, "No hardware RTC selected, using ESP32 internal RTC");
    return ESP_OK;
#endif

    if (s_current_driver && s_current_driver->init) {
        esp_err_t ret = s_current_driver->init();
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "RTC driver init failed: %s", esp_err_to_name(ret));
            return ret;
        }
    }

    s_initialized = true;
    
    // Check if RTC lost power and needs time sync
    if (s_current_driver && s_current_driver->lost_power && s_current_driver->lost_power()) {
        ESP_LOGW(TAG, "RTC lost power, time needs synchronization");
    }
    
    return ESP_OK;
}

esp_err_t rtc_get_time(struct tm *time_out)
{
    if (!s_initialized || !s_current_driver || !s_current_driver->get_time) {
        // Fallback to ESP32 internal RTC
        time_t now;
        time(&now);
        localtime_r(&now, time_out);
        return ESP_OK;
    }
    return s_current_driver->get_time(time_out);
}

esp_err_t rtc_set_time(const struct tm *time_in)
{
    if (!s_initialized || !s_current_driver || !s_current_driver->set_time) {
        // Fallback to ESP32 internal RTC
        struct timeval tv = {.tv_sec = mktime((struct tm*)time_in)};
        settimeofday(&tv, NULL);
        return ESP_OK;
    }
    return s_current_driver->set_time(time_in);
}

esp_err_t rtc_get_temp(float *temp)
{
    if (!s_initialized || !s_current_driver || !s_current_driver->get_temp) {
        if (temp) *temp = 0.0f;
        return ESP_ERR_NOT_SUPPORTED;
    }
    return s_current_driver->get_temp(temp);
}

bool rtc_is_running(void)
{
    if (!s_initialized || !s_current_driver || !s_current_driver->is_running) {
        return true; // ESP32 internal RTC always running
    }
    return s_current_driver->is_running();
}

bool rtc_lost_power(void)
{
    if (!s_initialized || !s_current_driver || !s_current_driver->lost_power) {
        return false;
    }
    return s_current_driver->lost_power();
}

// Get Unix timestamp from RTC
uint32_t rtc_get_unix_time(void)
{
    struct tm tm_time;
    if (rtc_get_time(&tm_time) == ESP_OK) {
        return mktime(&tm_time);
    }
    // Fallback to system time
    time_t now;
    time(&now);
    return (uint32_t)now;
}

// Set Unix timestamp to RTC
esp_err_t rtc_set_unix_time(uint32_t timestamp)
{
    struct tm tm_time;
    localtime_r((time_t*)&timestamp, &tm_time);
    return rtc_set_time(&tm_time);
}

// Sync RTC from NTP
esp_err_t rtc_sync_ntp(void)
{
    ESP_LOGI(TAG, "Syncing RTC from NTP");
    
    // Initialize SNTP using lwip API
    sntp_setoperatingmode(SNTP_OPMODE_POLL);
    sntp_setservername(0, "pool.ntp.org");
    sntp_init();
    
    // Wait for sync (max 10 seconds)
    for (int i = 0; i < 100; i++) {
        vTaskDelay(pdMS_TO_TICKS(100));
        // Check if time has been set (simple approach - check if year > 2020)
        time_t now = 0;
        time(&now);
        struct tm timeinfo;
        localtime_r(&now, &timeinfo);
        if (timeinfo.tm_year > (2020 - 1900)) {
            break;
        }
        // Feed task watchdog if available
        #if CONFIG_ESP_TASK_WDT_EN
        esp_task_wdt_reset();
        #endif
    }
    
    time_t now = 0;
    time(&now);
    struct tm timeinfo;
    localtime_r(&now, &timeinfo);
    
    if (timeinfo.tm_year > (2020 - 1900)) {
        // Write to RTC
        esp_err_t ret = rtc_set_time(&timeinfo);
        if (ret == ESP_OK) {
            ESP_LOGI(TAG, "RTC synchronized from NTP: %04d-%02d-%02d %02d:%02d:%02d",
                     timeinfo.tm_year + 1900, timeinfo.tm_mon + 1, timeinfo.tm_mday,
                     timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);
        }
        return ret;
    }
    
    ESP_LOGW(TAG, "NTP sync timeout");
    return ESP_ERR_TIMEOUT;
}

static void sntp_sync_callback(struct timeval *tv)
{
    ESP_LOGI(TAG, "NTP time synchronized");
}

// Check RTC drift against system time
esp_err_t rtc_check_drift(int *drift_seconds)
{
    if (!drift_seconds) return ESP_ERR_INVALID_ARG;
    
    struct tm rtc_time;
    if (rtc_get_time(&rtc_time) != ESP_OK) {
        return ESP_FAIL;
    }
    
    time_t rtc_timestamp = mktime(&rtc_time);
    time_t sys_timestamp;
    time(&sys_timestamp);
    
    *drift_seconds = (int)(sys_timestamp - rtc_timestamp);
    return ESP_OK;
}

// Enable 32kHz output on RTC (if supported)
esp_err_t rtc_enable_32khz_output(bool enable)
{
    // This would be implemented per-driver
    // DS3231/DS3234 support 32kHz output
    return ESP_ERR_NOT_SUPPORTED;
}