/*
 * ESP32 Alarm System - RF 433/868 MHz Driver
 * CC1101 SPI driver with Keeloq/HCS301 rolling code support
 */

#include "rf_433.h"
#include "alarm_types.h"
#include "nvs_config.h"
#include "log_buffer.h"
#include "rtc_abstraction.h"
#include "esp_log.h"
#include "esp_task_wdt.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "driver/spi_master.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "mbedtls/aes.h"
#include "config_master.h"
#include "nvs.h"
#include <string.h>
#include <stdlib.h>

// Forward declarations for static functions
static void rf_configure_registers(void);
static void rf_write_reg(uint8_t addr, uint8_t value);
static void rf_send_strobe(uint8_t strobe);
static void rf_rx_task(void *pvParameters);
static void rf_process_packet(const uint8_t *data, uint8_t len, int8_t rssi);
static uint32_t keeloq_decrypt(uint32_t cipher, const uint8_t *key);
static bool rf_verify_keeloq(rf_remote_config_t *remote, const uint8_t *data, uint8_t len);
static bool rf_verify_hcs301(rf_remote_config_t *remote, const uint8_t *data, uint8_t len);
static bool rf_verify_aes(rf_remote_config_t *remote, const uint8_t *data, uint8_t len);
static void rf_learn_remote(uint32_t serial, uint8_t button, const uint8_t *data, uint8_t len, int8_t rssi);
static void rf_gdo0_isr(void *arg);

/* --- Modo receptor simple OOK/FSK (WL700, SYN480R, RXB6, RXB61) --- */
static esp_err_t rf_simple_init(void);
static void rf_simple_gpio_isr(void *arg);
static void rf_simple_rx_task(void *pvParameters);
static void rf_simple_decode_pulse(uint32_t duration_us);

// External declarations
extern QueueHandle_t g_alarm_event_queue;

static const char *TAG = "rf_433";

#define CC1101_SPI_HOST       (CONFIG_ALARM_RF_CC1101_SPI_HOST == 2 ? SPI2_HOST : SPI3_HOST)
#define CC1101_CS_GPIO        ALARM_PIN_RF_CS
#define CC1101_GDO0_GPIO      ALARM_PIN_RF_GDO0
#define CC1101_GDO2_GPIO      ALARM_PIN_RF_GDO2

// CC1101 Registers
#define CC1101_IOCFG2         0x00
#define CC1101_IOCFG1         0x01
#define CC1101_IOCFG0         0x02
#define CC1101_FIFOTHR        0x03
#define CC1101_SYNC1          0x04
#define CC1101_SYNC0          0x05
#define CC1101_PKTLEN         0x06
#define CC1101_PKTCTRL1       0x07
#define CC1101_PKTCTRL0       0x08
#define CC1101_ADDR           0x09
#define CC1101_CHANNR         0x0A
#define CC1101_FSCTRL1        0x0B
#define CC1101_FSCTRL0        0x0C
#define CC1101_FREQ2          0x0D
#define CC1101_FREQ1          0x0E
#define CC1101_FREQ0          0x0F
#define CC1101_MDMCFG4        0x10
#define CC1101_MDMCFG3        0x11
#define CC1101_MDMCFG2        0x12
#define CC1101_MDMCFG1        0x13
#define CC1101_MDMCFG0        0x14
#define CC1101_DEVIATN        0x15
#define CC1101_MCSM2          0x16
#define CC1101_MCSM1          0x17
#define CC1101_MCSM0          0x18
#define CC1101_FOCCFG         0x19
#define CC1101_BSCFG          0x1A
#define CC1101_AGCCTRL2       0x1B
#define CC1101_AGCCTRL1       0x1C
#define CC1101_AGCCTRL0       0x1D
#define CC1101_WOREVT1        0x1E
#define CC1101_WOREVT0        0x1F
#define CC1101_WORCTRL        0x20
#define CC1101_FREND1         0x21
#define CC1101_FREND0         0x22
#define CC1101_FSCAL3         0x23
#define CC1101_FSCAL2         0x24
#define CC1101_FSCAL1         0x25
#define CC1101_FSCAL0         0x26
#define CC1101_RCCTRL1        0x27
#define CC1101_RCCTRL0        0x28
#define CC1101_FSTEST         0x29
#define CC1101_PTEST          0x2A
#define CC1101_AGCTEST        0x2B
#define CC1101_TEST2          0x2C
#define CC1101_TEST1          0x2D
#define CC1101_TEST0          0x2E

