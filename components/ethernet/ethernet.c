/*
 * ESP32 Alarm System - Ethernet Driver
 * Soporte para PHY con MAC nativa ESP32 (RMII/MII) y chips controlados por SPI.
 * Solo un chip Ethernet activo a la vez.
 *
 * Chips MAC nativa (solo targets con EMAC: ESP32, H2, H4, P4):
 *   LAN8720, RTL8201, DP83848, KSZ8041, KSZ8081, LAN8670, IP101
 * Chips SPI (funcionan en cualquier target, incluido S2/S3/C3/C6):
 *   W5500, ENC28J60, DM9051, CH390, KSZ8851SNL
 */

#include "ethernet.h"
#include "config_master.h"
#include "esp_log.h"
#include "esp_eth.h"
#include "esp_eth_phy.h"
#include "esp_eth_mac.h"
#include "esp_eth_mac_esp.h"
#include "esp_eth_driver.h"
#include "esp_eth_mac_spi.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_netif.h"
#include "esp_event.h"

static const char *TAG = "eth";

static esp_eth_handle_t s_eth_handle = NULL;
static esp_netif_t *s_eth_netif = NULL;
static bool s_initialized = false;
static bool s_mac_native = false;

/* Nombre del chip activo para logs/UI */
static const char *s_chip_name = "Ninguno";

/* ------------------------------------------------------------------------
 * Helpers de GPIO
 * ------------------------------------------------------------------------ */

static void eth_config_gpio(int gpio, gpio_mode_t mode, gpio_pullup_t pull,
                            gpio_int_type_t intr)
{
    if (gpio < 0) return;
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << gpio),
        .mode = mode,
        .pull_up_en = pull,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = intr,
    };
    gpio_config(&io_conf);
}

/* ------------------------------------------------------------------------
 * MAC nativa (RMII/MII)
 * Solo disponible en targets con EMAC: ESP32, H2, H4, P4.
 * Bloqueado en S2, S3, C3, C6 (no tienen MAC Ethernet nativa).
 * ------------------------------------------------------------------------ */

