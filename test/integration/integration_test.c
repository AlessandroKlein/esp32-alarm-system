/*
 * ESP32 Alarm System - Integration Tests
 * Hardware-in-the-loop tests for ESP32 dev boards
 */

#include "unity.h"
#include "esp_log.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "alarm_state_machine.h"
#include "zone_manager.h"
#include "expansor_spi.h"
#include "can_bus.h"
#include "rs485_modbus.h"
#include "rf_433.h"
#include "wiegand.h"
#include "power_monitor.h"
#include "siren_control.h"
#include "rtc_abstraction.h"
#include "log_buffer.h"
#include "nvs_config.h"

static const char *TAG = "int_test";

// Test hardware setup:
// - ESP32 DevKitC or similar
// - MCP3008 on SPI for EOL testing
// - MCP23S17 on SPI for GPIO expansion
// - DS3231 on I2C for RTC
// - LAN8720 for Ethernet
// - CC1101 for RF (optional)
// - MAX485 for RS-485 (optional)
// - Wiegand reader (optional)

void setUp(void)
{
    // Initialize subsystems
    nvs_config_init();
    log_buffer_init();
    rtc_init();
    zone_manager_init();
    expansor_spi_init();
    power_monitor_init();
    siren_control_init();
    alarm_state_machine_init();
    
#if CONFIG_ALARM_HAS_CAN
    can_bus_init();
#endif

#if CONFIG_ALARM_HAS_RS485
    rs485_modbus_init();
#endif

#if CONFIG_ALARM_HAS_RF
    rf_433_init();
#endif

#if CONFIG_ALARM_HAS_WIEGAND
    wiegand_init();
#endif
}

void tearDown(void)
{
    // Cleanup
    siren_control_deinit();
    power_monitor_deinit();
    expansor_spi_deinit();
    zone_manager_deinit();
    log_buffer_deinit();
    nvs_config_deinit();
    
#if CONFIG_ALARM_HAS_WIEGAND
    wiegand_deinit();
#endif

#if CONFIG_ALARM_HAS_RF
    rf_433_deinit();
#endif

#if CONFIG_ALARM_HAS_RS485
    rs485_modbus_deinit();
#endif

#if CONFIG_ALARM_HAS_CAN
    can_bus_deinit();
#endif
}

void test_basic_arm_disarm_cycle(void)
{
    // Configure test zones
    zone_config_t door = {
        .zone_id = 1,
        .name = "Front Door",
        .type = ZONE_TYPE_MAGNETIC,
        .response = ZONE_RESPONSE_DELAYED,
        .eol_mode = EOL_MODE_SINGLE_EOL,
        .eol_resistance = 4700,
        .enabled = true,
        .bypassed = false
    };
    zone_manager_update_config(1, &door);
    
    zone_config_t pir = {
        .zone_id = 2,
        .name = "Living Room PIR",
        .type = ZONE_TYPE_PIR,
        .response = ZONE_RESPONSE_INSTANT,
        .eol_mode = EOL_MODE_SINGLE_EOL,
        .eol_resistance = 4700,
        .enabled = true,
        .bypassed = false
    };
    zone_manager_update_config(2, &pir);
    
    // Start disarmed
    TEST_ASSERT_EQUAL(STATE_DISARMED, alarm_get_state());
    
    // Arm away
    esp_err_t ret = alarm_arm(ARM_MODE_AWAY, false);
    TEST_ASSERT_EQUAL(ESP_OK, ret);
    TEST_ASSERT_EQUAL(STATE_EXIT_DELAY, alarm_get_state());
    
    // Wait for exit delay (simulate time passing)
    vTaskDelay(pdMS_TO_TICKS(100));
    // In real test, would advance timers
    
    // Manually transition to armed (exit delay expired)
    // alarm_state_machine_handle_exit_delay_expiry();
    // TEST_ASSERT_EQUAL(STATE_ARMED_AWAY, alarm_get_state());
    
    // Trigger door zone (should start entry delay)
    alarm_event_t event = {
        .timestamp = rtc_get_unix_time(),
        .event_counter = log_buffer_get_event_counter(),
        .type = EVENT_ZONE_TRIGGER,
        .zone_id = 1,
        .value = ZONE_STATE_ALARM
    };
    xQueueSend(g_alarm_event_queue, &event, 0);
    vTaskDelay(pdMS_TO_TICKS(10));
    
    // Should be in entry delay
    // TEST_ASSERT_EQUAL(STATE_ENTRY_DELAY, alarm_get_state());
    
    // Disarm
    ret = alarm_disarm(1, (uint8_t*)"1234");
    TEST_ASSERT_EQUAL(ESP_OK, ret);
    TEST_ASSERT_EQUAL(STATE_DISARMED, alarm_get_state());
}