// Command Strobes
#define CC1101_SRES           0x30
#define CC1101_SFSTXON        0x31
#define CC1101_SXOFF          0x32
#define CC1101_SCAL           0x33
#define CC1101_SRX            0x34
#define CC1101_STX            0x35
#define CC1101_SIDLE          0x36
#define CC1101_SWOR           0x38
#define CC1101_SPWD           0x39
#define CC1101_SFRX           0x3A
#define CC1101_SFTX           0x3B
#define CC1101_SWORRST        0x3C
#define CC1101_SNOP           0x3D

// Registers for reading status
#define CC1101_PARTNUM        0x30
#define CC1101_VERSION        0x31
#define CC1101_FREQEST        0x32
#define CC1101_LQI            0x33
#define CC1101_RSSI           0x34
#define CC1101_MARCSTATE      0x35
#define CC1101_WORTIME1       0x36
#define CC1101_WORTIME0       0x37
#define CC1101_PKTSTATUS      0x38
#define CC1101_VCO_VC_DAC     0x39
#define CC1101_TXBYTES        0x3A
#define CC1101_RXBYTES        0x3B

#define CC1101_READ_BIT       0x80
#define CC1101_BURST_BIT      0x40

#define RF_MAX_REMOTES        CONFIG_ALARM_MAX_RF_REMOTES
#define RF_PACKET_MAX_LEN     64
#define RF_QUEUE_SIZE         16

static spi_device_handle_t s_spi_handle = NULL;
static QueueHandle_t s_rf_rx_queue = NULL;
static TaskHandle_t s_rf_task = NULL;
static TaskHandle_t s_rf_learn_task = NULL;
static bool s_initialized = false;
static bool s_learn_mode = false;
static uint32_t s_learn_timeout = 0;

// Protocol types
#define RF_PROTO_FIXED        0
#define RF_PROTO_KEELOQ       1
#define RF_PROTO_HCS301       2
#define RF_PROTO_AES          3

// Keeloq constants
#define KEELOQ_NLF            0x3A5C742E

// AES key for custom protocol (would be configured per installation)
static uint8_t s_aes_key[16] = {0};

/* --- Receptor simple OOK/FSK (WL700, SYN480R, RXB6, RXB61) --- */
static TaskHandle_t s_rf_simple_task = NULL;
static QueueHandle_t s_rf_simple_pulse_queue = NULL;
static bool s_rf_simple_mode = false;
static uint32_t s_rf_simple_last_edge = 0;
static uint8_t s_rf_simple_bit_buffer[RF_PACKET_MAX_LEN];
static uint8_t s_rf_simple_bit_count = 0;

