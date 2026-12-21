/*
 * ESP32 Alarm System - Core Type Definitions
 */

#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "freertos/FreeRTOS.h"
#include "freertos/timers.h"

#ifdef __cplusplus
extern "C" {
#endif

// =============================================================================
// Alarm States
// =============================================================================
typedef enum {
    STATE_DISARMED      = 0,  // System off, zones monitored but no alarms
    STATE_EXIT_DELAY    = 1,  // Arming, waiting for exit delay to expire
    STATE_ARMED_AWAY    = 2,  // Fully armed (all zones active)
    STATE_ARMED_STAY    = 3,  // Armed stay (perimeter only, interior ignored)
    STATE_ENTRY_DELAY   = 4,  // Entry delay active, waiting for disarm
    STATE_TRIGGERED     = 5,  // Alarm triggered, siren active
    STATE_LOCKOUT       = 6   // Too many failed attempts, locked out
} alarm_state_t;

// =============================================================================
// Zone Types
// =============================================================================
typedef enum {
    ZONE_TYPE_PIR            = 1,  // Passive Infrared (motion)
    ZONE_TYPE_MAGNETIC       = 2,  // Door/window contact
    ZONE_TYPE_GLASS_BREAK    = 3,  // Glass break detector
    ZONE_TYPE_SMOKE          = 4,  // Smoke detector
    ZONE_TYPE_HEAT           = 5,  // Heat detector
    ZONE_TYPE_PANIC          = 6,  // Panic button
    ZONE_TYPE_TAMPER         = 7,  // Tamper switch
    ZONE_TYPE_WATER          = 8,  // Water leak
    ZONE_TYPE_GAS            = 9,  // Gas/CO detector
    ZONE_TYPE_VIBRATION      = 10, // Vibration/shock sensor
    ZONE_TYPE_BEAM           = 11, // IR beam
    ZONE_TYPE_KEYPAD         = 12, // Keypad zone
    ZONE_TYPE_RF             = 13, // RF sensor
    ZONE_TYPE_WIEGAND        = 14, // Wiegand reader
    ZONE_TYPE_CUSTOM         = 255 // Custom type
} zone_type_t;

// =============================================================================
// Zone Response Types
// =============================================================================
typedef enum {
    ZONE_RESPONSE_INSTANT       = 0, // Immediate alarm (interior PIR)
    ZONE_RESPONSE_DELAYED       = 1, // Entry delay (entry door)
    ZONE_RESPONSE_FOLLOWER      = 2, // Follows entry delay (interior PIR near entry)
    ZONE_RESPONSE_24H           = 3, // Always active (smoke, panic, tamper)
    ZONE_RESPONSE_PERIMETER     = 4, // Perimeter (window/door, instant in stay)
    ZONE_RESPONSE_INTERIOR      = 5, // Interior (ignored in stay mode)
    ZONE_RESPONSE_DAY_NIGHT     = 6, // Day: log only, Night: instant
    ZONE_RESPONSE_FIRE          = 7, // Fire (special siren pattern)
    ZONE_RESPONSE_MEDICAL       = 8, // Medical emergency
    ZONE_RESPONSE_KEYPAD        = 9  // Keypad zone (handled specially)
} zone_response_t;

// =============================================================================
// EOL Modes
// =============================================================================
typedef enum {
    EOL_MODE_NONE        = 0, // No EOL monitoring (simple NC/NO)
    EOL_MODE_SINGLE_EOL  = 1, // Single End-of-Line resistor
    EOL_MODE_DEOL        = 2  // Double End-of-Line (two resistors)
} eol_mode_t;

// =============================================================================
// Zone States (from EOL/DEOL decoding)
// =============================================================================
typedef enum {
    ZONE_STATE_NORMAL     = 0, // Circuit normal (closed)
    ZONE_STATE_ALARM      = 1, // Circuit open (alarm)
    ZONE_STATE_TAMPER     = 2, // Short circuit / tamper
    ZONE_STATE_FAULT      = 3, // Open circuit / wire cut
    ZONE_STATE_UNKNOWN    = 4  // Undetermined
} zone_state_t;

// =============================================================================
// Arm Modes
// =============================================================================
typedef enum {
    ARM_MODE_AWAY    = 0, // Full arm
    ARM_MODE_STAY    = 1, // Perimeter only
    ARM_MODE_NIGHT   = 2  // Night mode (if supported)
} arm_mode_t;

// =============================================================================
// Event Types (for logging)
// =============================================================================
typedef enum {
    EVENT_STATE_CHANGE      = 1,
    EVENT_ZONE_TRIGGER      = 2,
    EVENT_ZONE_TAMPER       = 3,
    EVENT_ZONE_FAULT        = 4,
    EVENT_ZONE_RESTORE      = 5,
    EVENT_ARM               = 6,
    EVENT_DISARM            = 7,
    EVENT_ARM_FAILED        = 8,
    EVENT_BYPASS            = 9,
    EVENT_UNBYPASS          = 10,
    EVENT_FORCE_ARM         = 11,
    EVENT_USER_ACTION       = 12,
    EVENT_POWER_MAINS_LOST  = 13,
    EVENT_POWER_MAINS_RESTORED = 14,
    EVENT_POWER_BATTERY_LOW = 15,
    EVENT_POWER_BATTERY_CRITICAL = 16,
    EVENT_SIREN_START       = 17,
    EVENT_SIREN_STOP        = 18,
    EVENT_SIREN_TAMPER      = 19,
    EVENT_RF_REMOTE_USED    = 20,
    EVENT_WIEGAND_CARD_USED = 21,
    EVENT_KEYPAD_PIN_USED   = 22,
    EVENT_CONFIG_CHANGE     = 23,
    EVENT_FIRMWARE_UPDATE   = 24,
    EVENT_SYSTEM_BOOT       = 25,
    EVENT_SYSTEM_ERROR      = 26,
    EVENT_COMM_CAN_ERROR    = 27,
    EVENT_COMM_RS485_ERROR  = 28,
    EVENT_COMM_RF_ERROR     = 29,
    EVENT_COMM_MQTT_ERROR   = 30,
    EVENT_NTP_SYNC          = 31,
    EVENT_RTC_ERROR         = 32,
    EVENT_LOCKOUT_START     = 33,
    EVENT_LOCKOUT_END       = 34,
    EVENT_AUTO_REARM        = 35
} event_type_t;

// =============================================================================
// Zone Configuration
// =============================================================================
#define ZONE_NAME_MAX_LEN    32

typedef struct {
    uint8_t zone_id;              // 1-255 (0 = invalid)
    char name[ZONE_NAME_MAX_LEN]; // Human readable name
    zone_type_t type;             // Sensor type
    zone_response_t response;     // Response behavior
    eol_mode_t eol_mode;          // EOL monitoring mode
    uint16_t eol_resistance;      // EOL resistor value in ohms (2200, 4700, 10000, etc.)
    uint16_t debounce_ms;         // Debounce time (50-500ms)
    bool enabled;                 // Zone enabled
    bool bypassed;                // Zone bypassed
    uint8_t expansor_id;          // Which expansor (0 = native, 1-16 = SPI expansor)
    uint8_t adc_channel;          // ADC channel on expansor (0-7 for MCP3008)
    uint8_t gpio_pin;             // GPIO for digital zones (if not using expansor)
} zone_config_t;

// =============================================================================
// Alarm Event (inter-core communication)
// =============================================================================
typedef struct {
    uint32_t timestamp;           // Unix timestamp
    uint16_t event_counter;       // Incrementing event counter
    event_type_t type;            // Event type
    uint8_t zone_id;              // Related zone (0 if system event)
    uint8_t user_id;              // Related user (0 if system)
    uint32_t data;                // Event-specific data
    int32_t value;                // Event-specific value (voltage, RSSI, etc.)
} alarm_event_t;

// =============================================================================
// Log Entry (for circular buffer)
// =============================================================================
typedef struct {
    uint32_t timestamp;
    uint16_t event_counter;
    event_type_t type;
    uint8_t zone_id;
    uint8_t user_id;
    uint32_t data;
    int32_t value;
} log_entry_t;

// =============================================================================
// Config Change (Core 0 -> Core 1)
// =============================================================================
typedef enum {
    CONFIG_CHANGE_ZONE_CONFIG   = 1,
    CONFIG_CHANGE_ZONE_BYPASS   = 2,
    CONFIG_CHANGE_ZONE_ENABLE   = 3,
    CONFIG_CHANGE_USER_PIN      = 4,
    CONFIG_CHANGE_USER_RF       = 5,
    CONFIG_CHANGE_USER_WIEGAND  = 6,
    CONFIG_CHANGE_SYSTEM        = 7,
    CONFIG_CHANGE_EXPANSOR      = 8,
    CONFIG_CHANGE_RF_REMOTE     = 9,
    CONFIG_CHANGE_WIEGAND_CARD  = 10
} config_change_type_t;

typedef struct {
    config_change_type_t type;
    uint8_t id;                   // Zone ID, User ID, Expansor ID, etc.
    union {
        zone_config_t zone_config;
        struct { bool bypassed; } zone_bypass;
        struct { bool enabled; } zone_enable;
        struct { uint8_t user_id; uint8_t pin_hash[32]; } user_pin;
        struct { uint8_t remote_id; uint8_t serial[4]; } rf_remote;
        struct { uint8_t card_id; uint8_t uid[8]; uint8_t uid_len; } wiegand_card;
        struct { uint32_t key; uint32_t value; } system;
    } data;
} config_change_t;

// =============================================================================
// Alarm State Persistence (NVS)
// =============================================================================
typedef struct {
    uint32_t magic;               // Magic number for validation
    uint16_t version;             // Struct version
    alarm_state_t state;          // Current alarm state
    uint32_t bypassed_zones_bitmap[8]; // 256 zones max (8 * 32)
    uint32_t event_counter;       // Incrementing event counter
    uint32_t armed_timestamp;     // When armed (unix time)
    uint32_t disarmed_timestamp;  // When disarmed (unix time)
    uint8_t failed_attempts;      // Failed disarm attempts
    uint32_t lockout_until;       // Lockout expiry timestamp
    uint16_t crc16;               // CRC16 of above fields
} alarm_state_persist_t;

#define ALARM_STATE_MAGIC 0x414C4D53 // "ALMS"
#define ALARM_STATE_VERSION 1

// =============================================================================
// Timer IDs
// =============================================================================
typedef enum {
    ALARM_TIMER_EXIT_DELAY = 0,
    ALARM_TIMER_ENTRY_DELAY = 1,
    ALARM_TIMER_SIREN_TIMEOUT = 2,
    ALARM_TIMER_LOCKOUT = 3,
    ALARM_TIMER_AUTO_REARM = 4,
    ALARM_TIMER_MAX
} alarm_timer_id_t;

// =============================================================================
// Timer Handles
// =============================================================================
typedef struct {
    TimerHandle_t exit_delay_timer;
    TimerHandle_t entry_delay_timer;
    TimerHandle_t siren_timeout_timer;
    TimerHandle_t lockout_timer;
    TimerHandle_t auto_rearm_timer;
} alarm_timers_t;

// =============================================================================
// Public API Declarations
// =============================================================================

// State Machine
esp_err_t alarm_state_machine_init(void);
void alarm_state_machine_tick(void);
void alarm_state_machine_handle_event(const alarm_event_t *event);
void alarm_state_machine_handle_config_change(const config_change_t *change);
alarm_state_t alarm_get_state(void);
esp_err_t alarm_arm(arm_mode_t mode, bool force);
esp_err_t alarm_disarm(uint8_t user_id, const uint8_t *pin_hash);
esp_err_t alarm_trigger(uint8_t zone_id, event_type_t type);
void alarm_siren_stop(void);

// Timers
esp_err_t alarm_timers_init(void);
void alarm_start_exit_delay(uint32_t seconds);
void alarm_start_entry_delay(uint32_t seconds);
void alarm_start_siren_timeout(uint32_t seconds);
void alarm_start_lockout(uint32_t minutes);
void alarm_cancel_all_timers(void);

// Zone Response
zone_response_t zone_get_effective_response(uint8_t zone_id, alarm_state_t state);
bool zone_should_trigger(uint8_t zone_id, alarm_state_t state, zone_state_t zone_state);

// Bypass
esp_err_t zone_bypass(uint8_t zone_id, bool bypass);
bool zone_is_bypassed(uint8_t zone_id);
void zone_unbypass_all(void);

// NVS Persistence
esp_err_t nvs_save_alarm_state(const alarm_state_persist_t *state);
esp_err_t nvs_load_alarm_state(alarm_state_t *state);
esp_err_t nvs_save_event_counter(uint32_t counter);
esp_err_t nvs_load_event_counter(uint32_t *counter);

#ifdef __cplusplus
}
#endif