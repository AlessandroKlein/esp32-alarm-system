/*
 * ESP32 Alarm System - Main Entry Point
 * Dual-core architecture: Core 1 (Alarm Critical), Core 0 (Network/Storage)
 */

#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_system.h"
#include "esp_log.h"
#include "esp_err.h"
#include "nvs_flash.h"
#include "esp_timer.h"
#include "driver/gpio.h"
#include "esp_task_wdt.h"

#include "alarm_state_machine.h"
#include "zone_manager.h"
#include "nvs_config.h"
#include "log_buffer.h"
#include "rtc_abstraction.h"
#include "power_monitor.h"
#include "web_server.h"
#include "mqtt_ha.h"
#include "expansor_spi.h"
#include "can_bus.h"
#include "rs485_modbus.h"
#include "rf_433.h"
#include "wiegand.h"
#include "ethernet.h"
#include "security.h"
#include "board_config.h"
#include "mqtt_ha.h"
#include "config_manager.h"
#include "config_master.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "nvs_config.h"
#include "api_handlers.h"
#include "esp_spiffs.h"

static const char *TAG = "app_main";

// Inter-core queues
QueueHandle_t g_alarm_event_queue = NULL;      // Core 1 -> Core 0: zone events, state changes
QueueHandle_t g_config_change_queue = NULL;    // Core 0 -> Core 1: config updates
QueueHandle_t g_log_queue = NULL;              // Core 1 -> Core 0: log entries

// Core handles
static TaskHandle_t s_core1_alarm_task = NULL;
static TaskHandle_t s_core1_sensor_poll_task = NULL;
static TaskHandle_t s_core1_watchdog_task = NULL;
static TaskHandle_t s_core0_network_task = NULL;
static TaskHandle_t s_core0_web_server_task = NULL;
static TaskHandle_t s_core0_storage_task = NULL;
static TaskHandle_t s_core0_rtc_sync_task = NULL;

// System state
alarm_state_t g_alarm_state = STATE_DISARMED;
SemaphoreHandle_t g_alarm_state_mutex = NULL;

esp_err_t core1_task_init(void);
esp_err_t core0_task_init(void);
void core1_alarm_task(void *pvParameters);
void core1_sensor_poll_task(void *pvParameters);
void core1_watchdog_task(void *pvParameters);
void core0_network_task(void *pvParameters);
void core0_web_server_task(void *pvParameters);
void core0_storage_task(void *pvParameters);
void core0_rtc_sync_task(void *pvParameters);
static bool s_eth_connected;
static bool s_wifi_connected;
static bool s_ap_mode;
static bool s_ap_started;
static esp_netif_t *s_wifi_netif;
static int s_wifi_retry_count;
static bool wifi_stack_init;
static esp_err_t wifi_sta_connect_from_nvs(void);
static void network_priority_loop(void);