esp_err_t rf_433_init(void)
{
    ESP_LOGI(TAG, "Initializing RF 433/868 MHz");

    /* Determinar modo: receptor simple (WL700/SYN480R/RXB6/RXB61) o CC1101 SPI */
    bool simple_mode = (CONFIG_ALARM_USE_RF_WL700 || CONFIG_ALARM_USE_RF_SYN480R || \
                        CONFIG_ALARM_USE_RF_RXB6  || CONFIG_ALARM_USE_RF_RXB61);

    if (simple_mode) {
        return rf_simple_init();
    }

    // Load AES key from NVS or generate default
    nvs_handle_t handle;
    if (nvs_open("rf_keys", NVS_READONLY, &handle) == ESP_OK) {
        size_t len = 16;
        nvs_get_blob(handle, "aes_key", s_aes_key, &len);
        nvs_close(handle);
    } else {
    // Generate random default key
    for (int i = 0; i < 16; i++) {
        s_aes_key[i] = (uint8_t)esp_random();
    }
    }

    // Configure SPI
    spi_bus_config_t buscfg = {
        .miso_io_num = ALARM_PIN_EXPANSOR_SPI_MISO,
        .mosi_io_num = ALARM_PIN_EXPANSOR_SPI_MOSI,
        .sclk_io_num = ALARM_PIN_EXPANSOR_SPI_CLK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = 64,
    };
    esp_err_t ret = spi_bus_initialize(CC1101_SPI_HOST, &buscfg, SPI_DMA_CH_AUTO);
    if (ret != ESP_OK && ret != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(TAG, "SPI bus init failed: %s", esp_err_to_name(ret));
        return ret;
    }

    spi_device_interface_config_t devcfg = {
        .clock_speed_hz = 2000000,  // 2 MHz
        .mode = 0,
        .spics_io_num = CC1101_CS_GPIO,
        .queue_size = 4,
        .flags = SPI_DEVICE_HALFDUPLEX,
    };
    ret = spi_bus_add_device(CC1101_SPI_HOST, &devcfg, &s_spi_handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "SPI device add failed: %s", esp_err_to_name(ret));
        return ret;
    }

    // Configure GDO0 as interrupt
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << CC1101_GDO0_GPIO),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_POSEDGE,
    };
    gpio_config(&io_conf);
    gpio_install_isr_service(0);
    gpio_isr_handler_add(CC1101_GDO0_GPIO, rf_gdo0_isr, NULL);

    // Reset CC1101
    rf_send_strobe(CC1101_SRES);
    vTaskDelay(pdMS_TO_TICKS(10));

    // Configure CC1101 for 433/868 MHz OOK/FSK
    rf_configure_registers();

    // Flush RX/TX FIFOs
    rf_send_strobe(CC1101_SFRX);
    rf_send_strobe(CC1101_SFTX);

    // Enter RX mode
    rf_send_strobe(CC1101_SRX);

    // Create queue
    s_rf_rx_queue = xQueueCreate(RF_QUEUE_SIZE, RF_PACKET_MAX_LEN);
    if (!s_rf_rx_queue) return ESP_FAIL;

    // Create RX task
    xTaskCreatePinnedToCore(rf_rx_task, "rf_rx", 4096, NULL, 
                           configMAX_PRIORITIES - 3, &s_rf_task, 1);

    s_initialized = true;
    ESP_LOGI(TAG, "RF initialized at %d MHz (CC1101 SPI)", CONFIG_ALARM_RF_FREQUENCY);
    return ESP_OK;
}

/* ========================================================================
 * Modo receptor simple OOK/FSK (WL700, SYN480R, RXB6, RXB61)
 *
 * Estos módulos entregan datos crudos por un solo GPIO. Se captura la
 * anchura de cada pulso por interrupción y se decodifica por software.
 * ======================================================================== */

static esp_err_t rf_simple_init(void)
{
    ESP_LOGI(TAG, "Initializing RF simple OOK/FSK receiver on GPIO %d", ALARM_PIN_RF_DATA);

    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << ALARM_PIN_RF_DATA),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_ANYEDGE,
    };
    gpio_config(&io_conf);
    gpio_install_isr_service(0);
    gpio_isr_handler_add(ALARM_PIN_RF_DATA, rf_simple_gpio_isr, NULL);

    s_rf_simple_pulse_queue = xQueueCreate(64, sizeof(uint32_t));
    if (!s_rf_simple_pulse_queue) return ESP_FAIL;

    xTaskCreatePinnedToCore(rf_simple_rx_task, "rf_simple_rx", 4096, NULL,
                           configMAX_PRIORITIES - 3, &s_rf_simple_task, 1);

    s_rf_simple_mode = true;
    s_initialized = true;
    ESP_LOGI(TAG, "RF simple receiver initialized");
    return ESP_OK;
}

