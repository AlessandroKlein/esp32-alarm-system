/*
 * ESP32 Alarm System - Security & Resilience Driver
 * Tamper switch, hardware watchdog, cellular 4G LTE, RTC battery backup
 */

#include "security.h"
#include "config_master.h"
#include "esp_log.h"
#include "driver/gpio.h"
#include "driver/uart.h"
#include "driver/i2c.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_timer.h"
#include "nvs_flash.h"
#include "nvs.h"
#include <string.h>
#include <time.h>

static const char *TAG = "security";

/* ============================================================================
 * Tamper Switch
 * ============================================================================ */

static tamper_event_t s_tamper_event = TAMPER_NONE;
static bool s_tamper_initialized = false;

esp_err_t tamper_switch_init(void)
{
#if !CONFIG_ALARM_USE_TAMPER_SWITCH
    return ESP_OK;
#endif

    ESP_LOGI(TAG, "Initializing tamper switch");

    if (CONFIG_ALARM_TAMPER_CABINET_GPIO >= 0) {
        gpio_config_t io_conf = {
            .pin_bit_mask = (1ULL << (uint32_t)CONFIG_ALARM_TAMPER_CABINET_GPIO),
            .mode = GPIO_MODE_INPUT,
            .pull_up_en = GPIO_PULLUP_ENABLE,
            .pull_down_en = GPIO_PULLDOWN_DISABLE,
            .intr_type = GPIO_INTR_ANYEDGE,
        };
        gpio_config(&io_conf);
        ESP_LOGI(TAG, "Tamper cabinet on GPIO %d", CONFIG_ALARM_TAMPER_CABINET_GPIO);
    }

    if (CONFIG_ALARM_TAMPER_WALL_GPIO >= 0) {
        gpio_config_t io_conf = {
            .pin_bit_mask = (1ULL << (uint32_t)CONFIG_ALARM_TAMPER_WALL_GPIO),
            .mode = GPIO_MODE_INPUT,
            .pull_up_en = GPIO_PULLUP_ENABLE,
            .pull_down_en = GPIO_PULLDOWN_DISABLE,
            .intr_type = GPIO_INTR_ANYEDGE,
        };
        gpio_config(&io_conf);
        ESP_LOGI(TAG, "Tamper wall on GPIO %d", CONFIG_ALARM_TAMPER_WALL_GPIO);
    }

    s_tamper_initialized = true;

    /* Leer estado inicial */
    if (CONFIG_ALARM_TAMPER_CABINET_GPIO >= 0) {
        int level = gpio_get_level(CONFIG_ALARM_TAMPER_CABINET_GPIO);
        if (level == 0) {  // NC contact: 0 = abierto (tamper)
            s_tamper_event = TAMPER_CABINET;
            ESP_LOGW(TAG, "Tamper cabinet triggered at boot");
        }
    }

    return ESP_OK;
}

esp_err_t tamper_switch_deinit(void)
{
    s_tamper_initialized = false;
    s_tamper_event = TAMPER_NONE;
    return ESP_OK;
}

bool tamper_switch_is_triggered(void)
{
    if (!s_tamper_initialized) return false;

    /* Re-leer pines en tiempo real */
    if (CONFIG_ALARM_TAMPER_CABINET_GPIO >= 0) {
        int level = gpio_get_level(CONFIG_ALARM_TAMPER_CABINET_GPIO);
        if (level == 0) {
            s_tamper_event = TAMPER_CABINET;
            return true;
        }
    }
    if (CONFIG_ALARM_TAMPER_WALL_GPIO >= 0) {
        int level = gpio_get_level(CONFIG_ALARM_TAMPER_WALL_GPIO);
        if (level == 0) {
            s_tamper_event = TAMPER_WALL;
            return true;
        }
    }

    s_tamper_event = TAMPER_NONE;
    return false;
}

tamper_event_t tamper_switch_get_event(void)
{
    return s_tamper_event;
}

/* ============================================================================
 * Hardware Watchdog externo
 * ============================================================================ */

static bool s_hw_watchdog_initialized = false;