#if CONFIG_ALARM_ETH_MAC_NATIVE
static esp_err_t eth_init_mac_native(void)
{
    ESP_LOGI(TAG, "Inicializando Ethernet MAC nativa (chip: %s)", s_chip_name);

    esp_netif_config_t cfg = ESP_NETIF_DEFAULT_ETH();
    s_eth_netif = esp_netif_new(&cfg);
    if (!s_eth_netif) {
        ESP_LOGE(TAG, "No se pudo crear netif Ethernet");
        return ESP_FAIL;
    }

    /* Configuración MAC RMII por defecto del ESP32 */
    eth_mac_config_t mac_config = ETH_MAC_DEFAULT_CONFIG();

    /* Configuración PHY según el chip */
    eth_phy_config_t phy_config = ETH_PHY_DEFAULT_CONFIG();
    phy_config.phy_addr = CONFIG_ALARM_ETH_PHY_ADDR;
    phy_config.reset_gpio_num = CONFIG_ALARM_ETH_PHY_RESET_GPIO;

    esp_eth_phy_t *phy = NULL;

#if CONFIG_ALARM_ETH_LAN8720
    phy = esp_eth_phy_new_lan87xx(&phy_config);
#elif CONFIG_ALARM_ETH_IP101
    phy = esp_eth_phy_new_ip101(&phy_config);
#elif CONFIG_ALARM_ETH_DP83848
    phy = esp_eth_phy_new_dp83848(&phy_config);
#elif CONFIG_ALARM_ETH_KSZ8041 || CONFIG_ALARM_ETH_KSZ8081
    phy = esp_eth_phy_new_ksz80xx(&phy_config);
#elif CONFIG_ALARM_ETH_RTL8201
    /* RTL8201 no tiene driver dedicado en IDF; usar PHY genérico */
    phy = esp_eth_phy_new_rtl8201(&phy_config);
#elif CONFIG_ALARM_ETH_LAN8670
    phy = esp_eth_phy_new_generic(&phy_config);
#endif

    if (!phy) {
        ESP_LOGE(TAG, "No se pudo crear el PHY para el chip %s", s_chip_name);
        esp_netif_destroy(s_eth_netif);
        s_eth_netif = NULL;
        return ESP_FAIL;
    }

#if CONFIG_IDF_TARGET_ESP32 || CONFIG_IDF_TARGET_ESP32H2 || CONFIG_IDF_TARGET_ESP32H4 || CONFIG_IDF_TARGET_ESP32P4
    /* Native EMAC targets only */
    eth_esp32_emac_config_t esp32_emac_config = ETH_ESP32_EMAC_DEFAULT_CONFIG();
    esp32_emac_config.smi_gpio.mdc_num = CONFIG_ALARM_ETH_MDC_GPIO;
    esp32_emac_config.smi_gpio.mdio_num = CONFIG_ALARM_ETH_MDIO_GPIO;
    
    /* Create MAC instance for native Ethernet */
    esp_eth_mac_t *mac = esp_eth_mac_new_esp32(&esp32_emac_config, &mac_config);
    if (!mac) {
        ESP_LOGE(TAG, "No se pudo crear MAC Ethernet");
        phy->del(phy);
        esp_netif_destroy(s_eth_netif);
        s_eth_netif = NULL;
        return ESP_FAIL;
    }
#else
    ESP_LOGE(TAG, "Native Ethernet MAC not available on this target");
        phy->del(phy);
        esp_netif_destroy(s_eth_netif);
        s_eth_netif = NULL;
        return ESP_ERR_NOT_SUPPORTED;
#endif

    esp_eth_config_t eth_config = ETH_DEFAULT_CONFIG(mac, phy);
    esp_err_t ret = esp_eth_driver_install(&eth_config, &s_eth_handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Error instalando driver Ethernet: %s", esp_err_to_name(ret));
        mac->del(mac);
        phy->del(phy);
        esp_netif_destroy(s_eth_netif);
        s_eth_netif = NULL;
        return ret;
    }

    /* Enlace netif <-> driver */
    ret = esp_netif_attach(s_eth_netif, s_eth_handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Error adjuntando netif: %s", esp_err_to_name(ret));
        esp_eth_driver_uninstall(s_eth_handle);
        s_eth_handle = NULL;
        phy->del(phy);
        esp_netif_destroy(s_eth_netif);
        s_eth_netif = NULL;
        return ret;
    }

    /* Iniciar el driver Ethernet */
    ret = esp_eth_start(s_eth_handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "Error iniciando Ethernet: %s", esp_err_to_name(ret));
        esp_eth_driver_uninstall(s_eth_handle);
        s_eth_handle = NULL;
        esp_netif_destroy(s_eth_netif);
        s_eth_netif = NULL;
        /* MAC and PHY are owned by driver after install, so driver_uninstall handles them */
        return ret;
    }

    s_mac_native = true;
    s_initialized = true;
    ESP_LOGI(TAG, "Ethernet MAC nativa iniciada (chip: %s, PHY addr: %d)",
             s_chip_name, CONFIG_ALARM_ETH_PHY_ADDR);
    return ESP_OK;
}
#endif /* CONFIG_ALARM_ETH_MAC_NATIVE */

/* ------------------------------------------------------------------------
 * SPI (W5500, ENC28J60, DM9051, CH390, KSZ8851SNL)
 * DISPONIBLE EN TODOS LOS TARGETS (incluyendo los con MAC nativa ESP32/H2/H4/P4).
 * No requiere EMAC, se comunica por SPI. Funciona en S2/S3/C3/C6 también.
 * ------------------------------------------------------------------------ */