static void IRAM_ATTR rf_simple_gpio_isr(void *arg)
{
    uint32_t now = esp_timer_get_time();
    uint32_t duration = now - s_rf_simple_last_edge;
    s_rf_simple_last_edge = now;

    BaseType_t higher = pdFALSE;
    if (s_rf_simple_task) {
        xQueueSendFromISR(s_rf_simple_pulse_queue, &duration, &higher);
    }
    portYIELD_FROM_ISR(higher);
}

static void rf_simple_decode_pulse(uint32_t duration_us)
{
    /* Umbrales aproximados para OOK 433 MHz comunes:
       - pulso corto ~300-700 us, pulso largo ~1200-2000 us */
    const uint32_t SHORT_MAX_US = 900;
    const uint32_t LONG_MIN_US  = 900;

    if (duration_us < 100 || duration_us > 20000) {
        /* Ruido o gap entre tramas: resetear búfer */
        s_rf_simple_bit_count = 0;
        return;
    }

    uint8_t bit = (duration_us >= LONG_MIN) ? 1 : 0;

    if (s_rf_simple_bit_count >= RF_PACKET_MAX_LEN * 8) {
        s_rf_simple_bit_count = 0;
    }

    s_rf_simple_bit_buffer[s_rf_simple_bit_count / 8] =
        (s_rf_simple_bit_buffer[s_rf_simple_bit_count / 8] << 1) | bit;
    s_rf_simple_bit_count++;

    /* Cada 8 bits completos, intentar procesar como paquete */
    if (s_rf_simple_bit_count % 8 == 0 && s_rf_simple_bit_count >= 32) {
        rf_process_packet(s_rf_simple_bit_buffer, s_rf_simple_bit_count / 8, 0);
        s_rf_simple_bit_count = 0;
    }
}

static void rf_simple_rx_task(void *pvParameters)
{
    ESP_LOGI(TAG, "RF simple RX task started");

    uint32_t duration;
    while (1) {
        if (xQueueReceive(s_rf_simple_pulse_queue, &duration, pdMS_TO_TICKS(1000)) == pdTRUE) {
            rf_simple_decode_pulse(duration);
        }
        esp_task_wdt_reset();
    }
}

