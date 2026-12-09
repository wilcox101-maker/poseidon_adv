/*
 * main.c — POSEIDON C5 Node.
 *
 * Boot sequence:
 *   1. init NVS + WiFi controller in STA+Null mode (ESP-NOW needs this)
 *   2. register ESP-NOW callbacks
 *   3. start Yo-Ho-Ho broadcast task (announces us every 5s)
 *   4. dispatch loop: on CMD_* from S3, execute + stream responses
 *
 * The C5's identity is its factory MAC. The S3 auto-discovers us via
 * Yo-Ho-Ho with has_5g=1, has_ieee802154=1 flags → knows we can do 5 GHz
 * + Zigbee.
 */
#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "esp_now.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_system.h"
#include <time.h>
#include <sys/time.h>

#include "proto.h"
#include "led_fx.h"
#include "node_host_eth.h"
#include "node_name.h"
#include "c5_dispatch.h"
#include "web_ui.h"

static const char *TAG = "c5_node";
static const uint8_t BROADCAST_MAC[6] = { 0xFF,0xFF,0xFF,0xFF,0xFF,0xFF };

extern void wifi_scanner_run(const uint8_t *, uint16_t, uint16_t);
extern void zb_sniffer_start(const uint8_t *, uint8_t, uint16_t);
extern void zb_sniffer_stop(void);
extern void wifi_attacker_deauth(const uint8_t *, const posei_deauth_req_t *, uint16_t);
extern void wifi_attacker_deauth_stop(void);
extern void pmkid_capture_start(const uint8_t *, const posei_pmkid_req_t *, uint16_t);
extern void pmkid_capture_stop(void);
extern void hs_capture_start(const uint8_t *, const posei_hs_req_t *, uint16_t);
extern void hs_capture_stop(void);
extern void probe_sniffer_start(const uint8_t *, const posei_probe_sniff_req_t *, uint16_t);
extern void probe_sniffer_stop(void);
extern void deauth_detect_start(const uint8_t *, const posei_deauth_detect_req_t *, uint16_t);
extern void deauth_detect_stop(void);
extern void clients_hunt_start(const uint8_t *, const posei_clients_req_t *, uint16_t);
extern void clients_hunt_stop(void);
extern void spectrum_start(const uint8_t *, const posei_spectrum_req_t *, uint16_t);
extern void spectrum_stop(void);
extern void beacon_spam_start(const uint8_t *, const posei_beacon_spam_req_t *, uint16_t);
extern void beacon_spam_stop(void);
extern void ciw_start(const uint8_t *, const posei_ciw_req_t *, uint16_t);
extern void ciw_stop(void);
extern void apclone_start(const uint8_t *, const posei_apclone_req_t *, uint16_t);
extern void apclone_stop(void);
extern void karma_start(const uint8_t *, const posei_karma_req_t *, uint16_t);
extern void karma_stop(void);

/* One radio, so only one active-TX / SoftAP job at a time. Each feature's
 * *_start() already pre-empts a second instance of ITSELF; this stops the
 * OTHER TX/SoftAP jobs before a new one takes the radio, so e.g. starting
 * KARMA can't leave a beacon-spam loop fighting it for the air. Stops are
 * just volatile-flag sets (non-blocking), safe to call from the recv
 * callback. Passive sniffers are left alone — unchanged from the tested
 * Tier 1 behavior. */
static void c5_stop_tx_softap_jobs(void)
{
    beacon_spam_stop();
    ciw_stop();
    apclone_stop();
    karma_stop();
    wifi_attacker_deauth_stop();
}

static char s_node_name[12] = NODE_NAME_UNKNOWN;

const char *c5_node_name(void) { return s_node_name; }

/* Capability bitfield, identical to what the Yo-Ho-Ho advertises (ETH tracks the
 * live wired link). Single source of truth, reused by send_yohoho and the
 * web UI's status page. */
uint8_t c5_caps(void)
{
    uint8_t caps = POSEI_CAP_WIFI24 | POSEI_CAP_WIFI5 | POSEI_CAP_BLE | POSEI_CAP_154;
    if (node_host_eth_link_up()) caps |= POSEI_CAP_ETH;  /* NODE-HOST wired uplink */
    return caps;
}

