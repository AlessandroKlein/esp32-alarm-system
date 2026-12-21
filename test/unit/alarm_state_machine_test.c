/*
 * ESP32 Alarm System - Unit Tests for Alarm State Machine
 * Uses Unity test framework
 */

#include "unity.h"
#include "alarm_types.h"
#include "zone_response.h"
#include "bypass_manager.h"
#include "alarm_timers.h"

void setUp(void)
{
    // Reset state before each test
    zone_unbypass_all();
}

void tearDown(void)
{
    // Clean up after each test
}

void test_zone_response_instant_in_armed_away(void)
{
    // INSTANT zone should trigger in ARMED_AWAY
    zone_config_t config = {
        .zone_id = 1,
        .type = ZONE_TYPE_PIR,
        .response = ZONE_RESPONSE_INSTANT,
        .eol_mode = EOL_MODE_SINGLE_EOL,
        .eol_resistance = 4700,
        .enabled = true,
        .bypassed = false
    };
    
    // Mock zone_manager_get_config to return our config
    // In real test, would use dependency injection or mocks
    
    // Test the matrix logic directly
    bool should_trigger = s_response_matrix[STATE_ARMED_AWAY][ZONE_RESPONSE_INSTANT];
    TEST_ASSERT_TRUE(should_trigger);
}

void test_zone_response_delayed_in_entry_delay(void)
{
    // DELAYED zone should trigger in ENTRY_DELAY
    bool should_trigger = s_response_matrix[STATE_ENTRY_DELAY][ZONE_RESPONSE_DELAYED];
    TEST_ASSERT_TRUE(should_trigger);
}

void test_zone_response_24h_always_triggers(void)
{
    // 24H zones should trigger in all states
    for (int state = 0; state < 7; state++) {
        bool should_trigger = s_response_matrix[state][ZONE_RESPONSE_24H];
        TEST_ASSERT_TRUE_MESSAGE(should_trigger, "24H zone should trigger in all states");
    }
}

void test_zone_response_perimeter_in_stay(void)
{
    // PERIMETER zones should trigger in ARMED_STAY
    bool should_trigger = s_response_matrix[STATE_ARMED_STAY][ZONE_RESPONSE_PERIMETER];
    TEST_ASSERT_TRUE(should_trigger);
}

void test_zone_response_interior_ignored_in_stay(void)
{
    // INTERIOR zones should NOT trigger in ARMED_STAY
    bool should_trigger = s_response_matrix[STATE_ARMED_STAY][ZONE_RESPONSE_INTERIOR];
    TEST_ASSERT_FALSE(should_trigger);
}

void test_zone_response_fire_special(void)
{
    // FIRE zones should trigger in all armed states
    for (int state = STATE_EXIT_DELAY; state <= STATE_TRIGGERED; state++) {
        bool should_trigger = s_response_matrix[state][ZONE_RESPONSE_FIRE];
        TEST_ASSERT_TRUE(should_trigger);
    }
}

void test_bypass_manager_basic(void)
{
    // Test bypass/unbypass
    esp_err_t ret = zone_bypass(1, true);
    TEST_ASSERT_EQUAL(ESP_OK, ret);
    
    TEST_ASSERT_TRUE(zone_is_bypassed(1));
    
    ret = zone_bypass(1, false);
    TEST_ASSERT_EQUAL(ESP_OK, ret);
    
    TEST_ASSERT_FALSE(zone_is_bypassed(1));
}

void test_bypass_manager_unbypass_all(void)
{
    zone_bypass(1, true);
    zone_bypass(2, true);
    zone_bypass(3, true);
    
    TEST_ASSERT_EQUAL(3, zone_get_bypassed_count());
    
    zone_unbypass_all();
    
    TEST_ASSERT_EQUAL(0, zone_get_bypassed_count());
}

void test_alarm_state_transitions(void)
{
    // Test state machine transitions
    // This would require mocking the full system
    // For now, test the enum values
    TEST_ASSERT_EQUAL(0, STATE_DISARMED);
    TEST_ASSERT_EQUAL(1, STATE_EXIT_DELAY);
    TEST_ASSERT_EQUAL(2, STATE_ARMED_AWAY);
    TEST_ASSERT_EQUAL(3, STATE_ARMED_STAY);
    TEST_ASSERT_EQUAL(4, STATE_ENTRY_DELAY);
    TEST_ASSERT_EQUAL(5, STATE_TRIGGERED);
    TEST_ASSERT_EQUAL(6, STATE_LOCKOUT);
}

void test_zone_type_enums(void)
{
    TEST_ASSERT_EQUAL(1, ZONE_TYPE_PIR);
    TEST_ASSERT_EQUAL(2, ZONE_TYPE_MAGNETIC);
    TEST_ASSERT_EQUAL(3, ZONE_TYPE_GLASS_BREAK);
    TEST_ASSERT_EQUAL(4, ZONE_TYPE_SMOKE);
    TEST_ASSERT_EQUAL(5, ZONE_TYPE_HEAT);
    TEST_ASSERT_EQUAL(6, ZONE_TYPE_PANIC);
    TEST_ASSERT_EQUAL(7, ZONE_TYPE_TAMPER);
}

void test_eol_mode_enums(void)
{
    TEST_ASSERT_EQUAL(0, EOL_MODE_NONE);
    TEST_ASSERT_EQUAL(1, EOL_MODE_SINGLE_EOL);
    TEST_ASSERT_EQUAL(2, EOL_MODE_DEOL);
}

void test_zone_state_enums(void)
{
    TEST_ASSERT_EQUAL(0, ZONE_STATE_NORMAL);
    TEST_ASSERT_EQUAL(1, ZONE_STATE_ALARM);
    TEST_ASSERT_EQUAL(2, ZONE_STATE_TAMPER);
    TEST_ASSERT_EQUAL(3, ZONE_STATE_FAULT);
    TEST_ASSERT_EQUAL(4, ZONE_STATE_UNKNOWN);
}

int main(void)
{
    UNITY_BEGIN();
    
    RUN_TEST(test_zone_response_instant_in_armed_away);
    RUN_TEST(test_zone_response_delayed_in_entry_delay);
    RUN_TEST(test_zone_response_24h_always_triggers);
    RUN_TEST(test_zone_response_perimeter_in_stay);
    RUN_TEST(test_zone_response_interior_ignored_in_stay);
    RUN_TEST(test_zone_response_fire_special);
    RUN_TEST(test_bypass_manager_basic);
    RUN_TEST(test_bypass_manager_unbypass_all);
    RUN_TEST(test_alarm_state_transitions);
    RUN_TEST(test_zone_type_enums);
    RUN_TEST(test_eol_mode_enums);
    RUN_TEST(test_zone_state_enums);
    
    return UNITY_END();
}