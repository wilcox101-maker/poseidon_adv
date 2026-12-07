/*
 * stubs.cpp — host sample-data backing for the gallery render harness.
 * Replaces the device-side stores (gz_radar_store / gz_ble_lab_store / gz_clock)
 * with fixed, obviously-synthetic sample data. No real MACs, SSIDs or locations.
 */
#include "gz_radar.h"
#include "gz_radar_store.h"
#include "gz_hunt.h"
#include "gz_ble_lab.h"
#include "gz_ble_lab_store.h"
#include "gz_rtc.h"
#include "gz_clock.h"
#include <string.h>

#define NOW_MS 134000u   /* must match render.cpp's `now` */

/* ---- radar / signals table ---------------------------------------------- */
int gz_radar_snapshot(gz_radar_row_t *out, int max)
{
    struct S { uint8_t a[6]; uint8_t kind, aux; int8_t rssi; uint8_t fam; uint16_t hits; uint32_t seen; };
    static const S s[] = {
        {{0xDE,0xAD,0x00,0x01,0x24,0x7A}, GZ_RADAR_WIFI, 6,  -42, POSEI_DET_FAM_FLOCK,       210, 134000},
        {{0xC0,0xFF,0xEE,0x00,0x51,0x09}, GZ_RADAR_BLE,  1,  -66, POSEI_DET_FAM_AIRTAG,       88, 133200},
        {{0x02,0x00,0x00,0xA1,0xB2,0xC3}, GZ_RADAR_WIFI, 11, -55, POSEI_DET_FAM_WIFI_AP,     512, 132000},
        {{0xDE,0xAD,0x00,0x07,0x19,0x3D}, GZ_RADAR_WIFI, 6,  -74, POSEI_DET_FAM_REMOTEID,     33, 131000},
        {{0xC0,0xFF,0xEE,0x10,0x44,0x5A}, GZ_RADAR_BLE,  1,  -81, POSEI_DET_FAM_TILE,         19, 128000},
        {{0x06,0x11,0x22,0x33,0x44,0x55}, GZ_RADAR_BLE,  0,  -60, POSEI_DET_FAM_BLE_GENERIC, 140, 130500},
        {{0x02,0x00,0x00,0x77,0x88,0x99}, GZ_RADAR_WIFI, 1,  -70, POSEI_DET_FAM_WIFI_STA,     61, 129000},
        {{0xC0,0xFF,0xEE,0x20,0x66,0x7B}, GZ_RADAR_BLE,  1,  -86, POSEI_DET_FAM_SMARTTAG,     12, 108000},
        {{0x06,0xAB,0xCD,0xEF,0x00,0x12}, GZ_RADAR_BLE,  0,  -77, POSEI_DET_FAM_IBEACON,      45, 120000},
    };
    int n = (int)(sizeof(s) / sizeof(s[0]));
    if (n > max) n = max;
    memset(out, 0, sizeof(gz_radar_row_t) * (size_t)n);
    for (int i = 0; i < n; ++i) {
        memcpy(out[i].addr, s[i].a, 6);
        out[i].kind = s[i].kind; out[i].aux = s[i].aux; out[i].rssi = s[i].rssi;
        out[i].family = s[i].fam; out[i].hits = s[i].hits; out[i].last_seen_ms = s[i].seen;
    }
    return n;
}

bool gz_radar_store_hunt_select(uint8_t kind, const uint8_t addr[6]) { (void)kind; (void)addr; return true; }
void gz_radar_store_hunt_clear(void) {}

void gz_radar_store_hunt_snapshot(gz_hunt_t *out)
{
    gz_hunt_clear(out);
    gz_radar_row_t row; memset(&row, 0, sizeof row);
    const uint8_t a[6] = {0xC0,0xFF,0xEE,0x00,0x51,0x09};
    memcpy(row.addr, a, 6); row.kind = GZ_RADAR_BLE; row.aux = 1;
    row.family = POSEI_DET_FAM_AIRTAG; row.rssi = -52;
    gz_hunt_select(out, &row);
    static const int8_t tr[] = {
        -78,-77,-79,-75,-74,-72,-73,-70,-68,-69,-66,-64,-65,-63,-61,
        -62,-60,-58,-59,-57,-56,-55,-54,-56,-53,-52,-54,-51,-50,-52
    };
    int m = (int)(sizeof(tr) / sizeof(tr[0]));
    for (int i = 0; i < m; ++i)
        gz_hunt_push(out, tr[i], NOW_MS - (uint32_t)(m - 1 - i) * 1000u);
}

