/*
 * ESP32 Alarm System - Config Manager
 * Configuration backup/restore, export/import
 */

#include "config_manager.h"
#include "nvs_config.h"
#include "zone_config.h"
#include "log_buffer.h"
#include "alarm_state_machine.h"
#include "esp_log.h"
#include "cJSON.h"
#include "config_master.h"
#include "../main/board_config.h"
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <dirent.h>
#include <time.h>
#include "rtc_abstraction.h"

static const char *TAG = "cfg_mgr";

static void config_manager_cleanup_old_backups(void);

#define CONFIG_BACKUP_DIR "/littlefs/config_backups"
#define CONFIG_BACKUP_PREFIX "backup_"
#define CONFIG_BACKUP_EXT ".json"

esp_err_t config_manager_init(void)
{
    ESP_LOGI(TAG, "Initializing config manager");
    
    struct stat st;
    if (stat(CONFIG_BACKUP_DIR, &st) != 0) {
        mkdir(CONFIG_BACKUP_DIR, 0755);
    }
    
    return ESP_OK;
}

esp_err_t config_manager_backup_now(void)
{
    ESP_LOGI(TAG, "Creating configuration backup");
    
    cJSON *root = cJSON_CreateObject();
    if (!root) return ESP_ERR_NO_MEM;
    
    cJSON_AddStringToObject(root, "type", "full_backup");
    cJSON_AddNumberToObject(root, "timestamp", rtc_get_unix_time());
    cJSON_AddStringToObject(root, "version", "1.0");
    cJSON_AddStringToObject(root, "target", ALARM_TARGET_NAME);
    
    // System config
    system_config_t sys_cfg;
    if (nvs_load_system_config(&sys_cfg) == ESP_OK) {
        cJSON *sys = cJSON_CreateObject();
        cJSON_AddNumberToObject(sys, "exit_delay_sec", sys_cfg.exit_delay_sec);
        cJSON_AddNumberToObject(sys, "entry_delay_sec", sys_cfg.entry_delay_sec);
        cJSON_AddNumberToObject(sys, "siren_timeout_sec", sys_cfg.siren_timeout_sec);
        cJSON_AddNumberToObject(sys, "lockout_minutes", sys_cfg.lockout_minutes);
        cJSON_AddNumberToObject(sys, "lockout_attempts", sys_cfg.lockout_attempts);
        cJSON_AddBoolToObject(sys, "auto_rearm", sys_cfg.auto_rearm);
        cJSON_AddBoolToObject(sys, "auto_unbypass", sys_cfg.auto_unbypass);
        cJSON_AddStringToObject(sys, "mqtt_broker", sys_cfg.mqtt_broker);
        cJSON_AddStringToObject(sys, "ntp_server", sys_cfg.ntp_server);
        cJSON_AddNumberToObject(sys, "timezone_offset", sys_cfg.timezone_offset);
        cJSON_AddBoolToObject(sys, "dst_enabled", sys_cfg.dst_enabled);
        cJSON_AddItemToObject(root, "system", sys);
    }
    
    // Zone configs
    zone_config_export_json(root);
    
    // Users
    cJSON *users = cJSON_CreateArray();
    for (int i = 1; i <= CONFIG_ALARM_MAX_USERS; i++) {
        user_config_t user;
        if (nvs_load_user(i, &user) == ESP_OK && user.enabled) {
            cJSON *u = cJSON_CreateObject();
            cJSON_AddNumberToObject(u, "id", user.user_id);
            cJSON_AddStringToObject(u, "name", user.name);
            cJSON_AddNumberToObject(u, "permissions", user.permissions);
            cJSON_AddNumberToObject(u, "rf_remote_id", user.rf_remote_id);
            cJSON_AddNumberToObject(u, "wiegand_card_id", user.wiegand_card_id);
            cJSON_AddBoolToObject(u, "enabled", user.enabled);
            cJSON_AddItemToArray(users, u);
        }
    }
    cJSON_AddItemToObject(root, "users", users);
    
    // RF Remotes
    cJSON *remotes = cJSON_CreateArray();
    for (int i = 1; i <= CONFIG_ALARM_MAX_RF_REMOTES; i++) {
        rf_remote_config_t remote;
        if (nvs_load_rf_remote(i, &remote) == ESP_OK && remote.enabled) {
            cJSON *r = cJSON_CreateObject();
            cJSON_AddNumberToObject(r, "id", remote.remote_id);
            cJSON_AddStringToObject(r, "name", remote.name);
            cJSON_AddNumberToObject(r, "protocol", remote.protocol);
            cJSON_AddNumberToObject(r, "user_id", remote.user_id);
            cJSON_AddBoolToObject(r, "enabled", remote.enabled);
            cJSON_AddItemToArray(remotes, r);
        }
    }
    cJSON_AddItemToObject(root, "rf_remotes", remotes);
    
    // Wiegand cards
    cJSON *cards = cJSON_CreateArray();
    for (int i = 1; i <= CONFIG_ALARM_MAX_WIEGAND_CARDS; i++) {
        wiegand_card_config_t card;
        if (nvs_load_wiegand_card(i, &card) == ESP_OK && card.enabled) {
            cJSON *c = cJSON_CreateObject();
            cJSON_AddNumberToObject(c, "id", card.card_id);
            cJSON_AddNumberToObject(c, "format", card.format);
            cJSON_AddNumberToObject(c, "facility_code", card.facility_code);
            cJSON_AddNumberToObject(c, "card_number", card.card_number);
            cJSON_AddNumberToObject(c, "user_id", card.user_id);
            cJSON_AddBoolToObject(c, "enabled", card.enabled);
            cJSON_AddBoolToObject(c, "anti_passback", card.anti_passback);
            cJSON_AddItemToArray(cards, c);
        }
    }
    cJSON_AddItemToObject(root, "wiegand_cards", cards);
    
    // Write to file
    char filename[64];
    snprintf(filename, sizeof(filename), "%s%d%s", CONFIG_BACKUP_PREFIX, 
             (int)rtc_get_unix_time(), CONFIG_BACKUP_EXT);
    
    char path[128];
    snprintf(path, sizeof(path), "%s/%s", CONFIG_BACKUP_DIR, filename);
    
    char *json_str = cJSON_Print(root);
    cJSON_Delete(root);
    
    if (!json_str) return ESP_ERR_NO_MEM;
    
    FILE *f = fopen(path, "w");
    if (!f) {
        free(json_str);
        return ESP_FAIL;
    }
    
    fprintf(f, "%s", json_str);
    fclose(f);
    free(json_str);
    
    ESP_LOGI(TAG, "Backup saved to %s", path);
    
    // Cleanup old backups
    config_manager_cleanup_old_backups();
    
    return ESP_OK;
}

