/*
 * ESP32 Alarm System - Circular Log Buffer
 * SPIFFS-based event logging with RAM index
 */

#include "log_buffer.h"
#include "esp_log.h"
#include "esp_spiffs.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include <string.h>
#include <sys/stat.h>
#include "config_master.h"
#include <dirent.h>

static const char *TAG = "log_buf";

// Forward declarations
static void log_buffer_load_index(void);
static void log_buffer_save_index(void);
static void log_buffer_find_current_block(void);
static void log_buffer_create_new_block(void);
static void log_buffer_rotate_if_needed(void);
static void log_buffer_remove_block_from_index(uint32_t block_num);
static void log_buffer_finalize_current_block(void);

// Log configuration
#define LOG_BASE_PATH "/littlefs/logs"
#define LOG_BLOCK_PREFIX "evt_"
#define LOG_INDEX_FILE "index.bin"
#define LOG_MAGIC 0x4C4F4742 // "LOGB"
#define LOG_VERSION 1

// In-memory index entry
typedef struct {
    uint32_t timestamp;
    uint16_t event_counter;
    uint8_t type;
    uint8_t zone_id;
    uint8_t user_id;
    uint32_t block_num;
    uint16_t offset;
    uint16_t length;
} log_index_entry_t;

// Log block header (on disk)
typedef struct {
    uint32_t magic;
    uint16_t version;
    uint16_t entry_count;
    uint32_t first_timestamp;
    uint32_t last_timestamp;
    uint16_t crc16;
} log_block_header_t;

// Context
static struct {
    bool initialized;
    SemaphoreHandle_t mutex;
    log_index_entry_t *index;
    uint16_t index_size;
    uint16_t index_capacity;
    uint16_t index_head;  // Oldest entry
    uint16_t index_tail;  // Newest entry + 1
    uint32_t event_counter;
    uint32_t current_block;
    uint16_t current_block_offset;
    uint16_t current_block_entries;
    FILE *current_block_file;
} s_ctx = {0};

esp_err_t log_buffer_init(void)
{
    ESP_LOGI(TAG, "Initializing log buffer");

    s_ctx.mutex = xSemaphoreCreateMutex();
    if (!s_ctx.mutex) {
        ESP_LOGE(TAG, "Failed to create mutex");
        return ESP_FAIL;
    }

    // Allocate index (CONFIG_ALARM_LOG_INDEX_CACHE_SIZE entries)
    s_ctx.index_capacity = CONFIG_ALARM_LOG_INDEX_CACHE_SIZE;
    s_ctx.index = calloc(s_ctx.index_capacity, sizeof(log_index_entry_t));
    if (!s_ctx.index) {
        ESP_LOGE(TAG, "Failed to allocate index");
        return ESP_ERR_NO_MEM;
    }

    // Mount SPIFFS if not already mounted
    esp_vfs_spiffs_conf_t conf = {
        .base_path = "/littlefs",
        .partition_label = "littlefs",
        .max_files = 10,
        .format_if_mount_failed = true,
    };
    esp_err_t ret = esp_vfs_spiffs_register(&conf);
    if (ret != ESP_OK && ret != ESP_ERR_INVALID_STATE) {
        ESP_LOGE(TAG, "Failed to mount SPIFFS: %s", esp_err_to_name(ret));
        return ret;
    }

    // Create log directory
    struct stat st;
    if (stat(LOG_BASE_PATH, &st) != 0) {
        mkdir(LOG_BASE_PATH, 0755);
    }

    // Load existing index
    log_buffer_load_index();

    // Find current block to append to
    log_buffer_find_current_block();

    s_ctx.initialized = true;
    ESP_LOGI(TAG, "Log buffer initialized, blocks: %lu, index entries: %d", 
             s_ctx.current_block, s_ctx.index_size);
    return ESP_OK;
}