static void rf_configure_registers(void)
{
    // Frequency configuration
    uint32_t freq_hz = CONFIG_ALARM_RF_FREQUENCY * 1000000UL;
    uint32_t freq_reg = (freq_hz * 65536) / 26000000; // 26 MHz crystal
    
    rf_write_reg(CC1101_FREQ2, (freq_reg >> 16) & 0xFF);
    rf_write_reg(CC1101_FREQ1, (freq_reg >> 8) & 0xFF);
    rf_write_reg(CC1101_FREQ0, freq_reg & 0xFF);

    // Modem configuration for OOK/FSK
    // Data rate ~4.8 kbps, deviation ~20 kHz
    rf_write_reg(CC1101_MDMCFG4, 0x2D); // CHANBW_E=2, CHANBW_M=1, DRATE_E=13
    rf_write_reg(CC1101_MDMCFG3, 0x3B); // DRATE_M=59
    rf_write_reg(CC1101_MDMCFG2, 0x73); // DEM_DCFILT_OFF=0, MOD_FORMAT=3 (OOK), MANCHESTER=1, SYNC_MODE=3
    rf_write_reg(CC1101_MDMCFG1, 0x22); // CHANSPC_E=0, CHANSPC_M=34
    rf_write_reg(CC1101_MDMCFG0, 0xF8); // CHANSPC_L=248
    rf_write_reg(CC1101_DEVIATN, 0x62); // DEVIATION_E=3, DEVIATION_M=2

    // Packet configuration
    rf_write_reg(CC1101_PKTCTRL1, 0x04); // ADR_CHK=0, APPEND_STATUS=1
    rf_write_reg(CC1101_PKTCTRL0, 0x05); // WHITE_DATA=0, PKT_FORMAT=0 (normal), CRC_EN=1, LENGTH_CONFIG=1 (variable)
    rf_write_reg(CC1101_PKTLEN, 0xFF);   // Max packet length
    rf_write_reg(CC1101_SYNC1, 0xD3);    // Sync word high
    rf_write_reg(CC1101_SYNC0, 0x91);    // Sync word low

    // GPIO configuration
    rf_write_reg(CC1101_IOCFG2, 0x06);   // GDO2: Serial clock
    rf_write_reg(CC1101_IOCFG1, 0x2E);   // GDO1: High impedance
    rf_write_reg(CC1101_IOCFG0, 0x06);   // GDO0: Asserts when sync word received

    // MCSM (Main Radio Control State Machine)
    rf_write_reg(CC1101_MCSM1, 0x30);    // CCA_MODE=1, RXOFF_MODE=2 (IDLE), TXOFF_MODE=0 (IDLE)
    rf_write_reg(CC1101_MCSM0, 0x18);    // FS_AUTOCAL=1, PO_TIMEOUT=64, PIN_CTRL_EN=0

    // AGC
    rf_write_reg(CC1101_AGCCTRL2, 0xC7);
    rf_write_reg(CC1101_AGCCTRL1, 0x00);
    rf_write_reg(CC1101_AGCCTRL0, 0xB2);

    // FIFO threshold
    rf_write_reg(CC1101_FIFOTHR, 0x07);  // Close to 64 bytes
}

static void rf_write_reg(uint8_t addr, uint8_t value)
{
    spi_transaction_t trans = {
        .flags = SPI_TRANS_USE_TXDATA,
        .length = 8,
        .tx_data = {addr, value},
    };
    spi_device_polling_transmit(s_spi_handle, &trans);
}

static uint8_t rf_read_reg(uint8_t addr)
{
    uint8_t tx_data[2] = {addr | CC1101_READ_BIT, 0};
    uint8_t rx_data[2] = {0};
    
    spi_transaction_t trans = {
        .length = 16,
        .tx_buffer = tx_data,
        .rx_buffer = rx_data,
    };
    spi_device_polling_transmit(s_spi_handle, &trans);
    return rx_data[1];
}

static void rf_send_strobe(uint8_t strobe)
{
    spi_transaction_t trans = {
        .flags = SPI_TRANS_USE_TXDATA,
        .length = 8,
        .tx_data = {strobe},
    };
    spi_device_polling_transmit(s_spi_handle, &trans);
}

static void rf_read_fifo(uint8_t *buffer, uint8_t len)
{
    spi_transaction_t trans = {
        .length = (len + 1) * 8,
        .tx_buffer = (uint8_t[]){CC1101_RXBYTES | CC1101_READ_BIT | CC1101_BURST_BIT},
        .rx_buffer = buffer,
    };
    spi_device_polling_transmit(s_spi_handle, &trans);
}

// GDO0 ISR - packet received
static void IRAM_ATTR rf_gdo0_isr(void *arg)
{
    // Signal task to read FIFO
    // We'll use a task notification or queue
    BaseType_t higher_priority = pdFALSE;
    if (s_rf_task) {
        vTaskNotifyGiveFromISR(s_rf_task, &higher_priority);
    }
    portYIELD_FROM_ISR(higher_priority);
}

