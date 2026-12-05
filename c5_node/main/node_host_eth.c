/*
 * node_host_eth.c — NODE-HOST wired Ethernet (W5500) bring-up. See the header.
 *
 * Standard esp_eth SPI-Ethernet flow for IDF 5.5 using the espressif/w5500
 * managed component: init a dedicated SPI bus, create the W5500 MAC+PHY, install
 * the driver, give it a derived MAC (SPI modules have no MAC EEPROM), attach an
 * Ethernet netif with a DHCP client, and start SNTP once we have an IP.
 *
 * NOT built/flashed on hardware yet. CI (idf.py build, esp32c5) is the compile
 * check; the first CI run may surface a one-line API-name tweak. Pins below are
 * PROPOSED placeholders — confirm against the physical C5 board before wiring.
 */
#include "node_host_eth.h"

#include <string.h>
#include <time.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "proto.h"
#include "esp_eth.h"
#include "esp_eth_mac_spi.h"   /* IDF 5.5: W5500 MAC lives in esp_eth */
#include "driver/spi_master.h"
#include "esp_netif.h"
#include "esp_netif_sntp.h"
#include "esp_event.h"
#include "esp_mac.h"
#include "esp_log.h"

static const char *TAG = "node_host_eth";

/* Link state, published for the HELLO builder (POSEI_CAP_ETH). */
static volatile bool s_link_up = false;

/* The Ethernet netif, kept so the web UI can read the wired IP and match it
 * against a request's local address (eth-only guard). */
static esp_netif_t *s_eth_netif = NULL;

bool node_host_eth_link_up(void) { return s_link_up; }

esp_netif_t *node_host_eth_netif(void) { return s_eth_netif; }

/* ---- Pin map (PROPOSED — confirm against the C5 board, then wire) ----------
 * W5500 USR-ES1: SCK, MO(SI), MI(SO), CS, INT (+ RST open). Dedicated SPI bus
 * on the headless C5. AVOID strapping GPIOs (ESP32-C5: 2, 7, 27, 28), the LED
 * (GPIO27, see led_fx.c) and the in-package flash pins. These five are
 * placeholders chosen to dodge the known strapping/LED pins; replace with the
 * node's real free GPIOs. INT is MANDATORY (the driver needs it); RST is left
 * open (the module has an onboard pull-up). */
#define NH_ETH_SPI_HOST     SPI2_HOST
#define NH_ETH_PIN_SCLK     6
#define NH_ETH_PIN_MOSI     5
#define NH_ETH_PIN_MISO     4
#define NH_ETH_PIN_CS       10
#define NH_ETH_PIN_INT      9
#define NH_ETH_PIN_RST      (-1)     /* leave open; module pull-up */
#define NH_ETH_SPI_MHZ      20        /* conservative; W5500 spec'd to 80 */
#define NH_ETH_PHY_ADDR     1

static void eth_event_handler(void *arg, esp_event_base_t base,
                              int32_t id, void *data)
{
    switch (id) {
    case ETHERNET_EVENT_CONNECTED:  s_link_up = true;  ESP_LOGI(TAG, "link up");   break;
    case ETHERNET_EVENT_DISCONNECTED: s_link_up = false; ESP_LOGW(TAG, "link down"); break;
    case ETHERNET_EVENT_START:      ESP_LOGI(TAG, "eth start");  break;
    case ETHERNET_EVENT_STOP:       s_link_up = false; ESP_LOGI(TAG, "eth stop"); break;
    default: break;
    }
}

/* Time-source task: once the link is up and SNTP has set a real UTC clock,
 * broadcast CMD_TIMESET to the mesh so RTC-less nodes (e.g. GODZILLA ES3C28P)
 * get time even with no Cardputer present, then re-broadcast periodically for
 * late joiners and drift. The Cardputer/S3 has no receive-case for a
 * node-originated TIMESET, so it keeps its own GPS authority — consistent with
 * "the Cardputer is the time server". */
static void nodehost_time_task(void *arg)
{
    const time_t MIN_VALID_EPOCH = 1700000000; /* ~2023-11; clock is "real" past this */
    for (;;) {
        time_t now = time(NULL);
        if (s_link_up && now > MIN_VALID_EPOCH) {
            posei_msg_t m;
            proto_init_msg(&m, POSEI_TYPE_CMD_TIMESET);
            posei_timeset_t ts;
            ts.epoch         = (uint32_t)now;
            ts.tz_offset_min = 0;             /* UTC; display-only field */
            memcpy(m.payload, &ts, sizeof ts);
            m.payload_len = sizeof ts;
            proto_send_broadcast(&m);
            ESP_LOGI(TAG, "broadcast CMD_TIMESET epoch=%u", (unsigned)now);
            vTaskDelay(pdMS_TO_TICKS(60000));
        } else {
            vTaskDelay(pdMS_TO_TICKS(1000));
        }
    }
}