esp_err_t hw_watchdog_init(void)
{
#if !CONFIG_ALARM_USE_HW_WATCHDOG
    return ESP_OK;
#endif

    ESP_LOGI(TAG, "Initializing external hardware watchdog");

    if (CONFIG_ALARM_HW_WATCHDOG_WDI_GPIO >= 0) {
        gpio_config_t io_conf = {
            .pin_bit_mask = (1ULL << CONFIG_ALARM_HW_WATCHDOG_WDI_GPIO),
            .mode = GPIO_MODE_OUTPUT,
            .pull_up_en = GPIO_PULLUP_DISABLE,
            .pull_down_en = GPIO_PULLDOWN_DISABLE,
            .intr_type = GPIO_INTR_DISABLE,
        };
        gpio_config(&io_conf);
        gpio_set_level(CONFIG_ALARM_HW_WATCHDOG_WDI_GPIO, 0);
        ESP_LOGI(TAG, "HW Watchdog WDI on GPIO %d", CONFIG_ALARM_HW_WATCHDOG_WDI_GPIO);
    }

    if (CONFIG_ALARM_HW_WATCHDOG_RESET_GPIO >= 0) {
        gpio_config_t io_conf = {
            .pin_bit_mask = (1ULL << CONFIG_ALARM_HW_WATCHDOG_RESET_GPIO),
            .mode = GPIO_MODE_INPUT,
            .pull_up_en = GPIO_PULLUP_ENABLE,
            .pull_down_en = GPIO_PULLDOWN_DISABLE,
            .intr_type = GPIO_INTR_DISABLE,
        };
        gpio_config(&io_conf);
        ESP_LOGI(TAG, "HW Watchdog Reset on GPIO %d", CONFIG_ALARM_HW_WATCHDOG_RESET_GPIO);
    }

    s_hw_watchdog_initialized = true;
    return ESP_OK;
}

esp_err_t hw_watchdog_deinit(void)
{
    s_hw_watchdog_initialized = false;
    return ESP_OK;
}

/* "Pat the dog" - toggle WDI para evitar reinicio */
void hw_watchdog_feed(void)
{
#if !CONFIG_ALARM_USE_HW_WATCHDOG
    return;
#endif

    if (!s_hw_watchdog_initialized) return;

    if (CONFIG_ALARM_HW_WATCHDOG_WDI_GPIO >= 0) {
        static bool wdi_state = false;
        wdi_state = !wdi_state;
        gpio_set_level(CONFIG_ALARM_HW_WATCHDOG_WDI_GPIO, wdi_state ? 1 : 0);
    }
}

/* ============================================================================
 * Celular 4G LTE / GSM
 * ============================================================================ */

#define CELLULAR_UART_NUM     UART_NUM_1
#define CELLULAR_BAUDRATE     115200
#define CELLULAR_BUF_SIZE     256

static cellular_state_t s_cellular_state = CELLULAR_STATE_OFF;
static bool s_cellular_initialized = false;