static void config_manager_cleanup_old_backups(void)
{
    DIR *dir = opendir(CONFIG_BACKUP_DIR);
    if (!dir) return;
    
    struct dirent *entry;
    int count = 0;
    while ((entry = readdir(dir)) != NULL) {
        if (strncmp(entry->d_name, CONFIG_BACKUP_PREFIX, strlen(CONFIG_BACKUP_PREFIX)) == 0) {
            count++;
        }
    }
    closedir(dir);
    
    if (count <= CONFIG_ALARM_CONFIG_BACKUP_COUNT) return;
    
    // Find oldest and delete
    dir = opendir(CONFIG_BACKUP_DIR);
    if (!dir) return;
    
    time_t oldest_time = 0;
    char oldest_name[64] = {0};
    
    while ((entry = readdir(dir)) != NULL) {
        if (strncmp(entry->d_name, CONFIG_BACKUP_PREFIX, strlen(CONFIG_BACKUP_PREFIX)) == 0) {
            char *endptr;
            time_t t = strtoul(entry->d_name + strlen(CONFIG_BACKUP_PREFIX), &endptr, 10);
            if (t > 0 && (oldest_time == 0 || t < oldest_time)) {
                oldest_time = t;
                strncpy(oldest_name, entry->d_name, sizeof(oldest_name) - 1);
            }
        }
    }
    closedir(dir);
    
    if (oldest_name[0]) {
        char path[128];
        snprintf(path, sizeof(path), "%s/%s", CONFIG_BACKUP_DIR, oldest_name);
        remove(path);
        ESP_LOGI(TAG, "Deleted old backup: %s", oldest_name);
    }
}

esp_err_t config_manager_restore_latest(void)
{
    DIR *dir = opendir(CONFIG_BACKUP_DIR);
    if (!dir) return ESP_ERR_NOT_FOUND;
    
    struct dirent *entry;
    time_t newest_time = 0;
    char newest_name[64] = {0};
    
    while ((entry = readdir(dir)) != NULL) {
        if (strncmp(entry->d_name, CONFIG_BACKUP_PREFIX, strlen(CONFIG_BACKUP_PREFIX)) == 0) {
            char *endptr;
            time_t t = strtoul(entry->d_name + strlen(CONFIG_BACKUP_PREFIX), &endptr, 10);
            if (t > newest_time) {
                newest_time = t;
                strncpy(newest_name, entry->d_name, sizeof(newest_name) - 1);
            }
        }
    }
    closedir(dir);
    
    if (!newest_name[0]) return ESP_ERR_NOT_FOUND;
    
    char path[128];
    snprintf(path, sizeof(path), "%s/%s", CONFIG_BACKUP_DIR, newest_name);
    
    return config_manager_restore_from_file(path);
}

