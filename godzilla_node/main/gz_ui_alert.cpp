/*
 * gz_ui_alert.cpp — priority ALERT overlay (detection §4 item 6). See
 * gz_ui_alert.h. The decision logic is the pure gz_alert.h; this draws the
 * overlay and keeps the per-device re-alert cool-down.
 *
 * Layout is sized from gz_geom.h (#88 §3.2), so it is shape-safe on the round
 * 1.85B, the 410x502 AMOLED-2.06 and the 240x320 ES3C28P. [render] — Claudius
 * render-verifies the three boards.
 */
#include "gz_ui_alert.h"
#include "gz_alert.h"          /* pure gating + priority + rate-limit helpers */
#include "gz_alert_log.h"      /* on-device alert history ring */
#include "gz_radar_store.h"    /* gz_radar_snapshot */
#include "gz_radar.h"          /* severity, family name, row geometry */
#include "gz_geom.h"           /* the one geometry source */
#include "gz_list.h"           /* gz_list_bar: the same strength scale as Signals */

#include <stdio.h>
#include <Arduino.h>
#include <esp_heap_caps.h>
#include <string.h>

/* Bench diagnostics (link drop on an alert, 2026-12-05): -DGZ_LINK_DIAG=1
 * prints a serial line when an alert is raised or hidden. Off by default. */
#ifndef GZ_LINK_DIAG
#define GZ_LINK_DIAG 0
#endif

/* Deepwater palette + severity colours (shared values with gz_ui_radar.cpp). */
#define COL_ABYSS    0x031627
#define COL_FOAM     0xBDEBEB
#define COL_DIM      0x5E8CA8
#define COL_INK      0x02101C
#define COL_SURVEIL  0xFF4D5A   /* red   — surveillance / recording */
#define COL_TRACKER  0xFFB020   /* amber — trackers                 */

/* Overlay objects (children of the top layer). */
static lv_obj_t *s_panel;          /* full-screen cover, hidden when idle */
static lv_obj_t *s_bar;            /* severity header strip               */
static lv_obj_t *s_bar_lbl;        /* "PRIORITY ALERT"                    */
static lv_obj_t *s_fam;            /* family name (large)                 */
static lv_obj_t *s_sev;            /* SURVEILLANCE / TRACKER              */
static lv_obj_t *s_addr;           /* MAC                                 */
static lv_obj_t *s_sig;            /* RSSI + channel                      */
static lv_obj_t *s_hint;           /* "tap elsewhere to dismiss"          */
static lv_obj_t *s_track;          /* strength bar track                  */
static lv_obj_t *s_fill;           /* strength bar fill (Signals' scale)  */
static int       s_track_w;
static lv_obj_t *s_hunt_btn;       /* HUNT: dismiss + hunt this device    */
static lv_obj_t *s_hunt_lbl;
static bool      s_hunt_req;       /* HUNT tapped; gz_ui.cpp goes to Hunt */

static gz_alert_log_t s_log;       /* alert history (UI task only) */

static bool     s_open;
static uint32_t s_raised_ms;
static uint8_t  s_dev_kind;
static uint8_t  s_dev_addr[6];

/* Per-device re-alert cool-down table (gz_alert_rate_ok): remember when each
 * device was last raised so the same one cannot re-pop within the window. */
#define RL_SLOTS 8
static struct { uint8_t kind, addr[6]; uint32_t last_ms; bool used; } s_rl[RL_SLOTS];

static bool rl_recent(uint8_t kind, const uint8_t addr[6], uint32_t now_ms)
{
    for (int i = 0; i < RL_SLOTS; ++i)
        if (s_rl[i].used && s_rl[i].kind == kind &&
            memcmp(s_rl[i].addr, addr, 6) == 0)
            return !gz_alert_rate_ok(s_rl[i].last_ms, now_ms, /*ever=*/true);
    return false;   /* never alerted -> not rate-limited */
}

static void rl_record(uint8_t kind, const uint8_t addr[6], uint32_t now_ms)
{
    /* Reuse this device's slot, else a free slot, else evict the oldest. */
    int slot = -1;
    for (int i = 0; i < RL_SLOTS; ++i)
        if (s_rl[i].used && s_rl[i].kind == kind &&
            memcmp(s_rl[i].addr, addr, 6) == 0) { slot = i; break; }
    if (slot < 0)
        for (int i = 0; i < RL_SLOTS; ++i)
            if (!s_rl[i].used) { slot = i; break; }
    if (slot < 0) {
        slot = 0;
        uint32_t oldest = now_ms - s_rl[0].last_ms;
        for (int i = 1; i < RL_SLOTS; ++i) {
            uint32_t age = now_ms - s_rl[i].last_ms;
            if (age > oldest) { oldest = age; slot = i; }
        }
    }
    s_rl[slot].used = true;
    s_rl[slot].kind = kind;
    memcpy(s_rl[slot].addr, addr, 6);
    s_rl[slot].last_ms = now_ms;
}

