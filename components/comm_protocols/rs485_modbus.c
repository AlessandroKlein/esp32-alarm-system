/*
 * ESP32 Alarm System - RS-485 Modbus RTU Driver
 * Modbus RTU slave + custom protocol for keypads/displays
 */

#include "rs485_modbus.h"
#include "alarm_types.h"
#include "zone_manager.h"
#include "log_buffer.h"
#include "esp_log.h"
#include "driver/uart.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "config_master.h"
#include "rtc_abstraction.h"
#include "esp_task_wdt.h"
#include "../power_monitor/siren_control.h"
#include <string.h>
#include <stdint.h>

static const char *TAG = "rs485";

// Forward declarations
static void rs485_task(void *pvParameters);
static void process_modbus_frame(const uint8_t *frame, uint16_t len);
static void handle_read_registers(const uint8_t *frame, uint16_t len);
static void handle_write_single_register(const uint8_t *frame, uint16_t len);
static void handle_write_multiple_registers(const uint8_t *frame, uint16_t len);
static void handle_read_device_id(const uint8_t *frame, uint16_t len);
static void send_exception_response(uint8_t addr, uint8_t function, uint8_t exception_code);
static void send_rs485_response(const uint8_t *data, uint16_t len);
static void process_control_register(uint16_t value);

extern QueueHandle_t g_alarm_event_queue;

#define RS485_UART_NUM        CONFIG_ALARM_RS485_UART_NUM
#define RS485_TX_GPIO         CONFIG_ALARM_RS485_TX_GPIO
#define RS485_RX_GPIO         CONFIG_ALARM_RS485_RX_GPIO
#define RS485_DE_RE_GPIO      CONFIG_ALARM_RS485_DE_RE_GPIO
#define RS485_BAUDRATE        CONFIG_ALARM_RS485_BAUDRATE
#define RS485_MODBUS_ADDR     CONFIG_ALARM_RS485_MODBUS_ADDR

#define RS485_BUF_SIZE        256
#define RS485_TIMEOUT_MS      100

// Modbus registers for alarm system
#define MB_REG_DEVICE_ID          0x0000  // Device type/version
#define MB_REG_ALARM_STATE        0x0001  // Current alarm state
#define MB_REG_ZONE_BASE          0x0100  // Zone states (1 per register)
#define MB_REG_ZONE_CONFIG_BASE   0x0200  // Zone configs (multiple registers per zone)
#define MB_REG_EVENT_COUNTER      0x0010  // Event counter
#define MB_REG_CONTROL            0x0020  // Control register
#define MB_REG_TIME               0x0030  // Unix timestamp (2 registers)

// Control register bits
#define MB_CTRL_ARM_AWAY      (1 << 0)
#define MB_CTRL_ARM_STAY      (1 << 1)
#define MB_CTRL_DISARM        (1 << 2)
#define MB_CTRL_BEEP          (1 << 3)
#define MB_CTRL_SIREN_TEST    (1 << 4)
#define MB_CTRL_RESET         (1 << 15)

static QueueHandle_t s_rs485_rx_queue = NULL;
static TaskHandle_t s_rs485_task = NULL;
static uint16_t s_mb_registers[512] = {0};
static bool s_initialized = false;

// Modbus RTU CRC16
static uint16_t modbus_crc16(const uint8_t *data, uint16_t len)
{
    uint16_t crc = 0xFFFF;
    for (uint16_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (int j = 0; j < 8; j++) {
            crc = (crc & 1) ? (crc >> 1) ^ 0xA001 : crc >> 1;
        }
    }
    return crc;
}