esp_err_t config_manager_restore_from_file(const char *path)
{
    if (!path) return ESP_ERR_INVALID_ARG;
    
    ESP_LOGI(TAG, "Restoring config from %s", path);
    
    FILE *f = fopen(path, "r");
    if (!f) return ESP_ERR_NOT_FOUND;
    
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    
    char *json_str = malloc(size + 1);
    if (!json_str) {
        fclose(f);
        return ESP_ERR_NO_MEM;
    }
    
    fread(json_str, 1, size, f);
    json_str[size] = '\0';
    fclose(f);
    
    cJSON *root = cJSON_Parse(json_str);
    free(json_str);
    
    if (!root) return ESP_ERR_INVALID_ARG;
    
    // Restore system config
    cJSON *sys = cJSON_GetObjectItem(root, "system");
    if (sys) {
        system_config_t sys_cfg = {0};
        sys_cfg.magic = SYSTEM_CONFIG_MAGIC;
        sys_cfg.version = SYSTEM_CONFIG_VERSION;
        
        cJSON *item = cJSON_GetObjectItem(sys, "exit_delay_sec");
        if (cJSON_IsNumber(item)) sys_cfg.exit_delay_sec = item->valueint;
        item = cJSON_GetObjectItem(sys, "entry_delay_sec");
        if (cJSON_IsNumber(item)) sys_cfg.entry_delay_sec = item->valueint;
        item = cJSON_GetObjectItem(sys, "siren_timeout_sec");
        if (cJSON_IsNumber(item)) sys_cfg.siren_timeout_sec = item->valueint;
        item = cJSON_GetObjectItem(sys, "lockout_minutes");
        if (cJSON_IsNumber(item)) sys_cfg.lockout_minutes = item->valueint;
        item = cJSON_GetObjectItem(sys, "lockout_attempts");
        if (cJSON_IsNumber(item)) sys_cfg.lockout_attempts = item->valueint;
        item = cJSON_GetObjectItem(sys, "auto_rearm");
        if (cJSON_IsBool(item)) sys_cfg.auto_rearm = cJSON_IsTrue(item);
        item = cJSON_GetObjectItem(sys, "auto_unbypass");
        if (cJSON_IsBool(item)) sys_cfg.auto_unbypass = cJSON_IsTrue(item);
        item = cJSON_GetObjectItem(sys, "mqtt_broker");
        if (cJSON_IsString(item)) strncpy(sys_cfg.mqtt_broker, item->valuestring, sizeof(sys_cfg.mqtt_broker)-1);
        item = cJSON_GetObjectItem(sys, "ntp_server");
        if (cJSON_IsString(item)) strncpy(sys_cfg.ntp_server, item->valuestring, sizeof(sys_cfg.ntp_server)-1);
        item = cJSON_GetObjectItem(sys, "timezone_offset");
        if (cJSON_IsNumber(item)) sys_cfg.timezone_offset = item->valueint;
        item = cJSON_GetObjectItem(sys, "dst_enabled");
        if (cJSON_IsBool(item)) sys_cfg.dst_enabled = cJSON_IsTrue(item);
        
        sys_cfg.crc16 = crc16_calculate((uint8_t*)&sys_cfg, sizeof(sys_cfg) - 2);
        nvs_save_system_config(&sys_cfg);
    }
    
    // Restore zones
    zone_config_import_json(root);
    
    // Restore users
    cJSON *users = cJSON_GetObjectItem(root, "users");
    if (cJSON_IsArray(users)) {
        cJSON *user_obj;
        cJSON_ArrayForEach(user_obj, users) {
            user_config_t user = {0};
            cJSON *id = cJSON_GetObjectItem(user_obj, "id");
            cJSON *name = cJSON_GetObjectItem(user_obj, "name");
            cJSON *perms = cJSON_GetObjectItem(user_obj, "permissions");
            cJSON *rf_id = cJSON_GetObjectItem(user_obj, "rf_remote_id");
            cJSON *wg_id = cJSON_GetObjectItem(user_obj, "wiegand_card_id");
            cJSON *enabled = cJSON_GetObjectItem(user_obj, "enabled");
            
            if (cJSON_IsNumber(id)) {
                user.user_id = id->valueint;
                if (cJSON_IsString(name)) strncpy(user.name, name->valuestring, sizeof(user.name)-1);
                if (cJSON_IsNumber(perms)) user.permissions = perms->valueint;
                if (cJSON_IsNumber(rf_id)) user.rf_remote_id = rf_id->valueint;
                if (cJSON_IsNumber(wg_id)) user.wiegand_card_id = wg_id->valueint;
                if (cJSON_IsBool(enabled)) user.enabled = cJSON_IsTrue(enabled);
                
                if (user.user_id > 0 && user.user_id <= CONFIG_ALARM_MAX_USERS) {
                    nvs_save_user(user.user_id, &user);
                }
            }
        }
    }
    
    // Restore RF remotes
    cJSON *remotes = cJSON_GetObjectItem(root, "rf_remotes");
    if (cJSON_IsArray(remotes)) {
        cJSON *remote_obj;
        cJSON_ArrayForEach(remote_obj, remotes) {
            rf_remote_config_t remote = {0};
            cJSON *id = cJSON_GetObjectItem(remote_obj, "id");
            cJSON *name = cJSON_GetObjectItem(remote_obj, "name");
            cJSON *proto = cJSON_GetObjectItem(remote_obj, "protocol");
            cJSON *user_id = cJSON_GetObjectItem(remote_obj, "user_id");
            cJSON *enabled = cJSON_GetObjectItem(remote_obj, "enabled");
            
            if (cJSON_IsNumber(id)) {
                remote.remote_id = id->valueint;
                if (cJSON_IsString(name)) strncpy(remote.name, name->valuestring, sizeof(remote.name)-1);
                if (cJSON_IsNumber(proto)) remote.protocol = proto->valueint;
                if (cJSON_IsNumber(user_id)) remote.user_id = user_id->valueint;
                if (cJSON_IsBool(enabled)) remote.enabled = cJSON_IsTrue(enabled);
                
                if (remote.remote_id > 0 && remote.remote_id <= CONFIG_ALARM_MAX_RF_REMOTES) {
                    nvs_save_rf_remote(remote.remote_id, &remote);
                }
            }
        }
    }
    
    // Restore Wiegand cards
    cJSON *cards = cJSON_GetObjectItem(root, "wiegand_cards");
    if (cJSON_IsArray(cards)) {
        cJSON *card_obj;
        cJSON_ArrayForEach(card_obj, cards) {
            wiegand_card_config_t card = {0};
            cJSON *id = cJSON_GetObjectItem(card_obj, "id");
            cJSON *format = cJSON_GetObjectItem(card_obj, "format");
            cJSON *fac = cJSON_GetObjectItem(card_obj, "facility_code");
            cJSON *num = cJSON_GetObjectItem(card_obj, "card_number");
            cJSON *user_id = cJSON_GetObjectItem(card_obj, "user_id");
            cJSON *enabled = cJSON_GetObjectItem(card_obj, "enabled");
            cJSON *apb = cJSON_GetObjectItem(card_obj, "anti_passback");
            
            if (cJSON_IsNumber(id)) {
                card.card_id = id->valueint;
                if (cJSON_IsNumber(format)) card.format = format->valueint;
                if (cJSON_IsNumber(fac)) card.facility_code = fac->valueint;
                if (cJSON_IsNumber(num)) card.card_number = num->valueint;
                if (cJSON_IsNumber(user_id)) card.user_id = user_id->valueint;
                if (cJSON_IsBool(enabled)) card.enabled = cJSON_IsTrue(enabled);
                if (cJSON_IsBool(apb)) card.anti_passback = cJSON_IsTrue(apb);
                
                if (card.card_id > 0 && card.card_id <= CONFIG_ALARM_MAX_WIEGAND_CARDS) {
                    nvs_save_wiegand_card(card.card_id, &card);
                }
            }
        }
    }
    
    cJSON_Delete(root);
    
    ESP_LOGI(TAG, "Configuration restored successfully");
    return ESP_OK;
}

