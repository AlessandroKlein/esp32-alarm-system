/*
 * alarm_stubs.c - Weak symbol stubs for components disabled via #ifdef
 *
 * This file provides weak (overridable) implementations of functions from
 * components that may be disabled at build time via CONFIG_ALARM_HAS_* flags.
 * The source code in other components remains untouched - it uses #ifdef
 * to conditionally call these functions. When a component is disabled,
 * the linker resolves to these weak stubs instead of the real implementation.
 *
 * Code in other components is NOT modified - only the build configuration
 * and this stubs file are added.
 */

#include "esp_err.h"
#include <stdbool.h>
#include <stdint.h>

/* Forward declarations for types that may come from disabled components.
 * These match the definitions in alarm_state_machine.h, nvs_config.h,
 * zone_manager.h, rtc_abstraction.h, power_monitor.h so that weak stubs
 * compile even when those components are not linked. */

/* --- alarm_state_machine types --- */
typedef enum {
    STATE_DISARMED = 0,
    STATE_ARMED_HOME,
    STATE_ARMED_AWAY,
    STATE_TRIGGERED,
    STATE_ALARMING,
} alarm_state_t;

typedef enum {
    EVENT_ZONE_TAMPER = 0,
    EVENT_ZONE_OPEN,
    EVENT_ZONE_CLOSE,
    EVENT_USER_ARM,
    EVENT_USER_DISARM,
} alarm_event_type_t;

typedef struct {
    uint32_t timestamp;
    uint32_t event_counter;
    alarm_event_type_t type;
    uint8_t zone_id;
    uint8_t user_id;
    uint32_t data;
    uint32_t value;
} alarm_event_t;

typedef struct {
    uint32_t magic;
    uint32_t version;
    alarm_state_t state;
    uint32_t counter;
} alarm_state_persist_t;

#define ALARM_STATE_MAGIC 0x53595343
#define ALARM_STATE_VERSION 1

/* --- zone_manager types --- */
typedef struct {
    uint8_t zone_id;
    char name[32];
    uint8_t type;
    uint8_t eol_mode;
    bool enabled;
} zone_config_t;

typedef enum {
    ZONE_STATE_NORMAL = 0,
    ZONE_STATE_OPEN,
    ZONE_STATE_SHORT,
    ZONE_STATE_TAMPER,
} zone_state_t;

/* --- Include real headers only when component is enabled --- */
#if CONFIG_ALARM_HAS_ALARM_CORE
#include "alarm_state_machine.h"
#endif

#if CONFIG_ALARM_HAS_STORAGE
#include "nvs_config.h"
#endif

#if CONFIG_ALARM_HAS_SENSOR_INTERFACE
#include "zone_manager.h"
#endif

#if CONFIG_ALARM_HAS_RTC
#include "rtc_abstraction.h"
#endif

#if CONFIG_ALARM_HAS_POWER_MONITOR
#include "power_monitor.h"
#endif

/* --- alarm_state_machine stubs --- */
__attribute__((weak)) esp_err_t alarm_state_machine_init(void) { return ESP_OK; }
__attribute__((weak)) esp_err_t alarm_state_machine_tick(void) { return ESP_OK; }
__attribute__((weak)) esp_err_t alarm_state_machine_handle_event(const alarm_event_t *evt) { (void)evt; return ESP_OK; }
__attribute__((weak)) esp_err_t alarm_state_machine_handle_config_change(const void *change) { (void)change; return ESP_OK; }

/* --- NVS alarm state stubs --- */
__attribute__((weak)) esp_err_t nvs_save_alarm_state_persist(const alarm_state_persist_t *state) { (void)state; return ESP_OK; }
__attribute__((weak)) esp_err_t nvs_load_alarm_state_persist(alarm_state_persist_t *state) { (void)state; return ESP_ERR_NOT_FOUND; }
__attribute__((weak)) esp_err_t nvs_save_alarm_state_simple(alarm_state_t state) { (void)state; return ESP_OK; }
__attribute__((weak)) esp_err_t nvs_load_alarm_state(alarm_state_t *state) { (void)state; return ESP_ERR_NOT_FOUND; }

/* --- zone_manager stubs --- */
__attribute__((weak)) esp_err_t zone_manager_init(void) { return ESP_OK; }
__attribute__((weak)) int zone_manager_get_enabled_count(void) { return 0; }
__attribute__((weak)) esp_err_t zone_manager_get_all_configs(zone_config_t *configs, int max) { (void)configs; (void)max; return ESP_OK; }
__attribute__((weak)) esp_err_t zone_manager_get_all_states(zone_state_t *states, int max) { (void)states; (void)max; return ESP_OK; }
__attribute__((weak)) esp_err_t zone_manager_get_config(uint8_t id, zone_config_t *cfg) { (void)id; (void)cfg; return ESP_ERR_NOT_FOUND; }

/* --- rtc_driver stubs --- */
__attribute__((weak)) esp_err_t rtc_driver_init(void) { return ESP_OK; }
__attribute__((weak)) uint32_t rtc_get_unix_time(void) { return 0; }
__attribute__((weak)) esp_err_t rtc_sync_ntp(void) { return ESP_OK; }

/* --- power_monitor stubs --- */
__attribute__((weak)) esp_err_t power_monitor_init(void) { return ESP_OK; }

/* --- log_buffer stubs --- */
__attribute__((weak)) void log_buffer_write_entry(const alarm_event_t *event) { (void)event; }

/* --- comm_protocols stubs --- */
__attribute__((weak)) esp_err_t can_bus_init(void) { return ESP_OK; }
__attribute__((weak)) void can_bus_poll(void) {}
__attribute__((weak)) esp_err_t rs485_modbus_init(void) { return ESP_OK; }
__attribute__((weak)) void rs485_modbus_poll(void) {}
__attribute__((weak)) esp_err_t rf_433_init(void) { return ESP_OK; }
__attribute__((weak)) void rf_433_poll(void) {}
__attribute__((weak)) esp_err_t wiegand_init(void) { return ESP_OK; }
__attribute__((weak)) void wiegand_poll(void) {}
__attribute__((weak)) esp_err_t api_wiegand_enroll(void *req) { (void)req; return ESP_OK; }