void app_main(void)
{
    // Task watchdog already initialized by ESP-IDF core; no need to re-init
    // to avoid "TWDT already initialized" warning

    s_ap_started = false;
    ESP_LOGI(TAG, "Starting ESP32 Alarm System");
    ESP_LOGI(TAG, "IDF Version: %s", esp_get_idf_version());
    ESP_LOGI(TAG, "Chip: %s", CONFIG_IDF_TARGET);
    ESP_LOGI(TAG, "Free Heap: %zu bytes", esp_get_free_heap_size());

    // Initialize NVS
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "NVS partition truncated, erasing...");
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // Create inter-core queues
    g_alarm_event_queue = xQueueCreate(32, sizeof(alarm_event_t));
    g_config_change_queue = xQueueCreate(16, sizeof(config_change_t));
    g_log_queue = xQueueCreate(64, sizeof(log_entry_t));
    
    if (!g_alarm_event_queue || !g_config_change_queue || !g_log_queue) {
        ESP_LOGE(TAG, "Failed to create inter-core queues");
        abort();
    }

    // Create mutex for alarm state
    g_alarm_state_mutex = xSemaphoreCreateMutex();
    if (!g_alarm_state_mutex) {
        ESP_LOGE(TAG, "Failed to create alarm state mutex");
        abort();
    }

    // Task Watchdog is already initialized by ESP-IDF (CONFIG_ESP_TASK_WDT_INIT=y)
    // Just subscribe idle tasks
    esp_task_wdt_add(xTaskGetIdleTaskHandleForCPU(0));
    esp_task_wdt_add(xTaskGetIdleTaskHandleForCPU(1));

    // Initialize storage (NVS + LittleFS)
    ESP_ERROR_CHECK(nvs_config_init());
    ESP_ERROR_CHECK(log_buffer_init());

    /* Montar LittleFS para leer archivo .env */
    esp_vfs_spiffs_conf_t spiffs_conf = {
        .base_path = "/littlefs",
        .partition_label = "littlefs",
        .max_files = 5,
        .format_if_mount_failed = true,
    };
    esp_err_t spiffs_ret = esp_vfs_spiffs_register(&spiffs_conf);
    if (spiffs_ret == ESP_OK) {
        ESP_LOGI(TAG, "LittleFS montado correctamente");
    } else if (spiffs_ret == ESP_ERR_INVALID_STATE) {
        ESP_LOGI(TAG, "LittleFS ya estaba montado");
    } else {
        ESP_LOGE(TAG, "Error montando LittleFS: %s", esp_err_to_name(spiffs_ret));
    }

    /* Cargar credenciales WiFi desde .env si existen (para conexión automática) */
    esp_err_t env_ret = web_config_load_wifi_from_env();
    if (env_ret == ESP_OK) {
        ESP_LOGI(TAG, "Credenciales WiFi cargadas desde .env");
    } else {
        ESP_LOGI(TAG, "No hay .env o credenciales ya en NVS, intentando NVS...");
    }

    // Crear usuario administrador por defecto si no existen usuarios, o actualizar permisos
    user_config_t chk_user;
    if (nvs_load_user(1, &chk_user) != ESP_OK) {
        user_config_t admin = {0};
        admin.user_id = 1;
        strncpy(admin.name, "admin", sizeof(admin.name) - 1);
        admin.permissions = 0x3F; // todos los permisos: desarmar+armar+bypass+config+admin (bit 5 = admin)
        admin.enabled = true;
        admin.created_at = rtc_get_unix_time();
        nvs_save_user(1, &admin);
        ESP_LOGI(TAG, "Usuario administrador por defecto creado (id=1, name=admin)");
    } else if ((chk_user.permissions & 0x20) == 0) {
        // Update admin user to include admin permission (bit 5)
        chk_user.permissions |= 0x20;
        nvs_save_user(1, &chk_user);
        ESP_LOGI(TAG, "Usuario administrador actualizado con permiso admin (bit 5)");
    }

    // Load saved alarm state from NVS
    alarm_state_t saved_state;
    if (nvs_load_alarm_state(&saved_state) == ESP_OK) {
        g_alarm_state = saved_state;
        ESP_LOGI(TAG, "Restored alarm state: %d", g_alarm_state);
    } else {
        ESP_LOGW(TAG, "No saved state found, starting DISARMED");
        g_alarm_state = STATE_DISARMED;
    }

    // Initialize RTC
    ESP_ERROR_CHECK(rtc_driver_init());

    // Set boot time for uptime calculation in web API
    api_set_boot_time(rtc_get_unix_time());
    
    // Initialize power monitoring
    ESP_ERROR_CHECK(power_monitor_init());

    // Initialize expansor SPI
    ESP_ERROR_CHECK(expansor_spi_init());

    // Initialize I2C expansors if enabled
#if CONFIG_ALARM_USE_EXPANSOR_ADS1115
    // ADS1115 is initialized on first use via expansor_ads1115_init()
    // But we can initialize it here if we know the device ID and address
    // For now, the driver initializes I2C bus on first init call
    ESP_LOGI(TAG, "ADS1115 I2C ADC support enabled");
#endif

#if CONFIG_ALARM_USE_EXPANSOR_MCP23017
    ESP_LOGI(TAG, "MCP23017 I2C GPIO support enabled");
#endif

