/*
 * ESP32 Alarm System - Circular Log Buffer Header
 */

#pragma once

#include "alarm_types.h"
#include "esp_err.h"
#include "cJSON.h"
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

// Log query parameters
typedef struct {
    uint32_t type_mask;       // Bitmask of event types to include
    uint8_t zone_id;          // Filter by zone (0 = all)
    uint8_t user_id;          // Filter by user (0 = all)
    uint32_t since_timestamp; // Filter by time (0 = no limit)
    uint32_t until_timestamp; // Filter by time (0 = no limit)
    uint16_t max_results;     // Maximum results to return
} log_query_t;

// Log statistics
typedef struct {
    uint32_t total_events;
    uint16_t indexed_events;
    uint32_t current_block;
    uint16_t current_block_entries;
    uint16_t current_block_bytes;
    uint16_t total_blocks;
    uint32_t total_bytes;
} log_stats_t;

esp_err_t log_buffer_init(void);
esp_err_t log_buffer_write(const log_entry_t *entry);
void log_buffer_write_entry(const alarm_event_t *event);
void log_buffer_maintain(void);
esp_err_t log_buffer_query(const log_query_t *query, log_entry_t *results, uint16_t max_results, uint16_t *result_count);
uint32_t log_buffer_get_event_counter(void);
esp_err_t log_buffer_export_json(cJSON *root, const log_query_t *query);
esp_err_t log_buffer_get_stats(log_stats_t *stats);

#ifdef __cplusplus
}
#endif