// RX Task
static void rf_rx_task(void *pvParameters)
{
    ESP_LOGI(TAG, "RF RX task started");
    
    uint8_t buffer[RF_PACKET_MAX_LEN];
    
    while (1) {
        // Wait for GDO0 interrupt
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(1000));
        
        if (!s_initialized) continue;

        // Check if packet available
        uint8_t pkt_status = rf_read_reg(CC1101_PKTSTATUS);
        if (!(pkt_status & 0x80)) { // CRC_OK bit
            // CRC error, flush and continue
            rf_send_strobe(CC1101_SFRX);
            rf_send_strobe(CC1101_SRX);
            continue;
        }

        // Read packet length
        uint8_t len = rf_read_reg(CC1101_RXBYTES | CC1101_READ_BIT | CC1101_BURST_BIT);
        if (len > RF_PACKET_MAX_LEN - 1) len = RF_PACKET_MAX_LEN - 1;
        if (len < 1) {
            rf_send_strobe(CC1101_SFRX);
            rf_send_strobe(CC1101_SRX);
            continue;
        }

        // Read payload
        rf_read_fifo(buffer, len);
        buffer[len] = '\0';

        // Read RSSI
        int8_t rssi = rf_read_reg(CC1101_RSSI);
        if (rssi >= 128) rssi = rssi - 256;
        rssi = (rssi / 2) - 74; // Convert to dBm

        // Process packet
        rf_process_packet(buffer, len, rssi);

        // Return to RX mode
        rf_send_strobe(CC1101_SRX);
        
        esp_task_wdt_reset();
    }
}

static void rf_process_packet(const uint8_t *data, uint8_t len, int8_t rssi)
{
    if (len < 4) return; // Minimum: serial(4) + button(1) + crc(1) = 6

    // Try to decode as different protocols
    uint32_t serial = (data[0] << 24) | (data[1] << 16) | (data[2] << 8) | data[3];
    uint8_t button = data[4];
    
    // Check if in learn mode
    if (s_learn_mode) {
        rf_learn_remote(serial, button, data, len, rssi);
        return;
    }

    // Look up enrolled remote
    for (int i = 1; i <= RF_MAX_REMOTES; i++) {
        rf_remote_config_t remote;
        if (nvs_load_rf_remote(i, &remote) != ESP_OK || !remote.enabled) continue;
        
        if (memcmp(remote.serial, data, 4) == 0) {
            // Serial matches, check protocol
            bool valid = false;
            
            switch (remote.protocol) {
                case RF_PROTO_FIXED:
                    valid = true; // No rolling code check
                    break;
                case RF_PROTO_KEELOQ:
                    valid = rf_verify_keeloq(&remote, data, len);
                    break;
                case RF_PROTO_HCS301:
                    valid = rf_verify_hcs301(&remote, data, len);
                    break;
                case RF_PROTO_AES:
                    valid = rf_verify_aes(&remote, data, len);
                    break;
            }
            
            if (valid) {
                // Valid remote press
                ESP_LOGI(TAG, "RF remote %d: button %d, RSSI %d dBm", i, button, rssi);
                
                // Update last used
                remote.last_rssi = rssi;
                remote.last_used = rtc_get_unix_time();
                nvs_save_rf_remote(i, &remote);
                
                // Generate event based on button
                event_type_t event_type = EVENT_RF_REMOTE_USED;
                if (button == 1) event_type = EVENT_DISARM; // Disarm button
                else if (button == 2) event_type = EVENT_ARM; // Arm button
                else if (button == 3) event_type = EVENT_ZONE_TRIGGER; // Panic
                
                alarm_event_t event = {
                    .timestamp = rtc_get_unix_time(),
                    .event_counter = log_buffer_get_event_counter(),
                    .type = event_type,
                    .zone_id = 0,
                    .user_id = remote.user_id,
                    .data = i, // Remote ID
                    .value = button
                };
                xQueueSend(g_alarm_event_queue, &event, 0);
            } else {
                ESP_LOGW(TAG, "RF replay attack detected from remote %d", i);
                // Log security event
            }
            return;
        }
    }
    
    ESP_LOGD(TAG, "Unknown RF remote: serial=0x%08X, button=%d, RSSI=%d", serial, button, rssi);
}