static void log_buffer_load_index(void)
{
    char path[128];
    snprintf(path, sizeof(path), "%s/%s", LOG_BASE_PATH, LOG_INDEX_FILE);
    
    FILE *f = fopen(path, "rb");
    if (!f) return;

    // Read index header
    uint32_t magic;
    uint16_t version, count;
    if (fread(&magic, 4, 1, f) != 1 || magic != LOG_MAGIC) {
        fclose(f);
        return;
    }
    fread(&version, 2, 1, f);
    fread(&count, 2, 1, f);
    fread(&s_ctx.event_counter, 4, 1, f);

    // Read entries
    uint16_t to_read = (count < s_ctx.index_capacity) ? count : s_ctx.index_capacity;
    if (fread(s_ctx.index, sizeof(log_index_entry_t), to_read, f) == to_read) {
        s_ctx.index_size = to_read;
        s_ctx.index_head = 0;
        s_ctx.index_tail = to_read;
    }

    fclose(f);
    ESP_LOGI(TAG, "Loaded log index: %d entries, event counter: %lu", 
             s_ctx.index_size, s_ctx.event_counter);
}

static void log_buffer_save_index(void)
{
    char path[128];
    snprintf(path, sizeof(path), "%s/%s", LOG_BASE_PATH, LOG_INDEX_FILE);
    
    FILE *f = fopen(path, "wb");
    if (!f) return;

    uint32_t magic = LOG_MAGIC;
    uint16_t version = LOG_VERSION;
    uint16_t count = s_ctx.index_size;
    
    fwrite(&magic, 4, 1, f);
    fwrite(&version, 2, 1, f);
    fwrite(&count, 2, 1, f);
    fwrite(&s_ctx.event_counter, 4, 1, f);
    fwrite(s_ctx.index, sizeof(log_index_entry_t), s_ctx.index_size, f);

    fclose(f);
}

static void log_buffer_find_current_block(void)
{
    // Find highest numbered block file
    DIR *dir = opendir(LOG_BASE_PATH);
    if (!dir) {
        s_ctx.current_block = 0;
        return;
    }

    uint32_t max_block = 0;
    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL) {
        if (strncmp(entry->d_name, LOG_BLOCK_PREFIX, strlen(LOG_BLOCK_PREFIX)) == 0) {
            uint32_t block_num = strtoul(entry->d_name + strlen(LOG_BLOCK_PREFIX), NULL, 10);
            if (block_num > max_block) max_block = block_num;
        }
    }
    closedir(dir);

    s_ctx.current_block = max_block;
    s_ctx.current_block_offset = 0;
    s_ctx.current_block_entries = 0;

    if (max_block > 0) {
        // Open current block for appending
        char path[128];
        snprintf(path, sizeof(path), "%s/%s%lu.bin", LOG_BASE_PATH, LOG_BLOCK_PREFIX, max_block);
        
        FILE *f = fopen(path, "rb");
        if (f) {
            // Read header to get current offset
            log_block_header_t header;
            if (fread(&header, sizeof(header), 1, f) == 1) {
                fseek(f, 0, SEEK_END);
                s_ctx.current_block_offset = ftell(f);
                s_ctx.current_block_entries = header.entry_count;
            }
            fclose(f);
        }
        
        s_ctx.current_block_file = fopen(path, "ab");
    }

    if (max_block == 0) {
        // Create first block
        log_buffer_create_new_block();
    }
}

static void log_buffer_create_new_block(void)
{
    s_ctx.current_block++;
    s_ctx.current_block_offset = 0;
    s_ctx.current_block_entries = 0;

    char path[128];
    snprintf(path, sizeof(path), "%s/%s%lu.bin", LOG_BASE_PATH, LOG_BLOCK_PREFIX, s_ctx.current_block);

    if (s_ctx.current_block_file) {
        fclose(s_ctx.current_block_file);
    }
    s_ctx.current_block_file = fopen(path, "wb");
    
    if (s_ctx.current_block_file) {
        // Write header (placeholder, will update on close/maintain)
        log_block_header_t header = {
            .magic = LOG_MAGIC,
            .version = LOG_VERSION,
            .entry_count = 0,
            .first_timestamp = 0,
            .last_timestamp = 0,
            .crc16 = 0
        };
        fwrite(&header, sizeof(header), 1, s_ctx.current_block_file);
        s_ctx.current_block_offset = sizeof(header);
        
        ESP_LOGD(TAG, "Created new log block %lu", s_ctx.current_block);
    }

    // Check if we need to rotate (delete oldest block)
    log_buffer_rotate_if_needed();
}