#if CONFIG_ALARM_USE_EXPANSOR_PCF8575
    ESP_LOGI(TAG, "PCF8575 I2C GPIO support enabled");
#endif

    // Initialize sensor interface (zones)
    ESP_ERROR_CHECK(zone_manager_init());

    // Initialize communication protocols
#if CONFIG_ALARM_HAS_CAN
    ESP_ERROR_CHECK(can_bus_init());
#endif

#if CONFIG_ALARM_HAS_RS485
    ESP_ERROR_CHECK(rs485_modbus_init());
#endif

#if CONFIG_ALARM_HAS_RF
    ESP_ERROR_CHECK(rf_433_init());
#endif

#if CONFIG_ALARM_HAS_WIEGAND
    ESP_ERROR_CHECK(wiegand_init());
#endif

    // Initialize security & resilience modules
#if CONFIG_ALARM_USE_TAMPER_SWITCH
    ESP_ERROR_CHECK(tamper_switch_init());
#endif

#if CONFIG_ALARM_USE_HW_WATCHDOG
    ESP_ERROR_CHECK(hw_watchdog_init());
#endif

#if CONFIG_ALARM_USE_CELLULAR
    ESP_ERROR_CHECK(cellular_init());
#endif

#if CONFIG_ALARM_USE_RTC_BATTERY_BACKUP
    ESP_ERROR_CHECK(rtc_battery_backup_init());
#endif

#if CONFIG_ALARM_USE_STATE_PERSISTENCE
    if (alarm_state_persist_load() != ESP_OK) {
        ESP_LOGW(TAG, "No saved alarm state found, starting fresh");
    }
#endif

    // Initialize alarm state machine
    ESP_ERROR_CHECK(alarm_state_machine_init());

    // Start Core 1 tasks (Alarm Critical - App Core)
    ESP_ERROR_CHECK(core1_task_init());

    // Start Core 0 tasks (Network/Storage - Pro Core)
    ESP_ERROR_CHECK(core0_task_init());

    ESP_LOGI(TAG, "All tasks started. System ready.");

    // Start Access Point if Wi-Fi AP mode is configured
#if CONFIG_ALARM_USE_WIFI_MODE_AP || CONFIG_ALARM_USE_WIFI_MODE_AP_STA
    web_config_start_ap(CONFIG_ALARM_WEB_AP_SSID, CONFIG_ALARM_WEB_AP_PASSWORD,
                        CONFIG_ALARM_WEB_AP_CHANNEL);
#endif

    TickType_t last_wake = xTaskGetTickCount();
    const TickType_t period = pdMS_TO_TICKS(1000);

    while (1) {
        // Feed hardware watchdog
#if CONFIG_ALARM_USE_HW_WATCHDOG
        hw_watchdog_feed();
#endif

        // Check tamper switch
#if CONFIG_ALARM_USE_TAMPER_SWITCH
        if (tamper_switch_is_triggered()) {
            tamper_event_t te = tamper_switch_get_event();
            ESP_LOGE(TAG, "TAMPER DETECTED: %d", te);
            // Trigger 24h zone alarm via state machine
            alarm_event_t event = {
                .timestamp = rtc_get_unix_time(),
                .event_counter = log_buffer_get_event_counter(),
                .type = EVENT_ZONE_TAMPER,
                .zone_id = 0,
                .user_id = 0,
                .data = (uint32_t)te,
                .value = 1
            };
            xQueueSend(g_alarm_event_queue, &event, 0);
        }
#endif

        // Process cellular incoming commands
#if CONFIG_ALARM_USE_CELLULAR
        cellular_process_incoming();
#endif

        // Periodic state persistence
#if CONFIG_ALARM_USE_STATE_PERSISTENCE
        static uint32_t last_persist = 0;
        uint32_t now = rtc_get_unix_time();
        if (now - last_persist > 300) { // every 5 minutes
            alarm_state_persist_save();
            last_persist = now;
        }
#endif

        vTaskDelayUntil(&last_wake, period);
    }
}