esp_err_t cellular_init(void)
{
#if !CONFIG_ALARM_USE_CELLULAR
    return ESP_OK;
#endif

    ESP_LOGI(TAG, "Initializing cellular 4G LTE / GSM");

    uart_config_t uart_config = {
        .baud_rate = CELLULAR_BAUDRATE,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
#if CONFIG_IDF_TARGET_ESP32C3 || CONFIG_IDF_TARGET_ESP32C6
        .source_clk = UART_SCLK_DEFAULT,
#else
        .source_clk = UART_SCLK_APB,
#endif
    };

    esp_err_t ret = uart_param_config(CELLULAR_UART_NUM, &uart_config);
    if (ret != ESP_OK) return ret;

    ret = uart_set_pin(CELLULAR_UART_NUM,
                       CONFIG_ALARM_CELLULAR_UART_TX_GPIO,
                       CONFIG_ALARM_CELLULAR_UART_RX_GPIO,
                       UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    if (ret != ESP_OK) return ret;

    ret = uart_driver_install(CELLULAR_UART_NUM, CELLULAR_BUF_SIZE * 2, 0, 0, NULL, 0);
    if (ret != ESP_OK) return ret;

    /* Encender módulo */
    if (CONFIG_ALARM_CELLULAR_PWR_KEY_GPIO >= 0) {
        gpio_config_t io_conf = {
            .pin_bit_mask = (1ULL << CONFIG_ALARM_CELLULAR_PWR_KEY_GPIO),
            .mode = GPIO_MODE_OUTPUT,
            .pull_up_en = GPIO_PULLUP_DISABLE,
            .pull_down_en = GPIO_PULLDOWN_DISABLE,
            .intr_type = GPIO_INTR_DISABLE,
        };
        gpio_config(&io_conf);
        gpio_set_level(CONFIG_ALARM_CELLULAR_PWR_KEY_GPIO, 1);
        vTaskDelay(pdMS_TO_TICKS(1000));
        gpio_set_level(CONFIG_ALARM_CELLULAR_PWR_KEY_GPIO, 0);
    }

    /* Reset si se configura */
    if (CONFIG_ALARM_CELLULAR_RESET_GPIO >= 0) {
        gpio_config_t io_conf = {
            .pin_bit_mask = (1ULL << CONFIG_ALARM_CELLULAR_RESET_GPIO),
            .mode = GPIO_MODE_OUTPUT,
            .pull_up_en = GPIO_PULLUP_DISABLE,
            .pull_down_en = GPIO_PULLDOWN_DISABLE,
            .intr_type = GPIO_INTR_DISABLE,
        };
        gpio_config(&io_conf);
        gpio_set_level(CONFIG_ALARM_CELLULAR_RESET_GPIO, 1);
        vTaskDelay(pdMS_TO_TICKS(500));
        gpio_set_level(CONFIG_ALARM_CELLULAR_RESET_GPIO, 0);
    }

    s_cellular_state = CELLULAR_STATE_INIT;
    s_cellular_initialized = true;

    ESP_LOGI(TAG, "Cellular module initialized");
    return ESP_OK;
}

esp_err_t cellular_deinit(void)
{
    if (s_cellular_initialized) {
        uart_driver_delete(CELLULAR_UART_NUM);
        s_cellular_initialized = false;
    }
    s_cellular_state = CELLULAR_STATE_OFF;
    return ESP_OK;
}

cellular_state_t cellular_get_state(void)
{
    return s_cellular_state;
}

esp_err_t cellular_send_sms(const char *phone_number, const char *message)
{
#if !CONFIG_ALARM_USE_CELLULAR
    return ESP_ERR_INVALID_STATE;
#endif

    if (!s_cellular_initialized || !phone_number || !message) {
        return ESP_ERR_INVALID_STATE;
    }

    ESP_LOGI(TAG, "Sending SMS to %s: %s", phone_number, message);

    /* Comando AT para enviar SMS */
    char cmd[128];
    int len = snprintf(cmd, sizeof(cmd), "AT+CMGS=\"%s\"\r\n", phone_number);
    uart_write_bytes(CELLULAR_UART_NUM, cmd, len);
    vTaskDelay(pdMS_TO_TICKS(500));

    len = snprintf(cmd, sizeof(cmd), "%s%c", message, 0x1A);  // Ctrl+Z para terminar
    uart_write_bytes(CELLULAR_UART_NUM, cmd, len);
    vTaskDelay(pdMS_TO_TICKS(5000));

    s_cellular_state = CELLULAR_STATE_READY;
    return ESP_OK;
}

esp_err_t cellular_call_alert(const char *phone_number)
{
#if !CONFIG_ALARM_USE_CELLULAR
    return ESP_ERR_INVALID_STATE;
#endif

    if (!s_cellular_initialized || !phone_number) {
        return ESP_ERR_INVALID_STATE;
    }

    ESP_LOGI(TAG, "Calling alert to %s", phone_number);

    char cmd[64];
    int len = snprintf(cmd, sizeof(cmd), "ATD%s;\r\n", phone_number);
    uart_write_bytes(CELLULAR_UART_NUM, cmd, len);
    vTaskDelay(pdMS_TO_TICKS(30000));  // Llamada de 30 segundos

    /* Colgar */
    const char *hangup = "ATH\r\n";
    uart_write_bytes(CELLULAR_UART_NUM, hangup, strlen(hangup));

    s_cellular_state = CELLULAR_STATE_READY;
    return ESP_OK;
}

esp_err_t cellular_process_incoming(void)
{
#if !CONFIG_ALARM_USE_CELLULAR
    return ESP_ERR_INVALID_STATE;
#endif

    if (!s_cellular_initialized) return ESP_ERR_INVALID_STATE;

    uint8_t buf[CELLULAR_BUF_SIZE] = {0};
    int len = uart_read_bytes(CELLULAR_UART_NUM, buf, CELLULAR_BUF_SIZE - 1,
                              pdMS_TO_TICKS(100));
    if (len <= 0) return ESP_OK;

    buf[len] = '\0';
    ESP_LOGD(TAG, "Cellular incoming: %s", buf);

    /* Procesar comandos SMS simples: ARM, DISARM */
    char *str = (char *)buf;
    if (strstr(str, "ARM")) {
        /* Llamar a alarm_arm - se haría mediante evento a core 1 */
        ESP_LOGI(TAG, "Received ARM command via SMS");
    } else if (strstr(str, "DISARM")) {
        ESP_LOGI(TAG, "Received DISARM command via SMS");
    }

    return ESP_OK;
}

/* ============================================================================
 * RTC con batería de botón (DS3231 por I2C)
 * ============================================================================ */

#define DS3231_I2C_ADDR     0x68
#define DS3231_I2C_PORT     I2C_NUM_0

// DS3231 registers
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

static bool s_rtc_battery_initialized = false;

static uint8_t bcd_to_dec(uint8_t val)
{
    return (val / 16 * 10) + (val % 16);
}

static uint8_t dec_to_bcd(uint8_t val)
{
    return (val / 10 * 16) + (val % 10);
}

esp_err_t rtc_battery_backup_init(void)
{
#if !CONFIG_ALARM_USE_RTC_BATTERY_BACKUP
    return ESP_OK;
#endif

    ESP_LOGI(TAG, "Initializing RTC battery backup (DS3231)");

    uint8_t sda = CONFIG_ALARM_RTC_BATTERY_SDA_GPIO >= 0 ?
                  CONFIG_ALARM_RTC_BATTERY_SDA_GPIO : 21;
    uint8_t scl = CONFIG_ALARM_RTC_BATTERY_SCL_GPIO >= 0 ?
                  CONFIG_ALARM_RTC_BATTERY_SCL_GPIO : 22;

    i2c_config_t i2c_conf = {
        .mode = I2C_MODE_MASTER,
        .sda_io_num = sda,
        .scl_io_num = scl,
        .sda_pullup_en = GPIO_PULLUP_ENABLE,
        .scl_pullup_en = GPIO_PULLUP_ENABLE,
        .master.clk_speed = 100000,
    };

    esp_err_t ret = i2c_param_config(DS3231_I2C_PORT, &i2c_conf);
    if (ret != ESP_OK) return ret;
    ret = i2c_driver_install(DS3231_I2C_PORT, I2C_MODE_MASTER, 0, 0, 0);
    if (ret != ESP_OK) return ret;

    s_rtc_battery_initialized = true;
    ESP_LOGI(TAG, "RTC DS3231 initialized (SDA=%d, SCL=%d)", sda, scl);
    return ESP_OK;
}

esp_err_t rtc_battery_backup_deinit(void)
{
    if (s_rtc_battery_initialized) {
        i2c_driver_delete(DS3231_I2C_PORT);
        s_rtc_battery_initialized = false;
    }
    return ESP_OK;
}

esp_err_t rtc_battery_backup_get_time(uint32_t *unix_time)
{
    if (!unix_time || !s_rtc_battery_initialized) return ESP_ERR_INVALID_STATE;

    /* Leer registros DS3231: segundos, minutos, horas, día, fecha, mes, año */
    uint8_t reg = 0x00;
    uint8_t data[7];

    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (DS3231_I2C_ADDR << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write_byte(cmd, reg, true);
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (DS3231_I2C_ADDR << 1) | I2C_MASTER_READ, true);
    i2c_master_read(cmd, data, 7, I2C_MASTER_LAST_NACK);
    i2c_master_stop(cmd);

    esp_err_t ret = i2c_master_cmd_begin(DS3231_I2C_PORT, cmd, pdMS_TO_TICKS(100));
    i2c_cmd_link_delete(cmd);
    if (ret != ESP_OK) return ret;

    uint8_t sec  = bcd_to_dec(data[0] & 0x7F);
    uint8_t min  = bcd_to_dec(data[1] & 0x7F);
    uint8_t hour = bcd_to_dec(data[2] & 0x3F);
    uint8_t day  = bcd_to_dec(data[4] & 0x3F);
    uint8_t mon  = bcd_to_dec(data[5] & 0x1F);
    uint8_t year = bcd_to_dec(data[6]);

    /* Cálculo simple de unix time (aproximado, sin zonas horarias) */
    /* Esto es un cálculo básico; para producción usar mktime con struct tm */
    struct tm tm = {0};
    tm.tm_sec = sec;
    tm.tm_min = min;
    tm.tm_hour = hour;
    tm.tm_mday = day;
    tm.tm_mon = mon - 1;
    tm.tm_year = 2000 + year - 1900;

    time_t t = mktime(&tm);
    *unix_time = (uint32_t)t;

    return ESP_OK;
}

esp_err_t rtc_battery_backup_set_time(uint32_t unix_time)
{
    if (!s_rtc_battery_initialized) return ESP_ERR_INVALID_STATE;

    struct tm *tm = localtime((const time_t *)&unix_time);
    if (!tm) return ESP_ERR_INVALID_ARG;

    uint8_t data[8];
    data[0] = DS3231_REG_CONTROL;  // registro de control
    data[1] = 0x00;

    /* Escribir tiempo en registros 0x00-0x06 */
    uint8_t write_buf[8];
    write_buf[0] = 0x00;  // registro inicial segundos
    write_buf[1] = dec_to_bcd(tm->tm_sec);
    write_buf[2] = dec_to_bcd(tm->tm_min);
    write_buf[3] = dec_to_bcd(tm->tm_hour);
    write_buf[4] = dec_to_bcd(tm->tm_wday + 1);  // domingo=1
    write_buf[5] = dec_to_bcd(tm->tm_mday);
    write_buf[6] = dec_to_bcd(tm->tm_mon + 1);
    write_buf[7] = dec_to_bcd(tm->tm_year - 100);  // año 2-dígitos

    i2c_cmd_handle_t cmd = i2c_cmd_link_create();
    i2c_master_start(cmd);
    i2c_master_write_byte(cmd, (DS3231_I2C_ADDR << 1) | I2C_MASTER_WRITE, true);
    i2c_master_write(cmd, write_buf, 8, true);
    i2c_master_stop(cmd);

    esp_err_t ret = i2c_master_cmd_begin(DS3231_I2C_PORT, cmd, pdMS_TO_TICKS(100));
    i2c_cmd_link_delete(cmd);

    if (ret == ESP_OK) {
        ESP_LOGI(TAG, "RTC DS3231 time set from system");
    }
    return ret;
}

/* ============================================================================
 * Persistencia de estado de alarma en NVS
 * ============================================================================ */

#define ALARM_STATE_NVS_NS   "alarm_state"
#define ALARM_STATE_NVS_KEY  "state"

static bool s_state_persistence_enabled = CONFIG_ALARM_USE_STATE_PERSISTENCE;

esp_err_t alarm_state_persist_save(void)
{
#if !CONFIG_ALARM_USE_STATE_PERSISTENCE
    return ESP_OK;
#endif

    if (!s_state_persistence_enabled) return ESP_OK;

    ESP_LOGD(TAG, "Saving alarm state to NVS");

    nvs_handle_t handle;
    esp_err_t ret = nvs_open(ALARM_STATE_NVS_NS, NVS_READWRITE, &handle);
    if (ret != ESP_OK) return ret;

    /* Nota: el estado completo se guarda desde alarm_state_machine.c
       Aquí solo marcamos que hay estado válido */
    uint8_t magic = 0xA5;
    ret = nvs_set_u8(handle, "valid", magic);
    if (ret == ESP_OK) ret = nvs_commit(handle);

    nvs_close(handle);
    return ret;
}

esp_err_t alarm_state_persist_load(void)
{
#if !CONFIG_ALARM_USE_STATE_PERSISTENCE
    return ESP_ERR_NOT_SUPPORTED;
#endif

    if (!s_state_persistence_enabled) return ESP_ERR_NOT_SUPPORTED;

    ESP_LOGD(TAG, "Loading alarm state from NVS");

    nvs_handle_t handle;
    esp_err_t ret = nvs_open(ALARM_STATE_NVS_NS, NVS_READONLY, &handle);
    if (ret != ESP_OK) return ret;

    uint8_t magic = 0;
    size_t len = sizeof(magic);
    ret = nvs_get_u8(handle, "valid", &magic);
    nvs_close(handle);

    if (ret == ESP_OK && magic == 0xA5) {
        ESP_LOGI(TAG, "Valid alarm state found in NVS");
        return ESP_OK;
    }

    ESP_LOGW(TAG, "No valid alarm state in NVS");
    return ESP_ERR_NOT_FOUND;
}

bool alarm_state_persist_is_valid(void)
{
    return s_state_persistence_enabled;
}