/* ---- BLE lab table ------------------------------------------------------- */
int gz_ble_lab_snapshot(gz_lab_row_t *out, int max)
{
    struct L { uint8_t a[6]; uint8_t atype; int8_t rssi; uint16_t seen; uint32_t last; uint8_t len; uint8_t pl[16]; };
    static const L s[] = {
        {{0xC0,0xFF,0xEE,0x00,0x51,0x09},1,-66, 88,133200, 9, {0x02,0x01,0x06, 0x05,0x09,'T','a','g'}},
        {{0x06,0x11,0x22,0x33,0x44,0x55},0,-60,140,130500,11, {0x02,0x01,0x1A, 0x07,0x09,'S','e','n','s','r'}},
        {{0x06,0xAB,0xCD,0xEF,0x00,0x12},0,-77, 45,120000,12, {0x02,0x01,0x06, 0x08,0x09,'B','e','a','c','o','n'}},
        {{0xC0,0xFF,0xEE,0x10,0x44,0x5A},1,-81, 19,128000, 5, {0x02,0x01,0x04, 0x00}},
        {{0xC0,0xFF,0xEE,0x20,0x66,0x7B},1,-86, 12,108000, 8, {0x02,0x01,0x06, 0x04,0x09,'T','g','4'}},
    };
    int n = (int)(sizeof(s) / sizeof(s[0]));
    if (n > max) n = max;
    memset(out, 0, sizeof(gz_lab_row_t) * (size_t)n);
    for (int i = 0; i < n; ++i) {
        memcpy(out[i].addr, s[i].a, 6);
        out[i].atype = s[i].atype; out[i].rssi = s[i].rssi; out[i].seen = s[i].seen;
        out[i].last_ms = s[i].last; out[i].len = s[i].len;
        memcpy(out[i].payload, s[i].pl, s[i].len <= GZ_LAB_PAYLOAD ? s[i].len : GZ_LAB_PAYLOAD);
    }
    return n;
}

/* ---- clock --------------------------------------------------------------- */
bool gz_clock_now(uint32_t now_ms, gz_datetime_t *out)
{
    (void)now_ms;
    out->year = 2026; out->month = 12; out->day = 5; out->weekday = 6; /* Saturday */
    out->hour = 10; out->minute = 9; out->second = 42; out->osc_stopped = false;
    return true;
}

/* ---- extra symbols referenced by the watch TU ---------------------------- */
#include "gz_status.h"
void gz_clock_publish(const gz_watch_clock_t *c) { (void)c; }
void gz_stats_snapshot(gz_status_t *out) { memset(out, 0, sizeof *out); out->rtc_ok = true; }

/* ---- Settings screen (customiser) ---------------------------------------- */
/* The customiser persists through gz_face_store (Arduino Preferences on the
 * device) and live-applies through gz_ui.cpp. Neither exists on the host:
 * load = factory defaults sanitised for this board, save / apply = no-ops. */
#include "ui/faces/gz_face_store.h"
#include "ui/faces/gz_face_caps.h"
#include "gz_ui.h"
void gz_face_store_load(gz_ui_settings_t *s)
{
    gz_ui_settings_defaults(s);
    gz_ui_settings_sanitise(s, GZ_FACE_BOARD_CAPS);
}
void gz_face_store_save(const gz_ui_settings_t *s) { (void)s; }
void gz_ui_apply_settings(const gz_ui_settings_t *s) { (void)s; }

/* ---- Alert log page ------------------------------------------------------ */
/* gz_ui_alert_history lives in gz_ui_alert.cpp on the device (PSPE #220).
 * Host: three synthetic events, newest first. Fake addresses only. */
#include "gz_alert_log.h"
int gz_ui_alert_history(gz_alert_event_t *out, int max, uint32_t *total)
{
    static const struct { uint8_t fam; int8_t peak; uint32_t ago_s, with_s; uint8_t a5; } k[] = {
        { POSEI_DET_FAM_AIRTAG,   -52,   40, 1080, 0x09 },
        { POSEI_DET_FAM_FLOCK,    -42,  600,    0, 0x7A },
        { POSEI_DET_FAM_SMARTTAG, -71, 2700,  240, 0x3C },
    };
    const uint32_t now = 134000u + 3000000u;
    int n = (int)(sizeof k / sizeof k[0]);
    if (total) *total = 7;
    if (!out) return 0;
    if (n > max) n = max;
    for (int i = 0; i < n; ++i) {
        memset(&out[i], 0, sizeof out[i]);
        const uint8_t a[6] = { 0xC0, 0xFF, 0xEE, 0x00, 0x51, k[i].a5 };
        memcpy(out[i].addr, a, 6);
        out[i].kind = GZ_RADAR_BLE;
        out[i].family = k[i].fam;
        out[i].peak_rssi = k[i].peak;
        out[i].raised_ms = now - k[i].ago_s * 1000u;
        out[i].with_you_ms = k[i].with_s * 1000u;
    }
    return n;
}
