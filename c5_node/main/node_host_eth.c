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
#include <stdio.h>
#include "proto.h"
#include "esp_eth.h"
#include "esp_eth_mac_spi.h"   /* IDF 5.5: W5500 MAC lives in esp_eth */
#include "driver/spi_master.h"
#include "esp_netif.h"
#include "esp_netif_sntp.h"
#include "esp_event.h"
#include "esp_mac.h"
#include "esp_log.h"
#include "esp_timer.h"

static const char *TAG = "node_host_eth";

/* Link state, published for the HELLO builder (POSEI_CAP_ETH). */
static volatile bool s_link_up = false;

/* The Ethernet netif, kept so the web UI can read the wired IP and match it
 * against a request's local address (eth-only guard). */
static esp_netif_t *s_eth_netif = NULL;

/* Bring-up progress, for the periodic status line (so Ethernet state is
 * visible without catching the boot log). s_started: node_host_eth_start() ran;
 * s_last_err: the last bring-up error (ESP_OK once the driver started). */
static bool s_started = false;
static esp_err_t s_last_err = ESP_OK;

/* Where the current address came from, for the status line. */
typedef enum { IPSRC_NONE = 0, IPSRC_DHCP, IPSRC_STATIC } ipsrc_t;
static volatile ipsrc_t s_ip_source = IPSRC_NONE;

/* Last W5500 VERSIONR byte read by the boot probe, or -1 if not read. Surfaced
 * on the hello line when Ethernet is down, so the version can be read without
 * catching the boot log (USB serial reconnects too slowly to see boot). */
static int s_versionr = -1;

bool node_host_eth_link_up(void) { return s_link_up; }

esp_netif_t *node_host_eth_netif(void) { return s_eth_netif; }

void node_host_eth_status_str(char *out, size_t cap)
{
    if (!out || cap == 0) return;
    if (!s_started) { snprintf(out, cap, "eth=off"); return; }
    if (s_last_err != ESP_OK) {
        if (s_versionr >= 0)
            snprintf(out, cap, "eth=down (%s ver=0x%02x)",
                     esp_err_to_name(s_last_err), s_versionr);
        else
            snprintf(out, cap, "eth=down (%s)", esp_err_to_name(s_last_err));
        return;
    }
    if (!s_link_up) { snprintf(out, cap, "eth=no-link"); return; }
    const char *src = s_ip_source == IPSRC_STATIC ? "static"
                    : s_ip_source == IPSRC_DHCP   ? "dhcp"
                    :                               "pending";
    esp_netif_ip_info_t ipi;
    if (s_eth_netif && esp_netif_get_ip_info(s_eth_netif, &ipi) == ESP_OK && ipi.ip.addr) {
        char ip[16];
        esp_ip4addr_ntoa(&ipi.ip, ip, sizeof(ip));
        snprintf(out, cap, "eth=up ip=%s (%s)", ip, src);
    } else {
        snprintf(out, cap, "eth=up ip=0.0.0.0 (%s)", src);
    }
}

/* ---- Pin map (PROPOSED — confirm against the C5 board, then wire) ----------
 * W5500 USR-ES1: SCK, MO(SI), MI(SO), CS, INT (+ RST open). Dedicated SPI bus
 * on the headless C5. AVOID strapping GPIOs (ESP32-C5: 2, 7, 27, 28), the LED
 * (GPIO27, see led_fx.c) and the in-package flash pins. These five are
 * placeholders chosen to dodge the known strapping/LED pins; replace with the
 * node's real free GPIOs. INT is MANDATORY (the driver needs it); RST is left
 * open (the module has an onboard pull-up). */
#define NH_ETH_SPI_HOST     SPI2_HOST
#define NH_ETH_PIN_SCLK     6
/* DIAG (claude/c5-eth-altpins): MOSI/MISO moved OFF GPIO5/4 — those double as
 * the C5's JTAG MTDO/MTCK, the one firmware variable left after wiring, power
 * and clock were all cleared. GPIO23 (J3 pin 5) and GPIO24 (J3 pin 4) are clean
 * free IO with no secondary function. If Ethernet comes up on these, GPIO4/5's
 * JTAG overlap was the fault; if it still fails, it's the module. Not for #204. */