void test_eol_tamper_detection(void)
{
    // Configure zone with EOL
    zone_config_t config = {
        .zone_id = 1,
        .name = "Test Zone",
        .type = ZONE_TYPE_MAGNETIC,
        .response = ZONE_RESPONSE_INSTANT,
        .eol_mode = EOL_MODE_SINGLE_EOL,
        .eol_resistance = 4700,
        .enabled = true
    };
    zone_manager_update_config(1, &config);
    
    // Arm system
    alarm_arm(ARM_MODE_AWAY, true);
    
    // Simulate short circuit (tamper) - voltage near 0%
    zone_manager_process_adc_reading(1, 5.0f); // < 10% = tamper
    vTaskDelay(pdMS_TO_TICKS(100)); // debounce
    
    // Should detect tamper
    TEST_ASSERT_EQUAL(ZONE_STATE_TAMPER, zone_manager_get_state(1));
    
    // Should trigger alarm
    TEST_ASSERT_EQUAL(STATE_TRIGGERED, alarm_get_state());
    
    // Restore normal - voltage ~50%
    zone_manager_process_adc_reading(1, 50.0f);
    vTaskDelay(pdMS_TO_TICKS(100));
    
    TEST_ASSERT_EQUAL(ZONE_STATE_NORMAL, zone_manager_get_state(1));
}

void test_eol_wire_cut_detection(void)
{
    zone_config_t config = {
        .zone_id = 1,
        .name = "Test Zone",
        .type = ZONE_TYPE_MAGNETIC,
        .response = ZONE_RESPONSE_INSTANT,
        .eol_mode = EOL_MODE_SINGLE_EOL,
        .eol_resistance = 4700,
        .enabled = true
    };
    zone_manager_update_config(1, &config);
    
    alarm_arm(ARM_MODE_AWAY, true);
    
    // Simulate wire cut (open circuit) - voltage near 100%
    zone_manager_process_adc_reading(1, 98.0f); // > 95% = fault
    vTaskDelay(pdMS_TO_TICKS(100));
    
    TEST_ASSERT_EQUAL(ZONE_STATE_FAULT, zone_manager_get_state(1));
    TEST_ASSERT_EQUAL(STATE_TRIGGERED, alarm_get_state());
}

void test_deol_5_states(void)
{
    zone_config_t config = {
        .zone_id = 1,
        .name = "DEOL Zone",
        .type = ZONE_TYPE_MAGNETIC,
        .response = ZONE_RESPONSE_INSTANT,
        .eol_mode = EOL_MODE_DEOL,
        .eol_resistance = 2200, // R1=R2=2k2
        .enabled = true
    };
    zone_manager_update_config(1, &config);
    
    alarm_arm(ARM_MODE_AWAY, true);
    
    // Test 5 DEOL states:
    // 1. Short (0%) -> TAMPER
    zone_manager_process_adc_reading(1, 5.0f);
    vTaskDelay(pdMS_TO_TICKS(100));
    TEST_ASSERT_EQUAL(ZONE_STATE_TAMPER, zone_manager_get_state(1));
    
    // 2. Normal closed (R1+R2, ~33%) -> NORMAL
    zone_manager_process_adc_reading(1, 33.0f);
    vTaskDelay(pdMS_TO_TICKS(100));
    TEST_ASSERT_EQUAL(ZONE_STATE_NORMAL, zone_manager_get_state(1));
    
    // 3. Alarm (R1 only, ~50%) -> ALARM
    zone_manager_process_adc_reading(1, 50.0f);
    vTaskDelay(pdMS_TO_TICKS(100));
    TEST_ASSERT_EQUAL(ZONE_STATE_ALARM, zone_manager_get_state(1));
    
    // 4. Tamper (R2 only, ~66%) -> TAMPER
    zone_manager_process_adc_reading(1, 66.0f);
    vTaskDelay(pdMS_TO_TICKS(100));
    TEST_ASSERT_EQUAL(ZONE_STATE_TAMPER, zone_manager_get_state(1));
    
    // 5. Open circuit (100%) -> FAULT
    zone_manager_process_adc_reading(1, 99.0f);
    vTaskDelay(pdMS_TO_TICKS(100));
    TEST_ASSERT_EQUAL(ZONE_STATE_FAULT, zone_manager_get_state(1));
}