/* ---- helpers ------------------------------------------------------------- */
static lv_obj_t *plain_obj(lv_obj_t *parent)
{
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    return o;
}

static lv_obj_t *mk_label(lv_obj_t *parent, const lv_font_t *font, uint32_t rgb)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(rgb), 0);
    lv_label_set_text(l, "");
    return l;
}

static uint32_t sev_colour(uint8_t family)
{
    return gz_radar_severity(family) == GZ_SEV_SURVEIL ? COL_SURVEIL : COL_TRACKER;
}

/* ---- build --------------------------------------------------------------- */
void gz_ui_alert_build(void)
{
    lv_obj_t *top = lv_layer_top();

    s_panel = plain_obj(top);
    lv_obj_set_size(s_panel, GZ_UI_W, GZ_UI_H);
    lv_obj_set_pos(s_panel, 0, 0);
    lv_obj_set_style_bg_color(s_panel, lv_color_hex(COL_ABYSS), 0);
    lv_obj_set_style_bg_opa(s_panel, LV_OPA_COVER, 0);
    lv_obj_add_flag(s_panel, LV_OBJ_FLAG_HIDDEN);

    /* Severity header strip across the top of the content band. */
    int band_y = gz_geom_content_dy(GZ_UI_H);
    if (band_y < 0) band_y = 0;
    s_bar = plain_obj(s_panel);
    lv_obj_set_size(s_bar, GZ_UI_W, GZ_UI_S(34));
    lv_obj_align(s_bar, LV_ALIGN_TOP_MID, 0, band_y + GZ_UI_S(26));
    lv_obj_set_style_bg_color(s_bar, lv_color_hex(COL_SURVEIL), 0);
    lv_obj_set_style_bg_opa(s_bar, LV_OPA_COVER, 0);
    s_bar_lbl = mk_label(s_bar, &lv_font_montserrat_14, COL_INK);
    lv_label_set_text(s_bar_lbl, "PRIORITY ALERT");
    lv_obj_center(s_bar_lbl);

    /* Text block, stacked by FONT line height (fonts do not scale with the
     * panel, so scaled offsets collided on the 240x320 ES3C28P — render
     * review). Each line starts below the previous one plus a scaled gap,
     * floored at 2 px. */
    int gap = GZ_UI_S(6); if (gap < 2) gap = 2;
    int y = band_y + GZ_UI_S(26) + GZ_UI_S(34) + 2 * gap;   /* below the bar */
    s_fam = mk_label(s_panel, &lv_font_montserrat_18, COL_FOAM);
    lv_obj_align(s_fam, LV_ALIGN_TOP_MID, 0, y);
    y += lv_font_get_line_height(&lv_font_montserrat_18) + gap / 2;
    s_sev = mk_label(s_panel, &lv_font_montserrat_14, COL_SURVEIL);
    lv_obj_align(s_sev, LV_ALIGN_TOP_MID, 0, y);
    y += lv_font_get_line_height(&lv_font_montserrat_14) + gap;

    /* Identity lines. */
    s_addr = mk_label(s_panel, &lv_font_montserrat_14, COL_FOAM);
    lv_obj_align(s_addr, LV_ALIGN_TOP_MID, 0, y);
    y += lv_font_get_line_height(&lv_font_montserrat_14) + gap / 2;
    s_sig = mk_label(s_panel, &lv_font_montserrat_12, COL_DIM);
    lv_obj_align(s_sig, LV_ALIGN_TOP_MID, 0, y);
    y += lv_font_get_line_height(&lv_font_montserrat_12) + 2 * gap;

    /* Strength bar on the Signals list's scale (gz_list_bar). It replaces a
     * mini-radar whose dot sat at a hashed "bearing": one omni antenna can't
     * tell direction, so the dial was retired from the list for that reason. */
    s_track_w = GZ_UI_S(160);
    if (s_track_w > GZ_UI_W * 3 / 4) s_track_w = GZ_UI_W * 3 / 4;
    int bh = GZ_UI_S(10); if (bh < 8) bh = 8;
    s_track = plain_obj(s_panel);
    lv_obj_set_size(s_track, s_track_w, bh);
    lv_obj_align(s_track, LV_ALIGN_TOP_MID, 0, y);
    lv_obj_set_style_radius(s_track, bh / 2, 0);
    lv_obj_set_style_bg_color(s_track, lv_color_hex(COL_DIM), 0);
    lv_obj_set_style_bg_opa(s_track, LV_OPA_30, 0);
    s_fill = plain_obj(s_track);
    lv_obj_set_pos(s_fill, 0, 0);
    lv_obj_set_size(s_fill, 0, bh);
    lv_obj_set_style_radius(s_fill, bh / 2, 0);
    lv_obj_set_style_bg_opa(s_fill, LV_OPA_COVER, 0);
    y += bh + 2 * gap;

    /* HUNT button. The panel stays non-clickable (taps reach the screen
     * handler, which calls gz_ui_alert_tap); the tap point decides HUNT vs
     * dismiss there, so this is drawn, not wired. */
    int lh = lv_font_get_line_height(&lv_font_montserrat_14);
    int btn_h = lh + 14; { int sh = GZ_UI_S(36); if (sh > btn_h) btn_h = sh; }
    int btn_w = GZ_UI_S(140); if (btn_w < 110) btn_w = 110;
    s_hunt_btn = plain_obj(s_panel);
    lv_obj_set_size(s_hunt_btn, btn_w, btn_h);
    lv_obj_align(s_hunt_btn, LV_ALIGN_TOP_MID, 0, y);
    lv_obj_set_style_radius(s_hunt_btn, btn_h / 2, 0);
    lv_obj_set_style_border_width(s_hunt_btn, 2, 0);
    lv_obj_set_style_border_opa(s_hunt_btn, LV_OPA_COVER, 0);
    s_hunt_lbl = mk_label(s_hunt_btn, &lv_font_montserrat_14, COL_FOAM);
    lv_label_set_text(s_hunt_lbl, LV_SYMBOL_EYE_OPEN "  HUNT");
    lv_obj_center(s_hunt_lbl);

    s_hint = mk_label(s_panel, &lv_font_montserrat_12, COL_DIM);
    lv_label_set_text(s_hint, "tap elsewhere to dismiss");
    lv_obj_align(s_hint, LV_ALIGN_BOTTOM_MID, 0, -GZ_UI_S(18));
}

