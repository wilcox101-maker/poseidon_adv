/*
 * gz_link.cpp — GODZILLA node ESP-NOW link (task 3a).
 *
 * Mirrors c5_node's ESP-NOW bring-up and Yo-Ho-Ho on the Arduino/pioarduino side:
 * STA mode pinned to the C5 link channel, esp_now_init, a broadcast peer, and
 * a Yo-Ho-Ho beacon. ESP-NOW v2 is auto-negotiated on IDF >= 5.4 (this tree runs
 * 5.5.4), which the v5 wire layout needs for the larger detection batches in
 * 3b/3c; the Yo-Ho-Ho itself is tiny and fits either version.
 */
#include <esp_heap_caps.h>
#include "gz_link.h"
#include "gz_yohoho.h"
#include "gz_timeset.h"   /* CMD_TIMESET epoch validation (pure) */

#include <Arduino.h>
#include <string.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <esp_mac.h>

static const uint8_t GZ_BROADCAST[6] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };

/* Upper bound on how long gz_link_send() waits for a publish to actually air
 * before it moves the radio off the C5 link channel (task 3c hops). 10-20 ms
 * per the P2a advice; bounded so a lost send-callback can never stall the loop. */
#define GZ_SEND_WAIT_MS 15u

/* Set false just before each esp_now_send(), set true by the send callback when
 * the frame has left the air. Written by the Wi-Fi driver's send-cb context and
 * polled by the main loop — volatile, single-writer, no lock needed. */
static volatile bool s_send_done = false;

/* CMD_TIMESET latch: the receive callback validates and stores the pushed epoch
 * + tz here; the UI task drains it via gz_link_take_timeset() and sets the RTC.
 * No I2C in the callback context. Written in the Wi-Fi recv-cb context, read on
 * the UI task — volatile; last write wins (a newer time-set simply supersedes). */
static volatile bool     s_timeset_pending = false;
static volatile uint32_t s_timeset_epoch   = 0;
static volatile int16_t  s_timeset_tz       = 0;

/* IDF >= 5.5 signature: the send callback gets wifi_tx_info_t, not the peer
 * MAC (esp_now_send_cb_t in esp_now.h). We only need "it aired". */
static void gz_on_sent(const wifi_tx_info_t *tx_info, esp_now_send_status_t status)
{
    (void)tx_info;
    (void)status;
    s_send_done = true;
}

/* Passive node: validate the fixed header and otherwise ignore. P1 is
 * fire-and-forget and takes no commands; detections flow node -> S3 only. A
 * callback is registered anyway so the stack has a home for inbound frames
 * (and so malformed frames are dropped cleanly rather than ignored blindly). */
static void gz_on_recv(const esp_now_recv_info_t *info,
                       const uint8_t *data, int len)
{
    (void)info;
    if (len < (int)POSEI_HEADER_SZ) return;
    const posei_msg_t *m = (const posei_msg_t *)data;
    if (m->magic != POSEI_MAGIC || m->version != POSEI_VERSION) return;
    if (m->payload_len > POSEI_PAYLOAD_MAX) return;
    if (len < (int)POSEI_HEADER_SZ + (int)m->payload_len) return;  /* full payload present */

    /* CMD_TIMESET (v5, additive): the Cardputer pushes this node's wall clock.
     * Receive-only — nothing transmits, the passive rule holds. Validate the
     * payload length and the epoch floor (reject a bogus / unset clock, the same
     * floor the sender uses), then latch it for the UI task to apply to the RTC.
     * Any other command is ignored: this node is fire-and-forget. */
    if (m->type == POSEI_TYPE_CMD_TIMESET) {
        if (m->payload_len < sizeof(posei_timeset_t)) return;
        posei_timeset_t ts;
        memcpy(&ts, m->payload, sizeof ts);           /* unaligned-safe copy */
        if (!gz_timeset_valid(ts.epoch)) return;      /* bogus / unset clock */
        s_timeset_epoch   = ts.epoch;
        s_timeset_tz      = ts.tz_offset_min;
        s_timeset_pending = true;                      /* drained by the UI task */
    }
}

void gz_link_init(void)
{
    WiFi.mode(WIFI_STA);                 /* STA up, never associated */
    esp_wifi_set_channel(GZ_LINK_CHANNEL, WIFI_SECOND_CHAN_NONE);

    esp_now_init();
    esp_now_register_recv_cb(gz_on_recv);
    esp_now_register_send_cb(gz_on_sent);

    esp_now_peer_info_t peer = {};
    memcpy(peer.peer_addr, GZ_BROADCAST, 6);
    peer.ifidx   = WIFI_IF_STA;
    peer.channel = 0;                    /* 0 = use the interface's current ch */
    peer.encrypt = false;
    esp_now_add_peer(&peer);
}