esp_err_t rs485_modbus_init(void)
{
    const char *transceiver = "desconocido";
#if CONFIG_ALARM_USE_RS485_SIT3088E
    transceiver = "SIT3088E";
#elif CONFIG_ALARM_USE_RS485_MAX3485
    transceiver = "MAX3485";
#elif CONFIG_ALARM_USE_RS485_SN65HVD75
    transceiver = "SN65HVD75";
#elif CONFIG_ALARM_USE_RS485_ADM2483BRWZ
    transceiver = "ADM2483BRWZ";
#elif CONFIG_ALARM_USE_RS485_TD501D485H
    transceiver = "TD501D485H";
#endif
    ESP_LOGI(TAG, "Initializing RS-485 Modbus RTU (transceiver: %s)", transceiver);

    // Configure UART
    uart_config_t uart_config = {
        .baud_rate = RS485_BAUDRATE,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_EVEN,  // Modbus RTU uses even parity
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
#if CONFIG_IDF_TARGET_ESP32C3 || CONFIG_IDF_TARGET_ESP32C6
        .source_clk = UART_SCLK_DEFAULT,
#else
        .source_clk = UART_SCLK_APB,
#endif
    };
    
    esp_err_t ret = uart_param_config(RS485_UART_NUM, &uart_config);
    if (ret != ESP_OK) return ret;

    ret = uart_set_pin(RS485_UART_NUM, RS485_TX_GPIO, RS485_RX_GPIO, 
                       UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    if (ret != ESP_OK) return ret;

    // Configure DE/RE GPIO
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << RS485_DE_RE_GPIO),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&io_conf);
    gpio_set_level(RS485_DE_RE_GPIO, 0); // Receive mode by default

    ret = uart_driver_install(RS485_UART_NUM, RS485_BUF_SIZE * 2, 0, 0, NULL, 0);
    if (ret != ESP_OK) return ret;

    // Initialize Modbus registers
    s_mb_registers[MB_REG_DEVICE_ID] = 0x0101; // Device type 1, version 1
    s_mb_registers[MB_REG_ALARM_STATE] = STATE_DISARMED;
    s_mb_registers[MB_REG_EVENT_COUNTER] = 0;
    
    uint32_t now = rtc_get_unix_time();
    s_mb_registers[MB_REG_TIME] = now & 0xFFFF;
    s_mb_registers[MB_REG_TIME + 1] = (now >> 16) & 0xFFFF;

    // Create RX queue
    s_rs485_rx_queue = xQueueCreate(16, RS485_BUF_SIZE);
    if (!s_rs485_rx_queue) return ESP_FAIL;

    // Create task
    xTaskCreatePinnedToCore(rs485_task, "rs485", 4096, NULL, 
                           configMAX_PRIORITIES - 3, &s_rs485_task, 1);

    s_initialized = true;
    ESP_LOGI(TAG, "RS-485 Modbus RTU initialized at %d baud, address %d", 
             RS485_BAUDRATE, RS485_MODBUS_ADDR);
    return ESP_OK;
}

void rs485_modbus_poll(void)
{
    // Handled by task
}

static void rs485_task(void *pvParameters)
{
    ESP_LOGI(TAG, "RS-485 task started");
    
    uint8_t rx_buffer[RS485_BUF_SIZE];
    uint16_t rx_len = 0;
    TickType_t last_byte_time = 0;
    TickType_t last_time_update = 0;
    
    while (1) {
        // Update registers periodically
        TickType_t now = xTaskGetTickCount();
        if (now - last_time_update >= pdMS_TO_TICKS(1000)) {
            s_mb_registers[MB_REG_ALARM_STATE] = alarm_get_state();
            s_mb_registers[MB_REG_EVENT_COUNTER] = log_buffer_get_event_counter() & 0xFFFF;
            
            uint32_t timestamp = rtc_get_unix_time();
            s_mb_registers[MB_REG_TIME] = timestamp & 0xFFFF;
            s_mb_registers[MB_REG_TIME + 1] = (timestamp >> 16) & 0xFFFF;
            
            // Update zone states
            for (int i = 1; i <= CONFIG_ALARM_MAX_ZONES; i++) {
                zone_config_t config;
                if (zone_manager_get_config(i, &config) == ESP_OK && config.enabled) {
                    s_mb_registers[MB_REG_ZONE_BASE + i - 1] = zone_manager_get_state(i);
                } else {
                    s_mb_registers[MB_REG_ZONE_BASE + i - 1] = ZONE_STATE_UNKNOWN;
                }
            }
            
            last_time_update = now;
        }

        // Read from UART
        int len = uart_read_bytes(RS485_UART_NUM, rx_buffer + rx_len, 
                                  RS485_BUF_SIZE - rx_len, pdMS_TO_TICKS(10));
        
        if (len > 0) {
            rx_len += len;
            last_byte_time = now;
        }

        // Check for frame timeout (3.5 character times at current baudrate)
        // At 9600 baud: 3.5 chars = ~3.6ms, use 5ms safety margin
        if (rx_len > 0 && now - last_byte_time >= pdMS_TO_TICKS(5)) {
            // Process complete frame
            if (rx_len >= 4) { // Min Modbus frame: addr + func + data + crc
                process_modbus_frame(rx_buffer, rx_len);
            }
            rx_len = 0;
        }

        esp_task_wdt_reset();
    }
}