/* ---- show / hide --------------------------------------------------------- */
static void populate(const gz_radar_row_t *r)
{
    uint32_t col = sev_colour(r->family);
    lv_obj_set_style_bg_color(s_bar, lv_color_hex(col), 0);
    lv_obj_set_style_text_color(s_sev, lv_color_hex(col), 0);

    lv_label_set_text(s_fam, gz_radar_family_name(r->family));
    /* Wording follows what the device IS, not its colour tier: the amber tier
     * also holds cameras and smart glasses, which are not trackers. */
    const char *what = gz_alert_is_tracker(r->family)        ? "TRACKER NEARBY"
                     : (r->family == POSEI_DET_FAM_CAMERA ||
                        r->family == POSEI_DET_FAM_SMARTGLASS) ? "RECORDING DEVICE"
                     :                                          "SURVEILLANCE";
    lv_label_set_text(s_sev, what);

    char buf[32];
    snprintf(buf, sizeof buf, "%02X:%02X:%02X:%02X:%02X:%02X",
             r->addr[0], r->addr[1], r->addr[2], r->addr[3], r->addr[4], r->addr[5]);
    lv_label_set_text(s_addr, buf);

    if (r->kind == GZ_RADAR_WIFI)
        snprintf(buf, sizeof buf, "%d dBm  |  CH %u", (int)r->rssi, (unsigned)r->aux);
    else
        snprintf(buf, sizeof buf, "%d dBm  |  BLE", (int)r->rssi);
    lv_label_set_text(s_sig, buf);

    /* Strength bar fill and the HUNT outline in the severity colour. */
    if (s_fill) {
        lv_obj_set_width(s_fill, gz_list_bar(r->rssi, s_track_w));
        lv_obj_set_style_bg_color(s_fill, lv_color_hex(col), 0);
    }
    if (s_hunt_btn) lv_obj_set_style_border_color(s_hunt_btn, lv_color_hex(col), 0);
}