esp_err_t core1_task_init(void)
{
    BaseType_t ret;

#if CONFIG_ALARM_HAS_ALARM_CORE
    // Alarm Task - Highest priority on Core 1
    ret = xTaskCreatePinnedToCore(
        core1_alarm_task,
        "alarm_task",
        8192,
        NULL,
        configMAX_PRIORITIES - 1,
        &s_core1_alarm_task,
        1  // Core 1 (App Core)
    );
    if (ret != pdPASS) {
        ESP_LOGE(TAG, "Failed to create alarm_task");
        return ESP_FAIL;
    }
    esp_task_wdt_add(s_core1_alarm_task);
#endif

#if CONFIG_ALARM_HAS_SENSOR_INTERFACE
    // Sensor Poll Task - High priority on Core 1
    ret = xTaskCreatePinnedToCore(
        core1_sensor_poll_task,
        "sensor_poll",
        6144,
        NULL,
        configMAX_PRIORITIES - 2,
        &s_core1_sensor_poll_task,
        1
    );
    if (ret != pdPASS) {
        ESP_LOGE(TAG, "Failed to create sensor_poll_task");
        return ESP_FAIL;
    }
    esp_task_wdt_add(s_core1_sensor_poll_task);
#endif

#if CONFIG_ALARM_HAS_WATCHDOG
    // Watchdog Task - High priority on Core 1
    ret = xTaskCreatePinnedToCore(
        core1_watchdog_task,
        "watchdog",
        4096,
        NULL,
        configMAX_PRIORITIES - 1,
        &s_core1_watchdog_task,
        1
    );
    if (ret != pdPASS) {
        ESP_LOGE(TAG, "Failed to create watchdog_task");
        return ESP_FAIL;
    }
    esp_task_wdt_add(s_core1_watchdog_task);
#endif

    ESP_LOGI(TAG, "Core 1 tasks started");
    return ESP_OK;
}

esp_err_t core0_task_init(void)
{
    BaseType_t ret;

#if CONFIG_ALARM_HAS_ETHERNET || CONFIG_ALARM_HAS_WIFI
    // Network Task - Normal priority on Core 0
    ret = xTaskCreatePinnedToCore(
        core0_network_task,
        "network_task",
        8192,
        NULL,
        configMAX_PRIORITIES - 4,
        &s_core0_network_task,
        0  // Core 0 (Pro Core)
    );
    if (ret != pdPASS) {
        ESP_LOGE(TAG, "Failed to create network_task");
        return ESP_FAIL;
    }
    esp_task_wdt_add(s_core0_network_task);
#endif

#if CONFIG_ALARM_HAS_WEB
    // Web Server Task - Normal priority on Core 0
    ret = xTaskCreatePinnedToCore(
        core0_web_server_task,
        "web_server",
        12288,
        NULL,
        configMAX_PRIORITIES - 4,
        &s_core0_web_server_task,
        0
    );
    if (ret != pdPASS) {
        ESP_LOGE(TAG, "Failed to create web_server_task");
        return ESP_FAIL;
    }
    esp_task_wdt_add(s_core0_web_server_task);
#endif

#if CONFIG_ALARM_HAS_STORAGE
    // Storage Task - Low priority on Core 0
    ret = xTaskCreatePinnedToCore(
        core0_storage_task,
        "storage_task",
        6144,
        NULL,
        configMAX_PRIORITIES - 5,
        &s_core0_storage_task,
        0
    );
    if (ret != pdPASS) {
        ESP_LOGE(TAG, "Failed to create storage_task");
        return ESP_FAIL;
    }
    esp_task_wdt_add(s_core0_storage_task);
#endif

#if CONFIG_ALARM_HAS_RTC
    // RTC Sync Task - Low priority on Core 0
    ret = xTaskCreatePinnedToCore(
        core0_rtc_sync_task,
        "rtc_sync",
        4096,
        NULL,
        configMAX_PRIORITIES - 6,
        &s_core0_rtc_sync_task,
        0
    );
    if (ret != pdPASS) {
        ESP_LOGE(TAG, "Failed to create rtc_sync_task");
        return ESP_FAIL;
    }
    esp_task_wdt_add(s_core0_rtc_sync_task);
#endif

    ESP_LOGI(TAG, "Core 0 tasks started");
    return ESP_OK;
}