static void log_buffer_rotate_if_needed(void)
{
    // Max blocks = CONFIG_ALARM_LOG_SIZE_KB * 1024 / CONFIG_ALARM_LOG_BLOCK_SIZE
    uint16_t max_blocks = (CONFIG_ALARM_LOG_SIZE_KB * 1024) / CONFIG_ALARM_LOG_BLOCK_SIZE;
    if (max_blocks < 1) max_blocks = 1;

    // Count existing blocks
    DIR *dir = opendir(LOG_BASE_PATH);
    if (!dir) return;

    uint16_t block_count = 0;
    uint32_t oldest_block = 0;
    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL) {
        if (strncmp(entry->d_name, LOG_BLOCK_PREFIX, strlen(LOG_BLOCK_PREFIX)) == 0) {
            block_count++;
            uint32_t block_num = strtoul(entry->d_name + strlen(LOG_BLOCK_PREFIX), NULL, 10);
            if (oldest_block == 0 || block_num < oldest_block) {
                oldest_block = block_num;
            }
        }
    }
    closedir(dir);

    // Delete oldest if over limit
    while (block_count >= max_blocks && oldest_block > 0) {
        char path[128];
        snprintf(path, sizeof(path), "%s/%s%lu.bin", LOG_BASE_PATH, LOG_BLOCK_PREFIX, oldest_block);
        remove(path);
        
        // Update index - remove entries from this block
        log_buffer_remove_block_from_index(oldest_block);
        
        block_count--;
        
        // Find next oldest
        dir = opendir(LOG_BASE_PATH);
        oldest_block = 0;
        while ((entry = readdir(dir)) != NULL) {
            if (strncmp(entry->d_name, LOG_BLOCK_PREFIX, strlen(LOG_BLOCK_PREFIX)) == 0) {
                uint32_t block_num = strtoul(entry->d_name + strlen(LOG_BLOCK_PREFIX), NULL, 10);
                if (oldest_block == 0 || block_num < oldest_block) {
                    oldest_block = block_num;
                }
            }
        }
        closedir(dir);
        
        ESP_LOGI(TAG, "Rotated out log block %lu", oldest_block);
    }
}

static void log_buffer_remove_block_from_index(uint32_t block_num)
{
    // Remove all index entries belonging to this block
    uint16_t new_size = 0;
    for (uint16_t i = 0; i < s_ctx.index_size; i++) {
        if (s_ctx.index[i].block_num != block_num) {
            if (new_size != i) {
                s_ctx.index[new_size] = s_ctx.index[i];
            }
            new_size++;
        }
    }
    s_ctx.index_size = new_size;
    s_ctx.index_tail = new_size;
}