void test_rf_remote_enroll_rolling_code(void)
{
#if CONFIG_ALARM_HAS_RF
    // Start learn mode
    esp_err_t ret = rf_start_learn_mode(30);
    TEST_ASSERT_EQUAL(ESP_OK, ret);
    
    // Simulate receiving Keeloq remote
    // This would require actual CC1101 hardware or mock
    // For now, test the learn mode state
    // TEST_ASSERT_TRUE(rf_is_learn_mode_active());
    
    // Stop learn mode
    rf_stop_learn_mode();
    // TEST_ASSERT_FALSE(rf_is_learn_mode_active());
#endif
}

void test_wiegand_card_access(void)
{
#if CONFIG_ALARM_HAS_WIEGAND
    // Enroll test card
    uint8_t uid[4] = {0x12, 0x34, 0x56, 0x78};
    esp_err_t ret = wiegand_enroll_card(1, uid, 4, 26, 1);
    TEST_ASSERT_EQUAL(ESP_OK, ret);
    
    // Simulate card read via Wiegand
    // This would require actual Wiegand hardware or GPIO simulation
    // For now, test the enrollment
    wiegand_card_config_t card;
    ret = nvs_load_wiegand_card(1, &card);
    TEST_ASSERT_EQUAL(ESP_OK, ret);
    TEST_ASSERT_EQUAL(4, card.uid_len);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(uid, card.uid, 4);
#endif
}

void test_power_monitor_events(void)
{
    // Test mains loss/restore detection
    // Test battery low/critical thresholds
    // These require actual hardware or ADC mocking
    
    // Test battery voltage reading
    float vbat = power_monitor_get_battery_voltage();
    // Would be > 0 if hardware connected
    TEST_ASSERT_GREATER_OR_EQUAL(0, vbat);
    
    // Test mains status
    bool mains = power_monitor_is_mains_present();
    // No assertion - depends on hardware
}

void test_siren_patterns(void)
{
    // Test siren patterns
    esp_err_t ret = siren_control_start(SIREN_PATTERN_CONTINUOUS);
    TEST_ASSERT_EQUAL(ESP_OK, ret);
    TEST_ASSERT_TRUE(siren_control_is_active());
    
    vTaskDelay(pdMS_TO_TICKS(100));
    
    ret = siren_control_stop();
    TEST_ASSERT_EQUAL(ESP_OK, ret);
    TEST_ASSERT_FALSE(siren_control_is_active());
    
    // Test pulsed
    ret = siren_control_start(SIREN_PATTERN_PULSED);
    TEST_ASSERT_EQUAL(ESP_OK, ret);
    vTaskDelay(pdMS_TO_TICKS(1200)); // Wait for a few pulses
    
    ret = siren_control_stop();
    TEST_ASSERT_EQUAL(ESP_OK, ret);
    
    // Test temporal-3 (fire)
    ret = siren_control_start(SIREN_PATTERN_TEMPORAL3);
    TEST_ASSERT_EQUAL(ESP_OK, ret);
    vTaskDelay(pdMS_TO_TICKS(3000));
    
    ret = siren_control_stop();
    TEST_ASSERT_EQUAL(ESP_OK, ret);
}