// Core 1: Alarm State Machine Task
void core1_alarm_task(void *pvParameters)
{
    ESP_LOGI(TAG, "Alarm task started on Core %d", xPortGetCoreID());
    
    alarm_event_t event;
    TickType_t last_wake = xTaskGetTickCount();
    const TickType_t period = pdMS_TO_TICKS(10); // 100Hz loop

    while (1) {
        // Check for config changes from Core 0
        config_change_t config_change;
        if (xQueueReceive(g_config_change_queue, &config_change, 0) == pdTRUE) {
            alarm_state_machine_handle_config_change(&config_change);
        }

        // Check for zone events (from ISRs, expansor polling, comm protocols)
        while (xQueueReceive(g_alarm_event_queue, &event, 0) == pdTRUE) {
            alarm_state_machine_handle_event(&event);
            
            // Forward to Core 0 for logging/MQTT
            xQueueSend(g_log_queue, &event, 0);
        }

        // Run state machine tick
        alarm_state_machine_tick();

        // Feed task watchdog
        esp_task_wdt_reset();

        // Periodic timing
        vTaskDelayUntil(&last_wake, period);
    }
}

// Core 1: Sensor Polling Task
void core1_sensor_poll_task(void *pvParameters)
{
    ESP_LOGI(TAG, "Sensor poll task started on Core %d", xPortGetCoreID());
    
    TickType_t last_wake = xTaskGetTickCount();
    const TickType_t period = pdMS_TO_TICKS(CONFIG_ALARM_EXPANSOR_POLL_INTERVAL_MS);

    while (1) {
#if CONFIG_ALARM_HAS_EXPANSOR_SPI
        // Poll expansors for zone states
        expansor_spi_poll_all();
#endif

#if CONFIG_ALARM_HAS_CAN
        // Poll CAN bus sensors
        can_bus_poll();
#endif

#if CONFIG_ALARM_HAS_RS485
        // Poll RS-485 sensors
        rs485_modbus_poll();
#endif

#if CONFIG_ALARM_HAS_RF
        // Poll RF 433 sensors
        rf_433_poll();
#endif

#if CONFIG_ALARM_HAS_WIEGAND
        // Poll Wiegand readers
        wiegand_poll();
#endif

        // Feed task watchdog
        esp_task_wdt_reset();

        vTaskDelayUntil(&last_wake, period);
    }
}

// Core 1: Watchdog Task
#if CONFIG_ALARM_HAS_WATCHDOG
void core1_watchdog_task(void *pvParameters)
{
    ESP_LOGI(TAG, "Watchdog task started on Core %d", xPortGetCoreID());
    
    const TickType_t period = pdMS_TO_TICKS(5000);

    while (1) {
        // Check task health
        UBaseType_t alarm_stack = uxTaskGetStackHighWaterMark(s_core1_alarm_task);
        UBaseType_t sensor_stack = uxTaskGetStackHighWaterMark(s_core1_sensor_poll_task);
        
        if (alarm_stack < 512 || sensor_stack < 512) {
            ESP_LOGW(TAG, "Core 1 stack low: alarm=%u, sensor=%u", alarm_stack, sensor_stack);
        }

        // Check for stuck tasks (could add more sophisticated monitoring)
        
        esp_task_wdt_reset();
        vTaskDelay(period);
    }
}
#endif

/* ------------------------------------------------------------------------
 * WiFi STA connection helper
 * Lee credenciales guardadas en NVS (configuradas desde la web en modo AP)
 * ------------------------------------------------------------------------ */