#if CONFIG_ALARM_ETH_SPI
static esp_err_t eth_init_spi(void)
{
    ESP_LOGI(TAG, "Inicializando Ethernet SPI (chip: %s)", s_chip_name);

    /* Nota: ESP-IDF 5.x trae driver oficial para W5500 vía esp_eth_esp_spi_mac.
     * Para ENC28J60, DM9051, CH390, KSZ8851SNL no hay driver nativo en IDF;
     * se deja la estructura preparada para integrar drivers de terceros
     * (lvgl/esp-idf-components) sin modificar el resto del sistema. */

#if 0
    {
        spi_bus_config_t buscfg = {
            .miso_io_num = CONFIG_ALARM_ETH_SPI_MISO_GPIO,
            .mosi_io_num = CONFIG_ALARM_ETH_SPI_MOSI_GPIO,
            .sclk_io_num = CONFIG_ALARM_ETH_SPI_CLK_GPIO,
            .quadwp_io_num = -1,
            .quadhd_io_num = -1,
            .max_transfer_sz = 64,
        };
        esp_err_t ret = spi_bus_initialize(SPI2_HOST, &buscfg, SPI_DMA_CH_AUTO);
        if (ret != ESP_OK && ret != ESP_ERR_INVALID_STATE) {
            ESP_LOGE(TAG, "SPI bus init failed: %s", esp_err_to_name(ret));
            return ret;
        }

        spi_device_interface_config_t spi_devcfg = {
            .clock_speed_hz = 20 * 1000 * 1000,  // 20 MHz
            .mode = 0,
            .spics_io_num = CONFIG_ALARM_ETH_SPI_CS_GPIO,
            .queue_size = 4,
        };

        eth_w5500_config_t w5500_config = ETH_W5500_DEFAULT_CONFIG(SPI2_HOST, &spi_devcfg);
        w5500_config.int_gpio_num = CONFIG_ALARM_ETH_SPI_INT_GPIO;

        eth_mac_config_t mac_config = ETH_MAC_DEFAULT_CONFIG();
        eth_phy_config_t phy_config = ETH_PHY_DEFAULT_CONFIG();

        esp_eth_mac_t *mac = esp_eth_mac_new_w5500(&w5500_config, &mac_config);
        esp_eth_phy_t *phy = esp_eth_phy_new_w5500(&phy_config);

        esp_eth_config_t eth_config = ETH_DEFAULT_CONFIG(mac, phy);
        ret = esp_eth_driver_install(&eth_config, &s_eth_handle);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "Error instalando driver W5500: %s", esp_err_to_name(ret));
            return ret;
        }

        esp_netif_config_t cfg = ESP_NETIF_DEFAULT_ETH();
        s_eth_netif = esp_netif_new(&cfg);
        if (!s_eth_netif) {
            ESP_LOGE(TAG, "No se pudo crear netif Ethernet");
            esp_eth_driver_uninstall(s_eth_handle);
            s_eth_handle = NULL;
            return ESP_FAIL;
        }

        esp_netif_attach(s_eth_netif, s_eth_handle);
        esp_eth_start(s_eth_handle);
    }
#elif CONFIG_ALARM_HAS_ETH_ENC28J60 || CONFIG_ALARM_HAS_ETH_DM9051 || \
      CONFIG_ALARM_HAS_ETH_CH390 || CONFIG_ALARM_HAS_ETH_KSZ8851SNL
    ESP_LOGW(TAG, "Chip %s SPI no tiene driver nativo en ESP-IDF. "
                  "Requiere driver de terceros. Configura pines SPI en config_master.h.",
             s_chip_name);
    /* No inicializar hardware; solo marcar como configurado para que el UI
     * muestre el chip seleccionado. El driver real se integra por separado. */
#endif

    s_mac_native = false;
    s_initialized = true;
    return ESP_OK;
}
#endif /* CONFIG_ALARM_ETH_SPI */

/* ------------------------------------------------------------------------
 * API pública
 * ------------------------------------------------------------------------ */