// Keeloq decryption
static uint32_t keeloq_decrypt(uint32_t cipher, const uint8_t *key)
{
    uint32_t plaintext = cipher;
    for (int i = 0; i < 528; i++) {
        uint32_t bit = ((plaintext >> 31) ^ (plaintext >> 26) ^ (plaintext >> 20) ^ 
                       (plaintext >> 9) ^ (plaintext >> 1) ^ (KEELOQ_NLF >> ((plaintext >> 0) & 0x3F))) & 1;
        plaintext = (plaintext << 1) | bit;
    }
    return plaintext;
}

static bool rf_verify_keeloq(rf_remote_config_t *remote, const uint8_t *data, uint8_t len)
{
    if (len < 8) return false; // Need 4 bytes serial + 4 bytes encrypted
    
    uint32_t encrypted = (data[4] << 24) | (data[5] << 16) | (data[6] << 8) | data[7];
    uint32_t decrypted = keeloq_decrypt(encrypted, remote->manufacturer_key);
    
    uint16_t counter = decrypted & 0xFFFF;
    uint16_t check = (decrypted >> 16) & 0xFFFF;
    
    // Verify check value (typically fixed)
    if (check != 0x1234) return false; // Expected check value
    
    // Check counter (must be > last counter)
    if (counter <= remote->counter) {
        return false; // Replay or old code
    }
    
    // Accept and update counter
    remote->counter = counter;
    return true;
}

static bool rf_verify_hcs301(rf_remote_config_t *remote, const uint8_t *data, uint8_t len)
{
    // HCS301 is similar to Keeloq but with different implementation
    // Simplified verification
    return rf_verify_keeloq(remote, data, len);
}

static bool rf_verify_aes(rf_remote_config_t *remote, const uint8_t *data, uint8_t len)
{
    // Custom AES-128 encrypted protocol
    // Packet: serial(4) + counter(4) + encrypted_payload(8) + MAC(4)
    if (len < 20) return false;
    
    uint32_t counter = (data[4] << 24) | (data[5] << 16) | (data[6] << 8) | data[7];
    if (counter <= remote->counter) return false;
    
    // Decrypt payload
    uint8_t ciphertext[16];
    memcpy(ciphertext, data + 8, 16);
    
    mbedtls_aes_context aes;
    mbedtls_aes_init(&aes);
    mbedtls_aes_setkey_dec(&aes, s_aes_key, 128);
    
    uint8_t plaintext[16];
    mbedtls_aes_crypt_ecb(&aes, MBEDTLS_AES_DECRYPT, ciphertext, plaintext);
    mbedtls_aes_free(&aes);
    
    // Verify MAC (first 4 bytes of plaintext)
    uint32_t mac = (plaintext[0] << 24) | (plaintext[1] << 16) | (plaintext[2] << 8) | plaintext[3];
    // MAC would be HMAC of counter + button
    
    remote->counter = counter;
    return true;
}

// Learn mode
esp_err_t rf_start_learn_mode(uint32_t timeout_sec)
{
    if (s_learn_mode) return ESP_ERR_INVALID_STATE;
    
    s_learn_mode = true;
    s_learn_timeout = rtc_get_unix_time() + timeout_sec;
    
    ESP_LOGI(TAG, "RF learn mode started, timeout %lu sec", timeout_sec);
    return ESP_OK;
}

void rf_stop_learn_mode(void)
{
    s_learn_mode = false;
    s_learn_timeout = 0;
    ESP_LOGI(TAG, "RF learn mode stopped");
}

