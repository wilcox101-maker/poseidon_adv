/*
 * gz_list.h — the GODZILLA home list's pure half (list-view redesign,
 * docs/godzilla-list-view-design.md). The dial is retired; the home screen is
 * now a strength-ranked list over the unchanged gz_radar table.
 *
 * This header is the filter + sort + per-row formatting, with no LVGL and no
 * Arduino, so test_godzilla_list pins it off-device. gz_ui_list.cpp is only the
 * rendering.
 *
 * Honest by construction: every field here is one the node actually holds
 * (rssi, family, kind, last_seen). The hashed bearing the dial drew is gone.
 */
#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "gz_radar.h"   /* gz_radar_row_t, severity, family name, live, RSSI span */

/* Filter chips. "AP" is Wi-Fi rows classified as an access point
 * (POSEI_DET_FAM_WIFI_AP); "Alerts" is any surveillance/tracker family. There
 * is no AP/STA bit beyond the family, and no friendly device name, in the
 * radar row — so those are the honest chips the table can back. */
enum { GZ_LF_ALL = 0, GZ_LF_BLE, GZ_LF_WIFI, GZ_LF_AP, GZ_LF_ALERTS, GZ_LF_COUNT };

static inline const char *gz_list_filter_name(int f)
{
    switch (f) {
    case GZ_LF_BLE:    return "BLE";
    case GZ_LF_WIFI:   return "Wi-Fi";
    case GZ_LF_AP:     return "AP";
    case GZ_LF_ALERTS: return "Alerts";
    default:           return "All";
    }
}

/* Compact chip names for a narrow chip row (the 240 px ES3C28P, where
 * "Alerts 5" ran off the pill): "Wi-Fi" -> "WiFi", and Alerts becomes
 * `alert_glyph` (the UI passes the same warning glyph the top-bar badge uses).
 * A NULL glyph falls back to "!". */
static inline const char *gz_list_filter_label(int f, bool compact, const char *alert_glyph)
{
    if (!compact) return gz_list_filter_name(f);
    switch (f) {
    case GZ_LF_WIFI:   return "WiFi";
    case GZ_LF_ALERTS: return alert_glyph ? alert_glyph : "!";
    default:           return gz_list_filter_name(f);
    }
}

static inline bool gz_list_pass(const gz_radar_row_t *r, int f)
{
    switch (f) {
    case GZ_LF_BLE:    return r->kind == GZ_RADAR_BLE;
    case GZ_LF_WIFI:   return r->kind == GZ_RADAR_WIFI;
    case GZ_LF_AP:     return r->kind == GZ_RADAR_WIFI && r->family == POSEI_DET_FAM_WIFI_AP;
    case GZ_LF_ALERTS: return gz_radar_severity(r->family) != GZ_SEV_NEUTRAL;
    default:           return true;
    }
}

/* Count of live rows passing a filter — for the chip badges. */
static inline int gz_list_count(const gz_radar_row_t *rows, int n, uint32_t now, int f)
{
    int c = 0;
    for (int i = 0; i < n; ++i)
        if (gz_radar_live(&rows[i], now) && gz_list_pass(&rows[i], f)) ++c;
    return c;
}

/* Sort key, higher first. Strength always leads, except under Alerts, where
 * severity leads and strength breaks ties — a weak AirTag still matters. */
static inline long gz_list_rank(const gz_radar_row_t *r, int f)
{
    long rssi = (long)r->rssi + 128;          /* -dBm -> 0.. */
    if (rssi < 0) rssi = 0;
    if (rssi > 255) rssi = 255;
    if (f == GZ_LF_ALERTS) return ((long)gz_radar_severity(r->family) << 8) | rssi;
    return rssi;
}

static inline bool gz_list_is_pin(const gz_radar_row_t *r, uint8_t pk, const uint8_t pa[6])
{
    return pk != 0xFFu && r->kind == pk && memcmp(r->addr, pa, 6) == 0;
}

/* i before j? Pinned first, then rank, then address for a stable order (so a
 * row never swaps places with an equal one between refreshes). */