static void process_modbus_frame(const uint8_t *frame, uint16_t len)
{
    // Check address
    if (frame[0] != RS485_MODBUS_ADDR && frame[0] != 0x00) {
        return; // Not for us
    }

    // Verify CRC
    if (len < 4) return;
    uint16_t crc_received = frame[len - 2] | (frame[len - 1] << 8);
    uint16_t crc_calc = modbus_crc16(frame, len - 2);
    if (crc_received != crc_calc) {
        ESP_LOGW(TAG, "Modbus CRC error");
        return;
    }

    uint8_t function = frame[1];
    
    switch (function) {
        case 0x03: // Read Holding Registers
            handle_read_registers(frame, len);
            break;
        case 0x06: // Write Single Register
            handle_write_single_register(frame, len);
            break;
        case 0x10: // Write Multiple Registers
            handle_write_multiple_registers(frame, len);
            break;
        case 0x2B: // Read Device Identification
            handle_read_device_id(frame, len);
            break;
        default:
            send_exception_response(frame[0], function, 0x01); // Illegal function
            break;
    }
}

static void handle_read_registers(const uint8_t *frame, uint16_t len)
{
    if (len != 8) return; // addr + func + start_hi + start_lo + count_hi + count_lo + crc
    
    uint16_t start_addr = (frame[2] << 8) | frame[3];
    uint16_t count = (frame[4] << 8) | frame[5];
    
    if (count == 0 || count > 125) {
        send_exception_response(frame[0], 0x03, 0x03); // Illegal data value
        return;
    }
    
    if (start_addr + count > 512) {
        send_exception_response(frame[0], 0x03, 0x02); // Illegal data address
        return;
    }
    
    // Build response
    uint8_t response[256];
    response[0] = frame[0];
    response[1] = 0x03;
    response[2] = count * 2; // Byte count
    
    for (uint16_t i = 0; i < count; i++) {
        uint16_t reg_val = s_mb_registers[start_addr + i];
        response[3 + i * 2] = (reg_val >> 8) & 0xFF;
        response[3 + i * 2 + 1] = reg_val & 0xFF;
    }
    
    uint16_t crc = modbus_crc16(response, 3 + count * 2);
    response[3 + count * 2] = crc & 0xFF;
    response[3 + count * 2 + 1] = (crc >> 8) & 0xFF;
    
    send_rs485_response(response, 3 + count * 2 + 2);
}

static void handle_write_single_register(const uint8_t *frame, uint16_t len)
{
    if (len != 8) return;
    
    uint16_t addr = (frame[2] << 8) | frame[3];
    uint16_t value = (frame[4] << 8) | frame[5];
    
    if (addr >= 512) {
        send_exception_response(frame[0], 0x06, 0x02);
        return;
    }
    
    // Handle special control registers
    if (addr == MB_REG_CONTROL) {
        process_control_register(value);
    } else {
        s_mb_registers[addr] = value;
    }
    
    // Echo back as response
    send_rs485_response((uint8_t*)frame, 8);
}

static void handle_write_multiple_registers(const uint8_t *frame, uint16_t len)
{
    if (len < 9) return;
    
    uint16_t addr = (frame[2] << 8) | frame[3];
    uint16_t count = (frame[4] << 8) | frame[5];
    uint8_t byte_count = frame[6];
    
    if (byte_count != count * 2 || len != 9 + byte_count) {
        send_exception_response(frame[0], 0x10, 0x03);
        return;
    }
    
    if (addr + count > 512) {
        send_exception_response(frame[0], 0x10, 0x02);
        return;
    }
    
    for (uint16_t i = 0; i < count; i++) {
        uint16_t value = (frame[7 + i * 2] << 8) | frame[7 + i * 2 + 1];
        
        if (addr + i == MB_REG_CONTROL) {
            process_control_register(value);
        } else {
            s_mb_registers[addr + i] = value;
        }
    }
    
    // Build response
    uint8_t response[8];
    response[0] = frame[0];
    response[1] = 0x10;
    response[2] = (addr >> 8) & 0xFF;
    response[3] = addr & 0xFF;
    response[4] = (count >> 8) & 0xFF;
    response[5] = count & 0xFF;
    
    uint16_t crc = modbus_crc16(response, 6);
    response[6] = crc & 0xFF;
    response[7] = (crc >> 8) & 0xFF;
    
    send_rs485_response(response, 8);
}