static void got_ip_handler(void *arg, esp_event_base_t base,
                           int32_t id, void *data)
{
    const ip_event_got_ip_t *e = (const ip_event_got_ip_t *)data;
    ESP_LOGI(TAG, "got IP " IPSTR, IP2STR(&e->ip_info.ip));

    /* Start SNTP now that we have a route. On sync the node's wall clock is
     * real UTC; nodehost_time_task then broadcasts CMD_TIMESET to the mesh. */
    esp_sntp_config_t sntp = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
    esp_netif_sntp_init(&sntp);
}

int node_host_eth_start(void)
{
    ESP_LOGI(TAG, "NODE-HOST Ethernet bring-up (W5500) on SPI%d "
             "SCLK=%d MOSI=%d MISO=%d CS=%d INT=%d",
             NH_ETH_SPI_HOST, NH_ETH_PIN_SCLK, NH_ETH_PIN_MOSI,
             NH_ETH_PIN_MISO, NH_ETH_PIN_CS, NH_ETH_PIN_INT);

    spi_bus_config_t buscfg = {
        .miso_io_num   = NH_ETH_PIN_MISO,
        .mosi_io_num   = NH_ETH_PIN_MOSI,
        .sclk_io_num   = NH_ETH_PIN_SCLK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
    };
    esp_err_t err = spi_bus_initialize(NH_ETH_SPI_HOST, &buscfg, SPI_DMA_CH_AUTO);
    if (err != ESP_OK) { ESP_LOGE(TAG, "spi_bus_initialize: %s", esp_err_to_name(err)); return err; }

    spi_device_interface_config_t devcfg = {
        .mode           = 0,
        .clock_speed_hz = NH_ETH_SPI_MHZ * 1000 * 1000,
        .queue_size     = 16,
        .spics_io_num   = NH_ETH_PIN_CS,
    };

    eth_w5500_config_t w5500_config = ETH_W5500_DEFAULT_CONFIG(NH_ETH_SPI_HOST, &devcfg);
    w5500_config.int_gpio_num = NH_ETH_PIN_INT;

    eth_mac_config_t mac_config = ETH_MAC_DEFAULT_CONFIG();
    esp_eth_mac_t *mac = esp_eth_mac_new_w5500(&w5500_config, &mac_config);

    eth_phy_config_t phy_config = ETH_PHY_DEFAULT_CONFIG();
    phy_config.phy_addr        = NH_ETH_PHY_ADDR;
    phy_config.reset_gpio_num  = NH_ETH_PIN_RST;
    esp_eth_phy_t *phy = esp_eth_phy_new_w5500(&phy_config);

    if (!mac || !phy) { ESP_LOGE(TAG, "mac/phy alloc failed"); return ESP_FAIL; }

    esp_eth_config_t eth_config = ETH_DEFAULT_CONFIG(mac, phy);
    esp_eth_handle_t eth_handle = NULL;
    err = esp_eth_driver_install(&eth_config, &eth_handle);
    if (err != ESP_OK) { ESP_LOGE(TAG, "driver_install: %s", esp_err_to_name(err)); return err; }

    /* W5500 has no MAC EEPROM — derive one from the efuse base MAC. */
    uint8_t macaddr[6];
    esp_read_mac(macaddr, ESP_MAC_ETH);
    esp_eth_ioctl(eth_handle, ETH_CMD_S_MAC_ADDR, macaddr);

    esp_netif_config_t netif_cfg = ESP_NETIF_DEFAULT_ETH();
    esp_netif_t *eth_netif = esp_netif_new(&netif_cfg);
    esp_netif_attach(eth_netif, esp_eth_new_netif_glue(eth_handle));
    s_eth_netif = eth_netif;   /* publish for the web UI's eth-only guard */

    esp_event_handler_register(ETH_EVENT, ESP_EVENT_ANY_ID, eth_event_handler, NULL);
    esp_event_handler_register(IP_EVENT, IP_EVENT_ETH_GOT_IP, got_ip_handler, NULL);

    err = esp_eth_start(eth_handle);
    if (err != ESP_OK) { ESP_LOGE(TAG, "eth_start: %s", esp_err_to_name(err)); return err; }

    /* Time-source broadcaster: idles until link + SNTP give a real clock. */
    xTaskCreate(nodehost_time_task, "nh_time", 3072, NULL, 3, NULL);

    ESP_LOGI(TAG, "Ethernet started; waiting for link + DHCP");
    return ESP_OK;
}