#define NH_ETH_PIN_MOSI     23
#define NH_ETH_PIN_MISO     24
#define NH_ETH_PIN_CS       10
#define NH_ETH_PIN_INT      9
#define NH_ETH_PIN_RST      (-1)     /* leave open; module pull-up */
#define NH_ETH_SPI_MHZ      8         /* bench value over dupont jumpers — the
                                       * W5500 is spec'd to 80, but loose leads
                                       * corrupt reads at 20 (invalid frame len /
                                       * cmd timeouts). Raise once on a PCB. */
#define NH_ETH_PHY_ADDR     1

#if C5_ETH_STATIC_FALLBACK
/* One-shot DHCP-timeout timer: armed on link-up, cancelled when DHCP gives an
 * IP. If it fires first, we apply a fixed address so a W5500 wired straight to
 * a laptop (or Windows ICS) works with no router. Bench builds only. */
static esp_timer_handle_t s_dhcp_timer = NULL;

static void apply_static_ip(void)
{
    if (!s_eth_netif) return;
    if (s_ip_source != IPSRC_NONE) return;   /* DHCP already won, or already static */

    esp_netif_dhcpc_stop(s_eth_netif);        /* required before setting a static IP */
    esp_netif_ip_info_t ip = { 0 };
    ip.ip.addr      = esp_ip4addr_aton(NODE_HOST_ETH_STATIC_IP);
    ip.gw.addr      = esp_ip4addr_aton(NODE_HOST_ETH_STATIC_GW);
    ip.netmask.addr = esp_ip4addr_aton(NODE_HOST_ETH_STATIC_MASK);
    esp_err_t e = esp_netif_set_ip_info(s_eth_netif, &ip);
    if (e == ESP_OK) {
        s_ip_source = IPSRC_STATIC;
        ESP_LOGW(TAG, "DHCP timeout — static IP %s gw %s",
                 NODE_HOST_ETH_STATIC_IP, NODE_HOST_ETH_STATIC_GW);
    } else {
        ESP_LOGE(TAG, "static IP set failed: %s", esp_err_to_name(e));
    }
}

static void dhcp_timeout_cb(void *arg) { apply_static_ip(); }

static void arm_dhcp_timer(void)
{
    if (!s_dhcp_timer) {
        const esp_timer_create_args_t a = { .callback = dhcp_timeout_cb, .name = "nh_dhcp" };
        if (esp_timer_create(&a, &s_dhcp_timer) != ESP_OK) return;
    }
    esp_timer_stop(s_dhcp_timer);   /* re-arm cleanly if link flapped */
    esp_timer_start_once(s_dhcp_timer, (uint64_t)NODE_HOST_ETH_DHCP_TIMEOUT_MS * 1000);
}

static void cancel_dhcp_timer(void)
{
    if (s_dhcp_timer) esp_timer_stop(s_dhcp_timer);
}
#else
static void arm_dhcp_timer(void) {}
static void cancel_dhcp_timer(void) {}
#endif /* C5_ETH_STATIC_FALLBACK */