static void show(const gz_radar_row_t *r, bool always_on, uint32_t now_ms)
{
#if GZ_LINK_DIAG
    Serial.printf("[alert] t=%lus raise %s %s rssi=%d heap_int=%u\n",
                  (unsigned long)(now_ms / 1000u), gz_radar_family_name(r->family),
                  r->kind == GZ_RADAR_WIFI ? "wifi" : "ble", (int)r->rssi,
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
#endif
    populate(r);
    gz_alert_log_raise(&s_log, r, now_ms);
    s_dev_kind = r->kind;
    memcpy(s_dev_addr, r->addr, 6);
    s_raised_ms = now_ms;
    s_open = true;
    /* Dimmed in always-on so it does not glare on a persistent screen. */
    lv_obj_set_style_bg_opa(s_panel, always_on ? LV_OPA_70 : LV_OPA_COVER, 0);
    lv_obj_remove_flag(s_panel, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(s_panel);
}

static void hide(void)
{
#if GZ_LINK_DIAG
    if (s_open) Serial.printf("[alert] t=%lus hide\n", (unsigned long)(millis() / 1000u));
#endif
    s_open = false;
    if (s_panel) lv_obj_add_flag(s_panel, LV_OBJ_FLAG_HIDDEN);
}

/* ---- tick ---------------------------------------------------------------- */
void gz_ui_alert_tick(uint16_t alert_mask, bool always_on, uint32_t now_ms)
{
    if (!s_panel) return;

    static gz_radar_row_t rows[GZ_RADAR_MAX];
    int n = gz_radar_snapshot(rows, GZ_RADAR_MAX);
    int sel = gz_alert_select(rows, n, alert_mask, now_ms);

    if (s_open) {
        /* Auto-clear after the TTL even if the device is still present. */
        if (gz_alert_expired(s_raised_ms, now_ms)) { hide(); return; }
        /* Keep the current device's readout fresh while it is still selected. */
        if (sel >= 0 && rows[sel].kind == s_dev_kind &&
            memcmp(rows[sel].addr, s_dev_addr, 6) == 0) {
            populate(&rows[sel]);
            gz_alert_log_update(&s_log, rows[sel].kind, rows[sel].addr,
                                rows[sel].rssi, now_ms);
            lv_obj_set_style_bg_opa(s_panel, always_on ? LV_OPA_70 : LV_OPA_COVER, 0);
        }
        return;
    }

    /* Don't re-pop a device still inside its cool-down (e.g. just dismissed),
     * but don't let it mask a different eligible device either: skip cooling
     * rows and take the next best. */
    static uint8_t skip[GZ_RADAR_MAX];
    for (int i = 0; i < n; ++i) skip[i] = rl_recent(rows[i].kind, rows[i].addr, now_ms) ? 1u : 0u;
    sel = gz_alert_select_skip(rows, n, alert_mask, now_ms, skip);
    if (sel < 0) return;
    rl_record(rows[sel].kind, rows[sel].addr, now_ms);
    show(&rows[sel], always_on, now_ms);
}

bool gz_ui_alert_tap(void)
{
    if (!s_open) return false;
    /* A tap on HUNT (with a small margin) also makes this device the hunt
     * target; anywhere else only dismisses. The point is the active input
     * device's, valid inside every LVGL event that calls this. */
    bool hunt = false;
    lv_indev_t *in = lv_indev_active();
    if (in && s_hunt_btn) {
        lv_point_t p;
        lv_indev_get_point(in, &p);
        lv_area_t a;
        lv_obj_get_coords(s_hunt_btn, &a);
        const int m = 8;
        hunt = p.x >= a.x1 - m && p.x <= a.x2 + m && p.y >= a.y1 - m && p.y <= a.y2 + m;
    }
    /* Record the dismiss time so it stays down for the cool-down. */
    rl_record(s_dev_kind, s_dev_addr, lv_tick_get());
    hide();
    if (hunt && gz_radar_store_hunt_select(s_dev_kind, s_dev_addr))
        s_hunt_req = true;
    return true;
}

bool gz_ui_alert_take_hunt(void)
{
    bool r = s_hunt_req;
    s_hunt_req = false;
    return r;
}

bool gz_ui_alert_active(void) { return s_open; }

int gz_ui_alert_history(gz_alert_event_t *out, int max, uint32_t *total)
{
    if (total) *total = s_log.total;
    if (!out || max <= 0) return 0;
    return gz_alert_log_copy(&s_log, out, max);
}