esp_err_t log_buffer_write(const log_entry_t *entry)
{
    if (!s_ctx.initialized || !entry) return ESP_ERR_INVALID_STATE;

    if (xSemaphoreTake(s_ctx.mutex, pdMS_TO_TICKS(100)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }

    // Serialize entry to binary
    uint8_t buffer[128];
    uint16_t offset = 0;
    
    // Write fields (compact binary format)
    memcpy(buffer + offset, &entry->timestamp, 4); offset += 4;
    memcpy(buffer + offset, &entry->event_counter, 2); offset += 2;
    buffer[offset++] = entry->type;
    buffer[offset++] = entry->zone_id;
    buffer[offset++] = entry->user_id;
    memcpy(buffer + offset, &entry->data, 4); offset += 4;
    memcpy(buffer + offset, &entry->value, 4); offset += 4;
    
    uint16_t entry_len = offset;

    // Check if we need new block
    if (s_ctx.current_block_offset + entry_len > CONFIG_ALARM_LOG_BLOCK_SIZE) {
        log_buffer_finalize_current_block();
        log_buffer_create_new_block();
    }

    // Write to current block
    if (s_ctx.current_block_file) {
        size_t written = fwrite(buffer, 1, entry_len, s_ctx.current_block_file);
        if (written != entry_len) {
            xSemaphoreGive(s_ctx.mutex);
            return ESP_FAIL;
        }
        fflush(s_ctx.current_block_file);
        s_ctx.current_block_offset += entry_len;
        s_ctx.current_block_entries++;
    }

    // Add to index
    if (s_ctx.index_size < s_ctx.index_capacity) {
        s_ctx.index[s_ctx.index_tail] = (log_index_entry_t){
            .timestamp = entry->timestamp,
            .event_counter = entry->event_counter,
            .type = entry->type,
            .zone_id = entry->zone_id,
            .user_id = entry->user_id,
            .block_num = s_ctx.current_block,
            .offset = s_ctx.current_block_offset - entry_len,
            .length = entry_len
        };
        s_ctx.index_tail = (s_ctx.index_tail + 1) % s_ctx.index_capacity;
        s_ctx.index_size++;
    } else {
        // Index full, overwrite oldest
        s_ctx.index[s_ctx.index_head] = (log_index_entry_t){
            .timestamp = entry->timestamp,
            .event_counter = entry->event_counter,
            .type = entry->type,
            .zone_id = entry->zone_id,
            .user_id = entry->user_id,
            .block_num = s_ctx.current_block,
            .offset = s_ctx.current_block_offset - entry_len,
            .length = entry_len
        };
        s_ctx.index_head = (s_ctx.index_head + 1) % s_ctx.index_capacity;
        s_ctx.index_tail = (s_ctx.index_tail + 1) % s_ctx.index_capacity;
    }

    s_ctx.event_counter++;

    xSemaphoreGive(s_ctx.mutex);
    return ESP_OK;
}

void log_buffer_write_entry(const alarm_event_t *event)
{
    if (!event) return;
    
    log_entry_t entry = {
        .timestamp = event->timestamp,
        .event_counter = event->event_counter ? event->event_counter : s_ctx.event_counter,
        .type = event->type,
        .zone_id = event->zone_id,
        .user_id = event->user_id,
        .data = event->data,
        .value = event->value
    };
    
    log_buffer_write(&entry);
}

static void log_buffer_finalize_current_block(void)
{
    if (s_ctx.current_block_file) {
        // Update header with final values
        fseek(s_ctx.current_block_file, 0, SEEK_SET);
        
        // Find first timestamp in this block
        uint32_t first_ts = 0;
        for (uint16_t i = 0; i < s_ctx.index_size; i++) {
            if (s_ctx.index[i].block_num == s_ctx.current_block) {
                first_ts = s_ctx.index[i].timestamp;
                break;
            }
        }
        
        log_block_header_t header = {
            .magic = LOG_MAGIC,
            .version = LOG_VERSION,
            .entry_count = s_ctx.current_block_entries,
            .first_timestamp = first_ts,
            .last_timestamp = s_ctx.index_size > 0 ? s_ctx.index[(s_ctx.index_tail - 1 + s_ctx.index_capacity) % s_ctx.index_capacity].timestamp : 0,
            .crc16 = 0 // Would calculate CRC of block data
        };
        fwrite(&header, sizeof(header), 1, s_ctx.current_block_file);
        fclose(s_ctx.current_block_file);
        s_ctx.current_block_file = NULL;
    }
}

void log_buffer_maintain(void)
{
    if (!s_ctx.initialized) return;

    if (xSemaphoreTake(s_ctx.mutex, pdMS_TO_TICKS(1000)) != pdTRUE) {
        return;
    }

    // Finalize current block periodically
    if (s_ctx.current_block_file && s_ctx.current_block_entries > 0) {
        log_buffer_finalize_current_block();
        // Reopen for append
        char path[128];
        snprintf(path, sizeof(path), "%s/%s%lu.bin", LOG_BASE_PATH, LOG_BLOCK_PREFIX, s_ctx.current_block);
        s_ctx.current_block_file = fopen(path, "ab");
        if (s_ctx.current_block_file) {
            fseek(s_ctx.current_block_file, s_ctx.current_block_offset, SEEK_SET);
        }
    }

    // Save index
    log_buffer_save_index();

    xSemaphoreGive(s_ctx.mutex);
}

esp_err_t log_buffer_query(const log_query_t *query, log_entry_t *results, uint16_t max_results, uint16_t *result_count)
{
    if (!s_ctx.initialized || !query || !results || !result_count) {
        return ESP_ERR_INVALID_ARG;
    }

    if (xSemaphoreTake(s_ctx.mutex, pdMS_TO_TICKS(100)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }

    uint16_t count = 0;
    
    // Search index (newest first)
    for (int16_t i = (int16_t)s_ctx.index_size - 1; i >= 0 && count < max_results; i--) {
        uint16_t idx = (s_ctx.index_head + i) % s_ctx.index_capacity;
        log_index_entry_t *idx_entry = &s_ctx.index[idx];
        
        // Apply filters
        if (query->type_mask && !(query->type_mask & (1 << idx_entry->type))) continue;
        if (query->zone_id && idx_entry->zone_id != query->zone_id) continue;
        if (query->user_id && idx_entry->user_id != query->user_id) continue;
        if (query->since_timestamp && idx_entry->timestamp < query->since_timestamp) continue;
        if (query->until_timestamp && idx_entry->timestamp > query->until_timestamp) continue;
        
        // Read full entry from disk
        char path[128];
        snprintf(path, sizeof(path), "%s/%s%lu.bin", LOG_BASE_PATH, LOG_BLOCK_PREFIX, idx_entry->block_num);
        
        FILE *f = fopen(path, "rb");
        if (!f) continue;
        
        fseek(f, idx_entry->offset, SEEK_SET);
        uint8_t buffer[128];
        if (fread(buffer, 1, idx_entry->length, f) == idx_entry->length) {
            // Deserialize
            uint16_t off = 0;
            memcpy(&results[count].timestamp, buffer + off, 4); off += 4;
            memcpy(&results[count].event_counter, buffer + off, 2); off += 2;
            results[count].type = buffer[off++];
            results[count].zone_id = buffer[off++];
            results[count].user_id = buffer[off++];
            memcpy(&results[count].data, buffer + off, 4); off += 4;
            memcpy(&results[count].value, buffer + off, 4); off += 4;
            count++;
        }
        fclose(f);
    }

    *result_count = count;
    xSemaphoreGive(s_ctx.mutex);
    return ESP_OK;
}

uint32_t log_buffer_get_event_counter(void)
{
    return s_ctx.event_counter;
}

esp_err_t log_buffer_export_json(cJSON *root, const log_query_t *query)
{
    if (!root) return ESP_ERR_INVALID_ARG;
    
    log_query_t q = query ? *query : (log_query_t){0};
    q.max_results = 10000; // Large number for export
    
    log_entry_t *entries = malloc(q.max_results * sizeof(log_entry_t));
    if (!entries) return ESP_ERR_NO_MEM;
    
    uint16_t count = 0;
    esp_err_t ret = log_buffer_query(&q, entries, q.max_results, &count);
    if (ret != ESP_OK) {
        free(entries);
        return ret;
    }
    
    cJSON *events = cJSON_CreateArray();
    for (uint16_t i = 0; i < count; i++) {
        cJSON *evt = cJSON_CreateObject();
        cJSON_AddNumberToObject(evt, "timestamp", entries[i].timestamp);
        cJSON_AddNumberToObject(evt, "counter", entries[i].event_counter);
        cJSON_AddNumberToObject(evt, "type", entries[i].type);
        cJSON_AddNumberToObject(evt, "zone", entries[i].zone_id);
        cJSON_AddNumberToObject(evt, "user", entries[i].user_id);
        cJSON_AddNumberToObject(evt, "data", entries[i].data);
        cJSON_AddNumberToObject(evt, "value", entries[i].value);
        cJSON_AddItemToArray(events, evt);
    }
    cJSON_AddItemToObject(root, "events", events);
    
    free(entries);
    return ESP_OK;
}

esp_err_t log_buffer_get_stats(log_stats_t *stats)
{
    if (!stats) return ESP_ERR_INVALID_ARG;
    
    if (xSemaphoreTake(s_ctx.mutex, pdMS_TO_TICKS(100)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    
    stats->total_events = s_ctx.event_counter;
    stats->indexed_events = s_ctx.index_size;
    stats->current_block = s_ctx.current_block;
    stats->current_block_entries = s_ctx.current_block_entries;
    stats->current_block_bytes = s_ctx.current_block_offset;
    
    // Count blocks on disk
    DIR *dir = opendir(LOG_BASE_PATH);
    uint16_t blocks = 0;
    uint32_t total_bytes = 0;
    if (dir) {
        struct dirent *entry;
        while ((entry = readdir(dir)) != NULL) {
            if (strncmp(entry->d_name, LOG_BLOCK_PREFIX, strlen(LOG_BLOCK_PREFIX)) == 0) {
                blocks++;
                char path[512];
                snprintf(path, sizeof(path), "%s/%s", LOG_BASE_PATH, entry->d_name);
                struct stat st;
                if (stat(path, &st) == 0) total_bytes += st.st_size;
            }
        }
        closedir(dir);
    }
    stats->total_blocks = blocks;
    stats->total_bytes = total_bytes;
    
    xSemaphoreGive(s_ctx.mutex);
    return ESP_OK;
}