#if CONFIG_ALARM_HAS_WIFI
static esp_err_t wifi_sta_connect_from_nvs(void)
{
    /* Intenta leer credenciales WiFi desde NVS (guardadas vía web config) */
    system_config_t sys_cfg;
    esp_err_t ret = nvs_load_system_config(&sys_cfg);
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "No hay configuración WiFi guardada en NVS");
        return ret;
    }

    /* Si no hay SSID configurado, no conectar */
    if (sys_cfg.wifi_ssid[0] == '\0') {
        ESP_LOGW(TAG, "SSID WiFi no configurado");
        return ESP_ERR_NOT_FOUND;
    }

    ESP_LOGI(TAG, "Conectando WiFi STA a SSID: %s", sys_cfg.wifi_ssid);

    wifi_config_t wifi_cfg = {0};
    strncpy((char *)wifi_cfg.sta.ssid, sys_cfg.wifi_ssid, sizeof(wifi_cfg.sta.ssid) - 1);
    strncpy((char *)wifi_cfg.sta.password, sys_cfg.wifi_password, sizeof(wifi_cfg.sta.password) - 1);
    wifi_cfg.sta.threshold.authmode = WIFI_AUTH_WPA_WPA2_PSK;
    wifi_cfg.sta.pmf_cfg.capable = true;
    wifi_cfg.sta.pmf_cfg.required = false;

    esp_netif_t *sta_netif = esp_netif_create_default_wifi_sta();
    if (!sta_netif) {
        ESP_LOGE(TAG, "No se pudo crear netif WiFi STA");
        return ESP_FAIL;
    }
    s_wifi_netif = sta_netif;

    ret = esp_wifi_set_mode(WIFI_MODE_STA);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "esp_wifi_set_mode(STA) falló: %s", esp_err_to_name(ret));
        return ret;
    }
    ret = esp_wifi_set_config(WIFI_IF_STA, &wifi_cfg);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "esp_wifi_set_config(STA) falló: %s", esp_err_to_name(ret));
        return ret;
    }
    ret = esp_wifi_start();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "esp_wifi_start() falló: %s", esp_err_to_name(ret));
        return ret;
    }
    ret = esp_wifi_connect();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "esp_wifi_connect() falló: %s", esp_err_to_name(ret));
        return ret;
    }

    return ESP_OK;
}
#endif /* CONFIG_ALARM_HAS_WIFI */

/* ------------------------------------------------------------------------
 * Network priority logic: Ethernet primero, WiFi de respaldo
 * ------------------------------------------------------------------------ */