esp_err_t config_manager_list_backups(cJSON *root)
{
    if (!root) return ESP_ERR_INVALID_ARG;
    
    DIR *dir = opendir(CONFIG_BACKUP_DIR);
    if (!dir) return ESP_OK;
    
    cJSON *backups = cJSON_CreateArray();
    struct dirent *entry;
    while ((entry = readdir(dir)) != NULL) {
            if (strncmp(entry->d_name, CONFIG_BACKUP_PREFIX, strlen(CONFIG_BACKUP_PREFIX)) == 0) {
                char path[512];
                snprintf(path, sizeof(path), "%s/%s", CONFIG_BACKUP_DIR, entry->d_name);
                struct stat st;
                if (stat(path, &st) == 0) {
                cJSON *b = cJSON_CreateObject();
                cJSON_AddStringToObject(b, "filename", entry->d_name);
                cJSON_AddNumberToObject(b, "size", st.st_size);
                cJSON_AddNumberToObject(b, "modified", st.st_mtime);
                cJSON_AddItemToArray(backups, b);
            }
        }
    }
    closedir(dir);
    
    cJSON_AddItemToObject(root, "backups", backups);
    return ESP_OK;
}

void config_manager_periodic_backup(void)
{
    // Called periodically from storage task
    // Could implement auto-backup on config change
}