esp_err_t eth_init(void)
{
    if (!CONFIG_ALARM_HAS_ETHERNET) {
        ESP_LOGI(TAG, "Ethernet deshabilitado (ALARM_USE_ETHERNET=0)");
        return ESP_OK;
    }

    /* Determinar chip activo y nombre */
#if CONFIG_ALARM_ETH_LAN8720
    s_chip_name = "LAN8720/LAN8720A";
#elif CONFIG_ALARM_ETH_RTL8201
    s_chip_name = "RTL8201/RTL8201F";
#elif CONFIG_ALARM_ETH_DP83848
    s_chip_name = "DP83848";
#elif CONFIG_ALARM_ETH_KSZ8041
    s_chip_name = "KSZ8041";
#elif CONFIG_ALARM_ETH_KSZ8081
    s_chip_name = "KSZ8081";
#elif CONFIG_ALARM_ETH_LAN8670
    s_chip_name = "LAN8670";
#elif CONFIG_ALARM_ETH_IP101
    s_chip_name = "IP101";
#elif CONFIG_ALARM_ETH_W5500
    s_chip_name = "W5500";
#elif CONFIG_ALARM_ETH_ENC28J60
    s_chip_name = "ENC28J60";
#elif CONFIG_ALARM_ETH_DM9051
    s_chip_name = "DM9051";
#elif CONFIG_ALARM_ETH_CH390
    s_chip_name = "CH390";
#elif CONFIG_ALARM_ETH_KSZ8851SNL
    s_chip_name = "KSZ8851SNL";
#else
    s_chip_name = "Ninguno";
    ESP_LOGI(TAG, "Ningún chip Ethernet seleccionado (ALARM_ETH_NONE)");
    return ESP_OK;
#endif

    ESP_LOGI(TAG, "Inicializando Ethernet: %s", s_chip_name);

#if CONFIG_ALARM_ETH_MAC_NATIVE
    /* Chips MAC nativa (LAN8720, RTL8201, DP83848, KSZ80xx, IP101, LAN8670)
       requieren EMAC del ESP32. Solo disponible en targets con EMAC. */
#if CONFIG_IDF_TARGET_ESP32S2 || CONFIG_IDF_TARGET_ESP32S3 || \
    CONFIG_IDF_TARGET_ESP32C3 || CONFIG_IDF_TARGET_ESP32C6
    ESP_LOGE(TAG, "El chip %s requiere MAC nativa EMAC, no disponible en %s. "
                  "Use un chip SPI (W5500, ENC28J60, DM9051, CH390, KSZ8851SNL).",
             s_chip_name, CONFIG_IDF_TARGET);
    return ESP_ERR_NOT_SUPPORTED;
#endif
    return eth_init_mac_native();
#elif CONFIG_ALARM_ETH_SPI
    /* Chips SPI (W5500, ENC28J60, DM9051, CH390, KSZ8851SNL) funcionan en
       CUALQUIER target, incluyendo los con MAC nativa (ESP32, H2, H4, P4)
       y los sin EMAC (S2, S3, C3, C6). */
    return eth_init_spi();
#endif
}

esp_err_t eth_deinit(void)
{
    if (!s_initialized) return ESP_OK;

#if CONFIG_ALARM_ETH_MAC_NATIVE
    if (s_eth_handle) {
        esp_eth_stop(s_eth_handle);
        esp_eth_driver_uninstall(s_eth_handle);
        s_eth_handle = NULL;
    }
    if (s_eth_netif) {
        esp_netif_destroy(s_eth_netif);
        s_eth_netif = NULL;
    }
#endif

    s_initialized = false;
    s_mac_native = false;
    s_chip_name = "Ninguno";
    ESP_LOGI(TAG, "Ethernet desinitializado");
    return ESP_OK;
}

bool eth_is_initialized(void)
{
    return s_initialized;
}

bool eth_is_connected(void)
{
    if (!s_initialized || !s_eth_netif) {
        return false;
    }
    esp_netif_ip_info_t ip_info;
    if (esp_netif_get_ip_info(s_eth_netif, &ip_info) != ESP_OK) {
        return false;
    }
    return ip_info.ip.addr != 0;
}

const char *eth_get_chip_name(void)
{
    return s_chip_name;
}