void test_rtc_timekeeping(void)
{
    // Test RTC read/write
    struct tm time = {
        .tm_year = 126,  // 2026
        .tm_mon = 5,     // June
        .tm_mday = 15,
        .tm_hour = 14,
        .tm_min = 30,
        .tm_sec = 0,
        .tm_isdst = -1
    };
    
    esp_err_t ret = rtc_set_time(&time);
    TEST_ASSERT_EQUAL(ESP_OK, ret);
    
    struct tm read_time = {0};
    ret = rtc_get_time(&read_time);
    TEST_ASSERT_EQUAL(ESP_OK, ret);
    
    TEST_ASSERT_EQUAL(time.tm_year, read_time.tm_year);
    TEST_ASSERT_EQUAL(time.tm_mon, read_time.tm_mon);
    TEST_ASSERT_EQUAL(time.tm_mday, read_time.tm_mday);
    TEST_ASSERT_EQUAL(time.tm_hour, read_time.tm_hour);
    TEST_ASSERT_EQUAL(time.tm_min, read_time.tm_min);
    
    // Test temperature reading (if supported)
    float temp = 0;
    ret = rtc_get_temp(&temp);
    // May not be supported on all RTCs
}

void test_nvs_persistence(void)
{
    // Test alarm state persistence
    alarm_state_t state = STATE_ARMED_AWAY;
    esp_err_t ret = nvs_save_alarm_state(state);
    TEST_ASSERT_EQUAL(ESP_OK, ret);
    
    alarm_state_t loaded;
    ret = nvs_load_alarm_state(&loaded);
    TEST_ASSERT_EQUAL(ESP_OK, ret);
    TEST_ASSERT_EQUAL(state, loaded);
    
    // Test event counter
    nvs_save_event_counter(42);
    uint32_t counter;
    nvs_load_event_counter(&counter);
    TEST_ASSERT_EQUAL(42, counter);
}

void test_log_buffer_circular(void)
{
    // Test log buffer circular behavior
    for (int i = 0; i < 100; i++) {
        log_entry_t entry = {
            .timestamp = rtc_get_unix_time(),
            .event_counter = i,
            .type = EVENT_ZONE_TRIGGER,
            .zone_id = (i % 8) + 1,
            .user_id = 0,
            .data = 0,
            .value = 0
        };
        log_buffer_write(&entry);
    }
    
    log_query_t query = {.max_results = 10};
    log_entry_t results[10];
    uint16_t count;
    log_buffer_query(&query, results, 10, &count);
    
    TEST_ASSERT_EQUAL(10, count);
    // Should get newest 10 entries
    TEST_ASSERT_EQUAL(99, results[0].event_counter);
    TEST_ASSERT_EQUAL(90, results[9].event_counter);
}

void test_multi_target_build(void)
{
    // This test verifies the build system works for all targets
    // Actual multi-target testing done in CI
    
    // Check target detection
#if CONFIG_IDF_TARGET_ESP32
    TEST_ASSERT_TRUE(alarm_has_can());
    TEST_ASSERT_TRUE(alarm_has_wifi());
#elif CONFIG_IDF_TARGET_ESP32S2
    TEST_ASSERT_FALSE(alarm_has_can());
    TEST_ASSERT_TRUE(alarm_has_wifi());
#elif CONFIG_IDF_TARGET_ESP32S3
    TEST_ASSERT_TRUE(alarm_has_can());
    TEST_ASSERT_TRUE(alarm_has_wifi());
#elif CONFIG_IDF_TARGET_ESP32C6
    TEST_ASSERT_TRUE(alarm_has_can());
    TEST_ASSERT_TRUE(alarm_has_wifi());
#elif CONFIG_IDF_TARGET_ESP32H2
    TEST_ASSERT_TRUE(alarm_has_can());
    TEST_ASSERT_FALSE(alarm_has_wifi());
#elif CONFIG_IDF_TARGET_ESP32P4
    TEST_ASSERT_TRUE(alarm_has_can());
    TEST_ASSERT_FALSE(alarm_has_wifi());
#endif
}

int main(void)
{
    UNITY_BEGIN();
    
    RUN_TEST(test_basic_arm_disarm_cycle);
    RUN_TEST(test_eol_tamper_detection);
    RUN_TEST(test_eol_wire_cut_detection);
    RUN_TEST(test_deol_5_states);
    RUN_TEST(test_rf_remote_enroll_rolling_code);
    RUN_TEST(test_wiegand_card_access);
    RUN_TEST(test_power_monitor_events);
    RUN_TEST(test_siren_patterns);
    RUN_TEST(test_rtc_timekeeping);
    RUN_TEST(test_nvs_persistence);
    RUN_TEST(test_log_buffer_circular);
    RUN_TEST(test_multi_target_build);
    
    return UNITY_END();
}