/* ---- link diagnostics (bench: the hub dropped the node, 2026-12-05) -------
 * Serial only, read-only. A failed esp_now_send is printed once per error
 * streak (and every 50th repeat), always. With -DGZ_LINK_DIAG=1 every Yo-Ho-Ho
 * also prints one line with the send tally, the scan channel and internal RAM. */
#ifndef GZ_LINK_DIAG
#define GZ_LINK_DIAG 0
#endif
static uint32_t s_diag_ok = 0, s_diag_fail = 0, s_diag_streak = 0;

static void gz_link_diag_note(bool ok)
{
    if (ok) { s_diag_ok++; s_diag_streak = 0; }
    else    { s_diag_fail++; s_diag_streak++; }
}

static void gz_link_diag_fail(esp_err_t err, uint8_t type, uint8_t scan_ch)
{
    if (s_diag_streak == 1 || s_diag_streak % 50u == 0)
        Serial.printf("[link] send FAIL %s (0x%x) type=%u scan_ch=%u streak=%lu heap_int=%u\n",
                      esp_err_to_name(err), (unsigned)err, (unsigned)type,
                      (unsigned)scan_ch, (unsigned long)s_diag_streak,
                      (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
}

bool gz_link_send(const posei_msg_t *m)
{
    /* Return to the C5 link channel for the transmit, then restore whatever
     * channel the Wi-Fi scanner is dwelling on (task 3c hops 1..13). ESP-NOW
     * only reaches the S3 on its channel, so a publish sent mid-hop would be
     * lost. All sends run on the main loop, single-threaded with the hopper,
     * so there is no race with the channel changes. On a node that is not
     * hopping (3a/3b) the channel is already 1 and this is a no-op. */
    uint8_t prim = GZ_LINK_CHANNEL;
    wifi_second_chan_t sec = WIFI_SECOND_CHAN_NONE;
    esp_wifi_get_channel(&prim, &sec);
    bool off_channel = (prim != GZ_LINK_CHANNEL);

    if (off_channel) esp_wifi_set_channel(GZ_LINK_CHANNEL, WIFI_SECOND_CHAN_NONE);

    s_send_done = false;                 /* arm before the send, not after */
    esp_err_t err = esp_now_send(GZ_BROADCAST, (const uint8_t *)m, posei_wire_len(m));
    bool ok = (err == ESP_OK);
    gz_link_diag_note(ok);
    if (!ok) gz_link_diag_fail(err, m->type, prim);

    if (off_channel) {
        /* esp_now_send() only queues the frame; restoring the scan channel
         * immediately could move the radio before it airs. Wait for the send
         * callback, bounded by GZ_SEND_WAIT_MS so a dropped callback can't
         * stall the loop. Only needed when hopping — on ch1 we stay put. */
        uint32_t t0 = millis();
        while (!s_send_done && (uint32_t)(millis() - t0) < GZ_SEND_WAIT_MS)
            delay(1);
        esp_wifi_set_channel(prim, sec);
    }
    return ok;
}

/* Wi-Fi STA MAC, read once from eFuse (esp_read_mac works before Wi-Fi init). */
static const uint8_t *gz_link_sta_mac(void)
{
    static uint8_t mac[6];
    static bool have = false;
    if (!have) have = (esp_read_mac(mac, ESP_MAC_WIFI_STA) == ESP_OK);
    return have ? mac : nullptr;
}

const char *gz_link_node_name(void)
{
    static char name[NODE_NAME_LEN];
    node_name_from_mac(name, sizeof(name), gz_link_sta_mac());
    return name;
}

void gz_link_send_yohoho(void)
{
    posei_msg_t msg;
    memset(&msg, 0, sizeof(msg));
    msg.magic   = POSEI_MAGIC;
    msg.version = POSEI_VERSION;
    msg.type    = POSEI_TYPE_YOHOHO;
    gz_build_yohoho((posei_yohoho_t *)msg.payload, ESP.getFreeHeap() / 1024,
                   gz_link_sta_mac());
    msg.payload_len = sizeof(posei_yohoho_t);
    bool ok = gz_link_send(&msg);
#if GZ_LINK_DIAG
    uint8_t ch = 0; wifi_second_chan_t sec;
    esp_wifi_get_channel(&ch, &sec);
    Serial.printf("[link] t=%lus yo-ho-ho %s | sends ok=%lu fail=%lu | ch=%u | heap_int=%u min=%u blk=%u\n",
                  (unsigned long)(millis() / 1000u), ok ? "ok" : "FAIL",
                  (unsigned long)s_diag_ok, (unsigned long)s_diag_fail, (unsigned)ch,
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                  (unsigned)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL),
                  (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL));
#else
    (void)ok;
#endif
}

bool gz_link_take_timeset(uint32_t *epoch, int16_t *tz_offset_min)
{
    if (!s_timeset_pending) return false;
    s_timeset_pending = false;                 /* consume before reading the values */
    if (epoch)         *epoch = s_timeset_epoch;
    if (tz_offset_min) *tz_offset_min = s_timeset_tz;
    return true;
}