static void send_yohoho(void)
{
    posei_msg_t msg;
    memset(&msg, 0, sizeof(msg));
    msg.magic   = POSEI_MAGIC;
    msg.version = POSEI_VERSION;
    msg.type    = POSEI_TYPE_YOHOHO;

    posei_yohoho_t *h = (posei_yohoho_t *)msg.payload;
    strncpy(h->name, s_node_name, sizeof(h->name) - 1);
    h->heap_kb        = esp_get_free_heap_size() / 1024;
    h->role           = 1;  /* c5 node */
    h->has_5g         = 1;
    h->has_ieee802154 = 1;
    h->caps           = c5_caps();
    msg.payload_len = sizeof(posei_yohoho_t);

    /* v5: send header + used payload only (not the full 1 KB struct). */
    proto_send_broadcast(&msg);
}

/* Suspended during a scan so the WiFi driver can hop channels +
 * switch bands freely. ESP-NOW transmits while scanning will lock
 * the radio to the current channel and starve the scanner. */
volatile bool g_pause_yohoho = false;

static void yohoho_task(void *_)
{
    uint32_t n = 0;
    while (1) {
        if (!g_pause_yohoho) {
            send_yohoho();
            if ((n & 1) == 0) {
                uint8_t pc = 0;
                wifi_second_chan_t sc;
                esp_wifi_get_channel(&pc, &sc);
#if NODE_HOST_ETH_AUTOSTART
                /* NODE-HOST build: surface the Ethernet state (link, IP and its
                 * source) on the periodic line so it's visible without catching
                 * the boot log. Stock builds keep the original line verbatim. */
                char eth[48];
                node_host_eth_status_str(eth, sizeof(eth));
                ESP_LOGI(TAG, "yo-ho-ho #%lu ch=%u %s", (unsigned long)n, pc, eth);
#else
                ESP_LOGI(TAG, "yo-ho-ho #%lu ch=%u", (unsigned long)n, pc);
#endif
            }
            n++;
        }
        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}

struct scan_req_t { uint8_t mac[6]; uint16_t dur; uint16_t seq; };
static volatile bool s_scan_running = false;
static volatile uint16_t s_last_scan_seq = 0xFFFF;

static void scan_task(void *arg)
{
    struct scan_req_t *sr = (struct scan_req_t *)arg;
    g_pause_yohoho = true;       /* freeze ESP-NOW so scan can hop */
    wifi_scanner_run(sr->mac, sr->dur, sr->seq);
    g_pause_yohoho = false;
    s_scan_running = false;
    /* Recon finished — flash the completion blip, which auto-returns the LED
     * to idle. Without this the LED would stay stuck in SCAN until a STOP. */
    led_fx_set(LED_MODE_DONE);
    free(sr);
    vTaskDelete(NULL);
}

/* Last controller (S3) MAC seen on the air. A web-issued command has no
 * ESP-NOW sender, so it directs any streamed response here (falling back to
 * broadcast when nothing has been heard yet — see web_ui.c). */
static uint8_t s_last_ctrl[6];
static volatile bool s_have_ctrl = false;

bool c5_last_controller(uint8_t out[6])
{
    if (!s_have_ctrl) return false;
    memcpy(out, s_last_ctrl, 6);
    return true;
}

static void on_recv(const esp_now_recv_info_t *info,
                    const uint8_t *data, int len)
{
    /* v5: variable-length frame. Validate the fixed header, then bound the
     * declared payload against what arrived before any case reads m->payload.
     * `m` aliases `data` directly (no 1 KB copy on the Wi-Fi task stack); each
     * case checks m->payload_len >= its req size, all within what this proves
     * is present. */
    if (len < (int)POSEI_HEADER_SZ) return;
    const posei_msg_t *m = (const posei_msg_t *)data;
    if (m->magic != POSEI_MAGIC || m->version != POSEI_VERSION) return;
    if (m->payload_len > POSEI_PAYLOAD_MAX) return;
    if ((int)(POSEI_HEADER_SZ + m->payload_len) > len) return;

    /* Frames the C5 is not the consumer of still reach it over broadcast
     * ESP-NOW: other nodes' Yo-Ho-Ho (type 1) and the GODZILLA detection publishes
     * (types 60/61, and the C5->S3 response range in general). A live GODZILLA
     * emits these several times a second, which otherwise printed a paired
     * INFO + "unknown CMD" warning for each. Drop them quietly here — before
     * peering the sender (no point unicast-peering a node we never reply to,
     * and it kept the small ESP-NOW peer table filling with every broadcaster)
     * and before the per-command INFO log. Only genuine S3->C5 commands
     * (10..39) go past this; an unrecognized value in that command range still
     * warns below. */
    if (m->type == POSEI_TYPE_YOHOHO || m->type >= POSEI_TYPE_RESP_PONG) {
        ESP_LOGD(TAG, "ignore non-command type=%u seq=%u from %02x:%02x:...",
                 m->type, m->seq, info->src_addr[0], info->src_addr[1]);
        return;
    }

    /* Ensure sender is in peer table so we can reply directed. */
    if (!esp_now_is_peer_exist(info->src_addr)) {
        esp_now_peer_info_t pi = { 0 };
        memcpy(pi.peer_addr, info->src_addr, 6);
        pi.channel = 0;
        pi.encrypt = false;
        esp_now_add_peer(&pi);
    }

    memcpy(s_last_ctrl, info->src_addr, 6);
    s_have_ctrl = true;

    c5_dispatch(info->src_addr, m);
}

/* Execute one validated command. Shared by on_recv (over-the-air) and the web
 * UI, so both paths hit the identical handlers. `src` is where a streamed
 * response is sent. */
void c5_dispatch(const uint8_t *src, const posei_msg_t *m)
{
    ESP_LOGI(TAG, "cmd type=%u seq=%u from %02x:%02x:...",
             m->type, m->seq, src[0], src[1]);

    switch (m->type) {
    case POSEI_TYPE_CMD_PING: {
        led_fx_set(LED_MODE_PING);
        posei_msg_t pong;
        memset(&pong, 0, sizeof(pong));
        pong.magic   = POSEI_MAGIC;
        pong.version = POSEI_VERSION;
        pong.type    = POSEI_TYPE_RESP_PONG;
        pong.seq     = m->seq;
        pong.payload_len = 0;
        proto_send_to(src, &pong);   /* v5: 10-byte frame on air */
        break;
    }
    case POSEI_TYPE_CMD_SCAN_5G:
    case POSEI_TYPE_CMD_SCAN_2G: {
        /* De-dup: ESP-NOW occasionally delivers the same cmd twice.
         * Same seq → ignore the retransmit. Also refuse to stack scan
         * tasks — the driver rejects back-to-back esp_wifi_scan_start
         * calls with ESP_ERR_WIFI_STATE and the second task returns 0
         * APs instantly, hiding real results. */
        if (s_scan_running) { ESP_LOGW(TAG, "scan busy, drop seq=%u", m->seq); break; }
        if (m->seq == s_last_scan_seq) { ESP_LOGW(TAG, "dup seq=%u, drop", m->seq); break; }
        s_last_scan_seq = m->seq;
        s_scan_running  = true;
        led_fx_set(LED_MODE_SCAN);
        uint16_t dur = 150;
        if (m->payload_len >= sizeof(posei_scan_req_t)) {
            const posei_scan_req_t *r = (const posei_scan_req_t *)m->payload;
            dur = r->duration_ms;
        }
        struct scan_req_t *sr = malloc(sizeof(*sr));
        if (sr) {
            memcpy(sr->mac, src, 6);
            sr->dur = dur;
            sr->seq = m->seq;
            /* Unwind on spawn failure — otherwise s_scan_running stays true
             * and every later scan is refused as "busy" until reboot, and sr
             * leaks. */
            if (xTaskCreate(scan_task, "scan", 4096, sr, 4, NULL) != pdPASS) {
                ESP_LOGE(TAG, "scan task create failed");
                free(sr);
                s_scan_running = false;
                led_fx_set(LED_MODE_ERROR);
            }
        } else {
            s_scan_running = false;
            led_fx_set(LED_MODE_ERROR);
        }
        break;
    }
    case POSEI_TYPE_CMD_SCAN_ZB: {
        led_fx_set(LED_MODE_SCAN);
        uint8_t ch = 0xFF;
        if (m->payload_len >= 1) ch = m->payload[0];
        zb_sniffer_start(src, ch, m->seq);
        break;
    }
    case POSEI_TYPE_CMD_DEAUTH: {
        if (m->payload_len < (int)sizeof(posei_deauth_req_t)) break;
        c5_stop_tx_softap_jobs();
        led_fx_set(LED_MODE_ATTACK);
        const posei_deauth_req_t *r = (const posei_deauth_req_t *)m->payload;
        wifi_attacker_deauth(src, r, m->seq);
        break;
    }
    case POSEI_TYPE_CMD_PMKID: {
        if (m->payload_len < (int)sizeof(posei_pmkid_req_t)) break;
        led_fx_set(LED_MODE_SCAN);
        const posei_pmkid_req_t *r = (const posei_pmkid_req_t *)m->payload;
        pmkid_capture_start(src, r, m->seq);
        break;
    }
    case POSEI_TYPE_CMD_HS_CAPTURE: {
        if (m->payload_len < (int)sizeof(posei_hs_req_t)) break;
        led_fx_set(LED_MODE_SCAN);
        const posei_hs_req_t *r = (const posei_hs_req_t *)m->payload;
        hs_capture_start(src, r, m->seq);
        break;
    }
    case POSEI_TYPE_CMD_PROBE_SNIFF: {
        if (m->payload_len < (int)sizeof(posei_probe_sniff_req_t)) break;
        led_fx_set(LED_MODE_SCAN);
        const posei_probe_sniff_req_t *r = (const posei_probe_sniff_req_t *)m->payload;
        probe_sniffer_start(src, r, m->seq);
        break;
    }
    case POSEI_TYPE_CMD_DEAUTH_DETECT: {
        if (m->payload_len < (int)sizeof(posei_deauth_detect_req_t)) break;
        led_fx_set(LED_MODE_SCAN);
        const posei_deauth_detect_req_t *r = (const posei_deauth_detect_req_t *)m->payload;
        deauth_detect_start(src, r, m->seq);
        break;
    }
    case POSEI_TYPE_CMD_CLIENTS_HUNT:
    case POSEI_TYPE_CMD_CLIENTS_AP: {
        if (m->payload_len < (int)sizeof(posei_clients_req_t)) break;
        led_fx_set(LED_MODE_SCAN);
        const posei_clients_req_t *r = (const posei_clients_req_t *)m->payload;
        clients_hunt_start(src, r, m->seq);
        break;
    }
    case POSEI_TYPE_CMD_SPECTRUM: {
        if (m->payload_len < (int)sizeof(posei_spectrum_req_t)) break;
        led_fx_set(LED_MODE_SCAN);
        const posei_spectrum_req_t *r = (const posei_spectrum_req_t *)m->payload;
        spectrum_start(src, r, m->seq);
        break;
    }
    case POSEI_TYPE_CMD_BEACON_SPAM: {
        if (m->payload_len < (int)sizeof(posei_beacon_spam_req_t)) break;
        c5_stop_tx_softap_jobs();
        led_fx_set(LED_MODE_ATTACK);
        const posei_beacon_spam_req_t *r = (const posei_beacon_spam_req_t *)m->payload;
        beacon_spam_start(src, r, m->seq);
        break;
    }
    case POSEI_TYPE_CMD_CIW: {
        if (m->payload_len < (int)sizeof(posei_ciw_req_t)) break;
        c5_stop_tx_softap_jobs();
        led_fx_set(LED_MODE_ATTACK);
        const posei_ciw_req_t *r = (const posei_ciw_req_t *)m->payload;
        ciw_start(src, r, m->seq);
        break;
    }
    case POSEI_TYPE_CMD_APCLONE: {
        if (m->payload_len < (int)sizeof(posei_apclone_req_t)) break;
        c5_stop_tx_softap_jobs();
        led_fx_set(LED_MODE_ATTACK);
        const posei_apclone_req_t *r = (const posei_apclone_req_t *)m->payload;
        apclone_start(src, r, m->seq);
        break;
    }
    case POSEI_TYPE_CMD_KARMA: {
        if (m->payload_len < (int)sizeof(posei_karma_req_t)) break;
        c5_stop_tx_softap_jobs();
        led_fx_set(LED_MODE_SCAN);
        const posei_karma_req_t *r = (const posei_karma_req_t *)m->payload;
        karma_start(src, r, m->seq);
        break;
    }
    case POSEI_TYPE_CMD_STOP:
        led_fx_set(LED_MODE_DONE);   /* success blip, then auto-returns to idle */
        zb_sniffer_stop();
        pmkid_capture_stop();
        hs_capture_stop();
        /* POS-AUDIT-119: deauth previously had no stop path at all — a
         * targeted or broadcast burst (up to 60 s from the Cardputer's
         * live dashboard) ran to completion regardless of CMD_STOP, so
         * ESC/pause on the Cardputer side did nothing until the full
         * duration elapsed. */
        wifi_attacker_deauth_stop();
        probe_sniffer_stop();
        deauth_detect_stop();
        clients_hunt_stop();
        spectrum_stop();
        /* Tier 2 TX/SoftAP features. Note: for APCLONE/KARMA on a non-1
         * channel, a mid-run STOP only lands when the control link is
         * reachable (AP on ch 1); otherwise the 5-min safety cap is the
         * backstop — see softap.h's control-link caveat. */
        beacon_spam_stop();
        ciw_stop();
        apclone_stop();
        karma_stop();
        break;
    case POSEI_TYPE_CMD_TIMESET: {
        /* Receive-only wall-clock set from the S3 (passive: the node transmits
         * nothing in response, so the passive rule holds). Apply the UTC epoch
         * to the system clock so any timestamp the node emits — and, on an
         * RTC-less node, its SD/Recon rows — stop reading as unset. The S3
         * runs UTC and tz_offset_min is display-only; the headless C5 has no
         * display, so tz is accepted but not applied to a TZ env. */
        if (m->payload_len < (int)sizeof(posei_timeset_t)) break;
        const posei_timeset_t *r = (const posei_timeset_t *)m->payload;
        struct timeval tv = { .tv_sec = (time_t)r->epoch, .tv_usec = 0 };
        settimeofday(&tv, NULL);
        led_fx_set(LED_MODE_DONE);
        ESP_LOGI(TAG, "timeset epoch=%u tz=%d",
                 (unsigned)r->epoch, (int)r->tz_offset_min);
        break;
    }
    default:
        ESP_LOGW(TAG, "unknown CMD type=%u seq=%u", m->type, m->seq);
        break;
    }
}

void app_main(void)
{
    /* On-air name from MAC (node_name.h): "NODE-XXXX", or "BUOY-XXXX" on a
     * wired W5500 build (Node:Buoy). Was "POD-XXXX", before that "C5-XXXX". */
    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
#if NODE_HOST_ETH_AUTOSTART
    buoy_name_from_mac(s_node_name, sizeof(s_node_name), mac);
#else
    node_name_from_mac(s_node_name, sizeof(s_node_name), mac);
#endif

    ESP_ERROR_CHECK(nvs_flash_init());
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    wifi_init_config_t wcfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&wcfg));
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));

    /* Country code drives which channels the driver will scan and whether
     * 5 GHz is active or passive. 'US' enables full UNII-1 / UNII-2A /
     * UNII-3 active scanning (channels 36-48, 52-64 DFS, 100-144 DFS,
     * 149-165) — that's what we need to actually see 5 GHz APs in a
     * 600ms dwell. POLICY_AUTO means if a beacon announces a different
     * country, the driver will adapt to the local rules.
     *
     * Prior version used cc='01' for nchan=13 on 2.4 GHz (channels 12/13
     * used outside US), but '01' forces passive-only on 5 GHz which
     * silently dropped most 5G APs. Net: 'US' is the right default for
     * a pentest scanner — we see EVERYTHING the attacker needs. */
    wifi_country_t country = {
        .cc = "US",
        .schan = 1,
        .nchan = 11,
        .policy = WIFI_COUNTRY_POLICY_AUTO,
    };
    esp_wifi_set_country(&country);

    ESP_ERROR_CHECK(esp_wifi_start());

    /* Crank TX to the API ceiling (84 = 21 dBm) for stronger deauth / scan
     * reach. esp_wifi_set_max_tx_power must be called after esp_wifi_start. */
    esp_wifi_set_max_tx_power(84);
    {
        int8_t tx_now = 0;
        esp_wifi_get_max_tx_power(&tx_now);
        ESP_LOGI(TAG, "max_tx_power set: %d (%.2f dBm)", (int)tx_now, tx_now / 4.0f);
    }

    /* Lock the C5 to 2.4 GHz channel 1 so ESP-NOW has a real channel
     * to transmit on. Without this, a not-connected STA in AUTO band
     * mode sits at channel=0 → esp_wifi_get_channel returns 0 → Yo-Ho-Hos
     * never reach POSEIDON. POSEIDON defaults to channel 1 when it's
     * also unassociated, so this gives us a shared channel for
     * discovery. Scans override this temporarily while sweeping and
     * restore it when done. */
    esp_wifi_set_channel(1, WIFI_SECOND_CHAN_NONE);

    /* NOW we can set band mode — the call fails with WIFI_NOT_STARTED
     * if called before esp_wifi_start(). Setting AUTO explicitly in
     * case the chip booted in a restricted default. */
    esp_err_t bm_err = esp_wifi_set_band_mode(WIFI_BAND_MODE_AUTO);
    ESP_LOGI(TAG, "set_band_mode AUTO: %s", esp_err_to_name(bm_err));
    wifi_band_mode_t bm = WIFI_BAND_MODE_AUTO;
    esp_wifi_get_band_mode(&bm);
    ESP_LOGI(TAG, "band_mode is now: %d (1=2G_ONLY 2=5G_ONLY 3=AUTO)", (int)bm);

    /* Force per-band protocol sets. esp_wifi_set_protocol() can't be
     * used under band_mode AUTO — you get WIFI_ERR_NOT_SUPPORTED. Must
     * go through the per-band wifi_protocols_t struct via
     * esp_wifi_set_protocols(). Without this the 5 GHz RX path may stay
     * cold even though channel_bitmap allows scanning there; symptom is
     * "5G scan done, 0 APs" while 2.4 GHz returns normally. */
    wifi_protocols_t protos = {
        .ghz_2g = WIFI_PROTOCOL_11B | WIFI_PROTOCOL_11G |
                  WIFI_PROTOCOL_11N | WIFI_PROTOCOL_11AX,
        .ghz_5g = WIFI_PROTOCOL_11A | WIFI_PROTOCOL_11N |
                  WIFI_PROTOCOL_11AC | WIFI_PROTOCOL_11AX,
    };
    esp_err_t proto_err = esp_wifi_set_protocols(WIFI_IF_STA, &protos);
    ESP_LOGI(TAG, "set_protocols 2g=0x%02x 5g=0x%02x: %s",
             protos.ghz_2g, protos.ghz_5g, esp_err_to_name(proto_err));
    wifi_protocols_t got = { 0 };
    esp_wifi_get_protocols(WIFI_IF_STA, &got);
    ESP_LOGI(TAG, "protocols now: 2g=0x%02x 5g=0x%02x", got.ghz_2g, got.ghz_5g);

    ESP_ERROR_CHECK(esp_now_init());
    ESP_ERROR_CHECK(esp_now_register_recv_cb(on_recv));

    /* v5 rollout check: confirm ESP-NOW v2 negotiated on the C5. v2 is what
     * lifts the single-frame cap past 250 bytes, which the v5 wire layout now
     * uses. The C5's Wi-Fi 6 stack is newer than the S3's, so don't assume
     * parity — log it and compare against the S3's boot line. 2 = OK; 1 = v1
     * only, and any frame larger than ~240 bytes will fail to send. */
    {
        uint32_t enow_ver = 0;
        if (esp_now_get_version(&enow_ver) == ESP_OK)
            ESP_LOGI(TAG, "ESP-NOW version=%lu (need 2 for v5 large frames)",
                     (unsigned long)enow_ver);
        else
            ESP_LOGW(TAG, "esp_now_get_version() unavailable");
    }

    /* Add broadcast as a peer so we can send Yo-Ho-Hos. */
    esp_now_peer_info_t pi = { 0 };
    memcpy(pi.peer_addr, BROADCAST_MAC, 6);
    esp_now_add_peer(&pi);

    led_fx_init();
    led_fx_set(LED_MODE_BOOT);   /* visible confirmation a fresh flash booted */

    ESP_LOGI(TAG, "POSEIDON C5 Node '%s' online", s_node_name);
    /* 4096 (was 3072): send_yohoho() now stack-allocates a v5 posei_msg_t
     * (~1 KB with POSEI_PAYLOAD_MAX=1024) instead of the old ~239-byte one. */
    xTaskCreate(yohoho_task, "yo-ho-ho", 4096, NULL, 4, NULL);

#if NODE_HOST_ETH_AUTOSTART
    /* NODE-HOST: opt-in wired Ethernet (W5500) + SNTP. Off by default so a
     * plain C5 node without the hat is unchanged. See node_host_eth.h. */
    node_host_eth_start();
#endif

#if C5_WEB_UI
    /* Onboard HTTP status/control UI, served over the wired link. Off by
     * default; --gc-sections drops it from the stock image. It binds on all
     * netifs but answers only requests arriving on the Ethernet IP, so the
     * transient offensive SoftAP never exposes it. See web_ui.h. */
    web_ui_start();
#endif

    while (1) vTaskDelay(portMAX_DELAY);
}