static void network_priority_loop(void)
{
    const TickType_t period = pdMS_TO_TICKS(2000);
    TickType_t last_wake = xTaskGetTickCount();

    while (1) {
        // --- Botón de modo AP (GPIO con pull-up, activo en bajo) ---
        gpio_set_direction((gpio_num_t)ALARM_PIN_AP_BUTTON, GPIO_MODE_INPUT);
        gpio_set_pull_mode((gpio_num_t)ALARM_PIN_AP_BUTTON, GPIO_PULLUP_ONLY);
        bool button_pressed = (gpio_get_level((gpio_num_t)ALARM_PIN_AP_BUTTON) == 0);

        if (button_pressed && !s_ap_mode) {
            ESP_LOGI(TAG, "Botón AP presionado: entrando en modo AP (desconectado de red)");
            s_ap_mode = true;

#if CONFIG_ALARM_HAS_WIFI
            esp_wifi_disconnect();
            esp_wifi_stop();
            s_wifi_connected = false;
#endif
#if CONFIG_ALARM_HAS_ETHERNET
            eth_deinit();
            s_eth_connected = false;
#endif
            /* Iniciar AP para configuración local */
            esp_err_t ret = web_config_start_ap(
                CONFIG_ALARM_WEB_AP_SSID,
                CONFIG_ALARM_WEB_AP_PASSWORD,
                CONFIG_ALARM_WEB_AP_CHANNEL);
            if (ret == ESP_OK) {
                ESP_LOGI(TAG, "Modo AP iniciado: %s", CONFIG_ALARM_WEB_AP_SSID);
                /* Servidor web ya escucha en todas las interfaces (incluida AP 192.168.4.1) */
#if CONFIG_ALARM_HAS_WEB
                ESP_LOGI(TAG, "Servidor web activo en http://192.168.4.1");
#endif
            } else {
                ESP_LOGE(TAG, "Error iniciando AP: %s", esp_err_to_name(ret));
                s_ap_mode = false;
            }
        }

        if (!s_ap_mode) {
            // --- Prioridad 1: Ethernet (si hay cable conectado con red) ---
#if CONFIG_ALARM_HAS_ETHERNET
            if (!s_eth_connected && eth_is_initialized() && eth_is_connected()) {
                s_eth_connected = true;
                ESP_LOGI(TAG, "Ethernet conectado con enlace activo");
            }
            if (s_eth_connected && (!eth_is_initialized() || !eth_is_connected())) {
                s_eth_connected = false;
                ESP_LOGW(TAG, "Ethernet perdió el enlace, probando WiFi...");
            }
#endif

            // --- Prioridad 2: WiFi STA (solo si Ethernet no está disponible) ---
#if CONFIG_ALARM_HAS_WIFI
            if (!s_eth_connected && !s_wifi_connected && !s_ap_mode) {
                if (!wifi_stack_init) {
                    esp_netif_init();
                    esp_event_loop_create_default();
                    wifi_init_config_t wifi_init_cfg = WIFI_INIT_CONFIG_DEFAULT();
                    esp_wifi_init(&wifi_init_cfg);
                    wifi_stack_init = true;
                    ESP_LOGI(TAG, "WiFi stack initialized");
                }
                /* Solo conectar si no hay netif STA ya creado */
                esp_netif_t *sta_netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
                if (!sta_netif) {
                    esp_err_t ret = wifi_sta_connect_from_nvs();
                    if (ret == ESP_OK) {
                        s_wifi_connected = true;
                        s_wifi_retry_count = 0;
                        ESP_LOGI(TAG, "WiFi STA conectado");
                        /* Iniciar servidor web cuando se conecta WiFi */
#if CONFIG_ALARM_HAS_WEB
                        esp_err_t ret_ws = web_server_start(NULL);
                        if (ret_ws == ESP_OK) {
                            ESP_LOGI(TAG, "Servidor web iniciado en modo WiFi STA");
                        } else {
                            ESP_LOGE(TAG, "Error iniciando servidor web: %s", esp_err_to_name(ret_ws));
                        }
#endif
                    } else {
                        s_wifi_connected = false;
                        s_wifi_retry_count++;
                        ESP_LOGW(TAG, "WiFi STA falló (intento %d/%d)", s_wifi_retry_count, CONFIG_ALARM_WIFI_MAX_RETRIES);
#if CONFIG_ALARM_WIFI_AUTO_AP_FALLBACK
                        if (s_wifi_retry_count >= CONFIG_ALARM_WIFI_MAX_RETRIES && !s_ap_mode) {
                            ESP_LOGI(TAG, "WiFi no disponible tras %d intentos, entrando en modo AP automático", CONFIG_ALARM_WIFI_MAX_RETRIES);
                            s_ap_mode = true;
#if CONFIG_ALARM_HAS_WIFI
                            esp_wifi_disconnect();
                            esp_wifi_stop();
#endif
#if CONFIG_ALARM_HAS_ETHERNET
                            eth_deinit();
#endif
                            s_eth_connected = false;
                            esp_err_t ret_ap = web_config_start_ap(
                                CONFIG_ALARM_WEB_AP_SSID,
                                CONFIG_ALARM_WEB_AP_PASSWORD,
                                CONFIG_ALARM_WEB_AP_CHANNEL);
                            if (ret_ap == ESP_OK) {
                                ESP_LOGI(TAG, "Modo AP automático iniciado: %s", CONFIG_ALARM_WEB_AP_SSID);
                                /* Iniciar servidor web en modo AP */
#if CONFIG_ALARM_HAS_WEB
                                esp_err_t ret_ws = web_server_start(NULL);
                                if (ret_ws == ESP_OK) {
                                    ESP_LOGI(TAG, "Servidor web iniciado en modo AP (192.168.4.1)");
                                } else {
                                    ESP_LOGE(TAG, "Error iniciando servidor web: %s", esp_err_to_name(ret_ws));
                                }
#endif
                            } else {
                                ESP_LOGE(TAG, "Error iniciando AP automático: %s", esp_err_to_name(ret_ap));
                                s_ap_mode = false;
                            }
                        }
#endif
                    }
                } else {
                    /* Ya hay netif STA, verificar si está conectado */
                    wifi_ap_record_t ap_info;
                    if (esp_wifi_sta_get_ap_info(&ap_info) == ESP_OK) {
                        s_wifi_connected = true;
                        s_wifi_retry_count = 0;
                    } else {
                        s_wifi_connected = false;
                        ESP_LOGW(TAG, "WiFi STA desconectado, reintentando...");
                    }
                }
            }
#endif
        }

        // Procesar MQTT (usa la interfaz activa: Ethernet o WiFi)
        mqtt_ha_process();

        esp_task_wdt_reset();
        vTaskDelayUntil(&last_wake, period);
    }
}