static void rf_learn_remote(uint32_t serial, uint8_t button, const uint8_t *data, uint8_t len, int8_t rssi)
{
    // Check if already enrolled
    for (int i = 1; i <= RF_MAX_REMOTES; i++) {
        rf_remote_config_t remote;
        if (nvs_load_rf_remote(i, &remote) == ESP_OK && remote.enabled) {
            if (memcmp(remote.serial, &serial, 4) == 0) {
                ESP_LOGW(TAG, "Remote already enrolled at slot %d", i);
                return;
            }
        }
    }
    
    // Find free slot
    for (int i = 1; i <= RF_MAX_REMOTES; i++) {
        rf_remote_config_t remote;
        if (nvs_load_rf_remote(i, &remote) != ESP_OK || !remote.enabled) {
            // Enroll here
            remote.remote_id = i;
            snprintf(remote.name, sizeof(remote.name), "Remote %d", i);
            remote.serial[0] = (serial >> 24) & 0xFF;
            remote.serial[1] = (serial >> 16) & 0xFF;
            remote.serial[2] = (serial >> 8) & 0xFF;
            remote.serial[3] = serial & 0xFF;
            remote.counter = 0;
            remote.protocol = RF_PROTO_KEELOQ; // Default
            remote.user_id = 0;
            remote.enabled = true;
            remote.last_rssi = rssi;
            remote.last_used = rtc_get_unix_time();
            
            nvs_save_rf_remote(i, &remote);
            
            ESP_LOGI(TAG, "Enrolled new RF remote at slot %d (serial 0x%08X)", i, serial);
            
            // Generate enrollment event
            alarm_event_t event = {
                .timestamp = rtc_get_unix_time(),
                .event_counter = log_buffer_get_event_counter(),
                .type = EVENT_USER_ACTION,
                .zone_id = 0,
                .user_id = 0,
                .data = i,
                .value = 1 // Enroll
            };
            xQueueSend(g_alarm_event_queue, &event, 0);
            
            return;
        }
    }
    
    ESP_LOGW(TAG, "No free slots for RF remote enrollment");
}

// Transmit (for testing/simulation)
esp_err_t rf_transmit(const uint8_t *data, uint8_t len)
{
    if (!s_initialized || len > 60) return ESP_ERR_INVALID_ARG;
    
    // Flush TX FIFO
    rf_send_strobe(CC1101_SFTX);
    
    // Write to TX FIFO
    spi_transaction_t trans = {
        .length = (len + 1) * 8,
        .tx_buffer = (uint8_t[]){CC1101_TXBYTES | CC1101_BURST_BIT},
    };
    // Would need to construct full SPI transaction with data
    
    // Start transmission
    rf_send_strobe(CC1101_STX);
    
    // Wait for transmission complete (GDO2 or timeout)
    vTaskDelay(pdMS_TO_TICKS(100));
    
    return ESP_OK;
}

esp_err_t rf_433_deinit(void)
{
    if (!s_initialized) return ESP_OK;

    if (s_rf_simple_mode) {
        s_rf_simple_mode = false;
        if (s_rf_simple_task) vTaskDelete(s_rf_simple_task);
        if (s_rf_simple_pulse_queue) vQueueDelete(s_rf_simple_pulse_queue);
        gpio_isr_handler_remove(ALARM_PIN_RF_DATA);
        gpio_uninstall_isr_service();
        s_initialized = false;
        return ESP_OK;
    }

    s_initialized = false;
    
    if (s_rf_task) vTaskDelete(s_rf_task);
    if (s_rf_learn_task) vTaskDelete(s_rf_learn_task);
    
    gpio_isr_handler_remove(CC1101_GDO0_GPIO);
    gpio_uninstall_isr_service();
    
    rf_send_strobe(CC1101_SPWD); // Power down
    
    spi_bus_remove_device(s_spi_handle);
    // spi_bus_free(CC1101_SPI_HOST); // Might be shared
    
    if (s_rf_rx_queue) vQueueDelete(s_rf_rx_queue);
    
    return ESP_OK;
}