static void eth_event_handler(void *arg, esp_event_base_t base,
                              int32_t id, void *data)
{
    switch (id) {
    case ETHERNET_EVENT_CONNECTED:  s_link_up = true;  ESP_LOGI(TAG, "link up");
                                    arm_dhcp_timer();   break;
    case ETHERNET_EVENT_DISCONNECTED: s_link_up = false; ESP_LOGW(TAG, "link down");
                                    cancel_dhcp_timer(); break;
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

    /* DHCP won before the fallback timer — record the source and cancel it. */
    s_ip_source = IPSRC_DHCP;
    cancel_dhcp_timer();

    /* Start SNTP now that we have a route. On sync the node's wall clock is
     * real UTC; nodehost_time_task then broadcasts CMD_TIMESET to the mesh. */
    esp_sntp_config_t sntp = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
    esp_netif_sntp_init(&sntp);
}

/* Raw VERSIONR probe — reads the W5500's version register (common block,
 * address 0x0039) directly over SPI and logs the byte, so a bring-up failure
 * points straight at the wiring instead of a bare ESP_ERR_INVALID_VERSION:
 *   0x04  chip is talking — any driver error is elsewhere (INT pin, timing)
 *   0x00  MISO never driven — chip unpowered / held in reset, or MISO/CS miswired
 *   0xFF  MISO stuck high   — CS not asserting, or MISO shorted to 3V3
 *   other SI/SO swapped, SPI clock too fast, or bad signal integrity on jumpers
 * Only ever runs on a bench build (node_host_eth_start is gated by autostart). */
static void w5500_probe_version(void)
{
    spi_device_interface_config_t pcfg = {
        .mode           = 0,
        .clock_speed_hz = NH_ETH_SPI_MHZ * 1000 * 1000,
        .queue_size     = 1,
        .spics_io_num   = NH_ETH_PIN_CS,
    };
    spi_device_handle_t dev;
    if (spi_bus_add_device(NH_ETH_SPI_HOST, &pcfg, &dev) != ESP_OK) {
        ESP_LOGW(TAG, "VERSIONR probe: could not add temp SPI device");
        return;
    }
    /* W5500 variable-length read: {addr hi, addr lo, control=common-block read},
     * then clock out one data byte. Control 0x00 = BSB 0 / read / VLM. */
    uint8_t tx[4] = { 0x00, 0x39, 0x00, 0x00 };
    uint8_t rx[4] = { 0 };
    spi_transaction_t t = { .length = 8 * sizeof(tx), .tx_buffer = tx, .rx_buffer = rx };
    esp_err_t e = spi_device_transmit(dev, &t);
    if (e == ESP_OK) {
        s_versionr = rx[3];
        ESP_LOGI(TAG, "W5500 VERSIONR=0x%02x (expect 0x04)", rx[3]);
        if (rx[3] != 0x04)
            ESP_LOGW(TAG, "VERSIONR != 0x04 (0x00=MISO/power/reset, 0xFF=CS/MISO-high, "
                          "other=SI/SO swap or clock): check SCLK=%d MOSI=%d MISO=%d CS=%d, 3V3, GND",
                     NH_ETH_PIN_SCLK, NH_ETH_PIN_MOSI, NH_ETH_PIN_MISO, NH_ETH_PIN_CS);
    } else {
        ESP_LOGW(TAG, "VERSIONR probe transmit: %s", esp_err_to_name(e));
    }
    spi_bus_remove_device(dev);
}

int node_host_eth_start(void)
{
    s_started = true;
    s_last_err = ESP_OK;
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
    if (err != ESP_OK) { ESP_LOGE(TAG, "spi_bus_initialize: %s", esp_err_to_name(err)); s_last_err = err; return err; }

    /* Read the chip's version register before the driver takes the bus, so a
     * bring-up failure says which wiring fault it is (and lands on the hello
     * line via s_versionr). */
    w5500_probe_version();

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

    if (!mac || !phy) { ESP_LOGE(TAG, "mac/phy alloc failed"); s_last_err = ESP_FAIL; return ESP_FAIL; }

    esp_eth_config_t eth_config = ETH_DEFAULT_CONFIG(mac, phy);
    esp_eth_handle_t eth_handle = NULL;
    err = esp_eth_driver_install(&eth_config, &eth_handle);
    if (err != ESP_OK) { ESP_LOGE(TAG, "driver_install: %s", esp_err_to_name(err)); s_last_err = err; return err; }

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
    if (err != ESP_OK) { ESP_LOGE(TAG, "eth_start: %s", esp_err_to_name(err)); s_last_err = err; return err; }

    /* Time-source broadcaster: idles until link + SNTP give a real clock. */
    xTaskCreate(nodehost_time_task, "nh_time", 3072, NULL, 3, NULL);

    ESP_LOGI(TAG, "Ethernet started; waiting for link + DHCP");
    return ESP_OK;
}