static void handle_read_device_id(const uint8_t *frame, uint16_t len)
{
    // Simplified device identification
    uint8_t response[64];
    response[0] = frame[0];
    response[1] = 0x2B;
    response[2] = 0x0E; // MEI type
    response[3] = 0x01; // Read device ID
    response[4] = 0x01; // Conformity level
    response[5] = 0x00; // More follows = 0
    response[6] = 0x00; // Next object ID = 0
    response[7] = 0x03; // Number of objects
    
    // Object 0: Vendor Name
    response[8] = 0x00; // Object ID
    response[9] = 0x0B; // Length
    memcpy(response + 10, "Fortis Alarm", 12);
    
    // Object 1: Product Code
    response[22] = 0x01;
    response[23] = 0x08;
    memcpy(response + 24, "FA-ESP32", 8);
    
    // Object 2: Version
    response[32] = 0x02;
    response[33] = 0x05;
    memcpy(response + 34, "1.0.0", 5);
    
    uint16_t crc = modbus_crc16(response, 39);
    response[39] = crc & 0xFF;
    response[40] = (crc >> 8) & 0xFF;
    
    send_rs485_response(response, 41);
}

static void process_control_register(uint16_t value)
{
    if (value & MB_CTRL_ARM_AWAY) {
        alarm_arm(ARM_MODE_AWAY, false);
    }
    if (value & MB_CTRL_ARM_STAY) {
        alarm_arm(ARM_MODE_STAY, false);
    }
    if (value & MB_CTRL_DISARM) {
        // Disarm would need user/PIN - simplified for Modbus
        alarm_event_t event = {.type = EVENT_DISARM, .zone_id = 0};
        xQueueSend(g_alarm_event_queue, &event, 0);
    }
    if (value & MB_CTRL_BEEP) {
        // Beep keypad
    }
    if (value & MB_CTRL_SIREN_TEST) {
        siren_control_start(SIREN_PATTERN_PULSED);
        vTaskDelay(pdMS_TO_TICKS(2000));
        siren_control_stop();
    }
    if (value & MB_CTRL_RESET) {
        esp_restart();
    }
    
    // Clear control register after processing
    s_mb_registers[MB_REG_CONTROL] = 0;
}

static void send_exception_response(uint8_t addr, uint8_t function, uint8_t exception_code)
{
    uint8_t response[5];
    response[0] = addr;
    response[1] = function | 0x80; // Exception response
    response[2] = exception_code;
    
    uint16_t crc = modbus_crc16(response, 3);
    response[3] = crc & 0xFF;
    response[4] = (crc >> 8) & 0xFF;
    
    send_rs485_response(response, 5);
}

static void send_rs485_response(const uint8_t *data, uint16_t len)
{
    // Set DE/RE high (transmit mode)
    gpio_set_level(RS485_DE_RE_GPIO, 1);
    vTaskDelay(pdMS_TO_TICKS(1)); // Small delay for driver enable
    
    uart_write_bytes(RS485_UART_NUM, (const char*)data, len);
    uart_wait_tx_done(RS485_UART_NUM, pdMS_TO_TICKS(100));
    
    // Set DE/RE low (receive mode)
    gpio_set_level(RS485_DE_RE_GPIO, 0);
}

// Custom protocol for keypads with display (framed packets with CRC16)
esp_err_t rs485_send_custom_frame(uint8_t dest_addr, uint8_t cmd, const uint8_t *data, uint8_t data_len)
{
    if (data_len > 240) return ESP_ERR_INVALID_ARG; // Max frame size
    
    uint8_t frame[256];
    frame[0] = 0xAA;           // Start byte
    frame[1] = dest_addr;      // Destination address
    frame[2] = 0x01;           // Source address (this device)
    frame[3] = cmd;            // Command
    frame[4] = data_len;       // Data length
    
    if (data && data_len > 0) {
        memcpy(frame + 5, data, data_len);
    }
    
    uint16_t crc = modbus_crc16(frame, 5 + data_len);
    frame[5 + data_len] = crc & 0xFF;
    frame[5 + data_len + 1] = (crc >> 8) & 0xFF;
    frame[5 + data_len + 2] = 0x55; // End byte
    
    send_rs485_response(frame, 5 + data_len + 3);
    return ESP_OK;
}

esp_err_t rs485_deinit(void)
{
    if (!s_initialized) return ESP_OK;
    
    if (s_rs485_task) vTaskDelete(s_rs485_task);
    uart_driver_delete(RS485_UART_NUM);
    
    if (s_rs485_rx_queue) vQueueDelete(s_rs485_rx_queue);
    
    s_initialized = false;
    return ESP_OK;
}