// Core 0: Network Task (Ethernet, WiFi, MQTT, NTP)
void core0_network_task(void *pvParameters)
{
    ESP_LOGI(TAG, "Network task started on Core %d", xPortGetCoreID());

#if CONFIG_ALARM_HAS_ETHERNET || CONFIG_ALARM_HAS_WIFI
    // Initialize Ethernet (si está habilitado)
#if CONFIG_ALARM_HAS_ETHERNET
    ESP_ERROR_CHECK(eth_init());
    if (eth_is_initialized()) {
        ESP_LOGI(TAG, "Ethernet initialized (chip: %s)", eth_get_chip_name());
    } else {
        ESP_LOGW(TAG, "Ethernet no se inicializó (chip no seleccionado)");
    }
#endif

    // Initialize MQTT
#if CONFIG_ALARM_HAS_MQTT
    ESP_ERROR_CHECK(mqtt_ha_init());
#endif

    network_priority_loop();
#else
    ESP_LOGW(TAG, "Network task: neither Ethernet nor WiFi enabled");
    network_priority_loop();
#endif
}

// Core 0: Web Server Task
void core0_web_server_task(void *pvParameters)
{
    ESP_LOGI(TAG, "Web server task started on Core %d", xPortGetCoreID());
    
    // Web server is started by network_priority_loop() when network connects
    // This task just feeds the watchdog and can handle cleanup

    TickType_t last_wake = xTaskGetTickCount();
    const TickType_t period = pdMS_TO_TICKS(100);

    while (1) {
        // Web server runs in its own task via httpd
        // This task can handle WebSocket messages, cleanup, etc.
        
        esp_task_wdt_reset();
        vTaskDelayUntil(&last_wake, period);
    }
}

// Core 0: Storage Task (Logging, Config Backup)
void core0_storage_task(void *pvParameters)
{
    ESP_LOGI(TAG, "Storage task started on Core %d", xPortGetCoreID());
    
    TickType_t last_wake = xTaskGetTickCount();
    const TickType_t period = pdMS_TO_TICKS(5000);

    while (1) {
        // Process log queue from Core 1
        log_entry_t entry;
        while (xQueueReceive(g_log_queue, &entry, 0) == pdTRUE) {
            log_buffer_write(&entry);
        }

        // Periodic log flush/rotation
        log_buffer_maintain();

        // Config backup check
        config_manager_periodic_backup();

        esp_task_wdt_reset();
        vTaskDelayUntil(&last_wake, period);
    }
}

// Core 0: RTC Sync Task
void core0_rtc_sync_task(void *pvParameters)
{
    ESP_LOGI(TAG, "RTC sync task started on Core %d", xPortGetCoreID());

    TickType_t last_wake = xTaskGetTickCount();
    const TickType_t period = pdMS_TO_TICKS(10000); // 10 seconds (must be < watchdog timeout of 30s)
    const TickType_t sync_period = pdMS_TO_TICKS(CONFIG_ALARM_RTC_SYNC_INTERVAL_HOURS * 3600 * 1000);
    TickType_t last_sync = 0; // Force initial sync on first loop iteration

    while (1) {
        TickType_t now = xTaskGetTickCount();
        if (now - last_sync >= sync_period) {
            rtc_sync_ntp();
            last_sync = now;
        }
        
        esp_task_wdt_reset();
        vTaskDelayUntil(&last_wake, period);
    }
}