static inline bool gz_list_before(const gz_radar_row_t *rows, uint8_t i, uint8_t j,
                                  int f, uint8_t pk, const uint8_t pa[6])
{
    bool pi = gz_list_is_pin(&rows[i], pk, pa), pj = gz_list_is_pin(&rows[j], pk, pa);
    if (pi != pj) return pi;
    long ri = gz_list_rank(&rows[i], f), rj = gz_list_rank(&rows[j], f);
    if (ri != rj) return ri > rj;
    return memcmp(rows[i].addr, rows[j].addr, 6) < 0;
}

/* Build the display order: indices of the live rows passing `filter`, sorted
 * strongest-first (pin first). `pin_kind` 0xFF means no pin. `out` must hold
 * GZ_RADAR_MAX entries (the table's own cap); returns the count written. The
 * caller shows the first min(count, visible-rows). Insertion sort, n <= 48. */
static inline int gz_list_build(const gz_radar_row_t *rows, int n, uint32_t now,
                                int filter, uint8_t pin_kind, const uint8_t pin_addr[6],
                                uint8_t *out)
{
    int m = 0;
    for (int i = 0; i < n && m < GZ_RADAR_MAX; ++i) {
        if (!gz_radar_live(&rows[i], now)) continue;
        if (!gz_list_pass(&rows[i], filter)) continue;
        out[m++] = (uint8_t)i;
    }
    for (int a = 1; a < m; ++a) {
        uint8_t v = out[a];
        int b = a - 1;
        while (b >= 0 && gz_list_before(rows, v, out[b], filter, pin_kind, pin_addr)) {
            out[b + 1] = out[b];
            --b;
        }
        out[b + 1] = v;
    }
    return m;
}

/* Filled cells of a `cells`-wide strength bar, GZ_RADAR_RSSI_WEAK..STRONG. */
static inline int gz_list_bar(int8_t rssi, int cells)
{
    int v = rssi;
    if (v > GZ_RADAR_RSSI_STRONG) v = GZ_RADAR_RSSI_STRONG;
    if (v < GZ_RADAR_RSSI_WEAK)   v = GZ_RADAR_RSSI_WEAK;
    const int span = GZ_RADAR_RSSI_STRONG - GZ_RADAR_RSSI_WEAK;   /* 60 */
    int fill = ((v - GZ_RADAR_RSSI_WEAK) * cells + span / 2) / span;
    if (fill < 0) fill = 0;
    if (fill > cells) fill = cells;
    return fill;
}

/* Row title: the family name, or the MAC last-4 when the family is a bare
 * Unknown — never a blank "unknown". (A richer OUI-vendor lookup would need a
 * vendor table the FN8 flash can't spare; last-4 is the honest cheap identity.) */
static inline void gz_list_title(const gz_radar_row_t *r, char *out, size_t n)
{
    if (r->family == POSEI_DET_FAM_UNKNOWN)
        snprintf(out, n, "%02X:%02X", r->addr[4], r->addr[5]);
    else
        snprintf(out, n, "%s", gz_radar_family_name(r->family));
}

/* Row subtitle: the honest radio detail. */
static inline void gz_list_subtitle(const gz_radar_row_t *r, char *out, size_t n)
{
    if (r->kind == GZ_RADAR_WIFI)
        snprintf(out, n, "Wi-Fi  ch %u", (unsigned)r->aux);
    else
        snprintf(out, n, "BLE  %s", r->aux ? "random" : "public");
}

/* Right-aligned age: "now", "Ns", "Nm". */
static inline void gz_list_age(uint32_t age_ms, char *out, size_t n)
{
    uint32_t s = age_ms / 1000u;
    if (s < 1u)       snprintf(out, n, "now");
    else if (s < 60u) snprintf(out, n, "%lus", (unsigned long)s);
    else              snprintf(out, n, "%lum", (unsigned long)(s / 60u));
}

/* Severity accent RGB for the row's left edge; 0 means no accent (neutral). */
static inline uint32_t gz_list_accent(uint8_t family)
{
    switch (gz_radar_severity(family)) {
    case GZ_SEV_SURVEIL: return 0xFF4D5Au;   /* red   */
    case GZ_SEV_TRACKER: return 0xFFB020u;   /* amber */
    default:             return 0u;
    }
}
