/*
 * gz_ui_list.cpp — strength-ranked home list (list-view redesign). See
 * gz_ui_list.h. Logic is gz_list.h; this is the LVGL layout: a filter-chip row
 * and a vertical-scroll list of up to GZ_LIST_POOL rows, each a severity
 * accent + family/identity + live dBm + radio subtitle + strength bar + age.
 *
 * A fixed pool of row widgets is built once and only restyled/repositioned on
 * refresh — no per-frame allocation (I2). Rows beyond the pool are summarised
 * in the footer rather than grown, so memory is bounded on the 512 KB S3.
 *
 * Geometry comes from the chrome insets so the list clears the P1 bars on all
 * three boards. Deepwater palette (shared with the other screens).
 */
#include "gz_ui_list.h"
#include "gz_list.h"
#include "gz_radar_store.h"
#include "gz_geom.h"
#include "gz_nav.h"     /* gz_nav_isqrt: chord width on a round panel */
#include "gz_history_view.h"   /* #10: "with you" time for trackers */

#include <stdio.h>
#include <string.h>

#define COL_ABYSS    0x031627
#define COL_RING     0x123F5C
#define COL_TEAL     0x2EC4B6
#define COL_FOAM     0xBDEBEB
#define COL_DIM      0x5E8CA8
#define COL_CARD     0x0A2A40
#define COL_INK      0x02101C

#define GZ_LIST_POOL   16            /* row widgets; more than this -> footer count */
#define BAR_CELLS      12

static lv_obj_t *s_chip[GZ_LF_COUNT];
static lv_obj_t *s_chip_row;
static bool      s_chip_compact;   /* short chip labels: the full ones don't fit */
static lv_obj_t *s_list;             /* vertical-scroll container */
static lv_obj_t *s_empty, *s_foot;

typedef struct {
    lv_obj_t *box, *accent, *dot, *title, *dbm, *sub, *bar_bg, *bar_fill, *age;
} row_w_t;
static row_w_t  s_row[GZ_LIST_POOL];

/* Identity of the contact currently in each pool slot, for the tap hit-test. */
static struct { uint8_t kind, addr[6]; bool used; } s_shown[GZ_LIST_POOL];
static int s_shown_n;

static int   s_filter = GZ_LF_ALL;
static uint8_t s_pin_kind = 0xFF, s_pin_addr[6];
static int   s_list_top, s_row_h, s_bar_w;

/* ---- helpers ------------------------------------------------------------- */

/* P2 follow-on: a shared pressed style (teal @ 40%, matching the chrome nav
 * controls) for the chip pills and the row boxes, so a press lights them. */
static lv_style_t s_press;
static bool       s_press_init = false;
static lv_style_t *press_style(void)
{
    if (!s_press_init) {
        lv_style_init(&s_press);
        lv_style_set_bg_color(&s_press, lv_color_hex(COL_TEAL));
        lv_style_set_bg_opa(&s_press, LV_OPA_40);
        lv_style_set_radius(&s_press, 6);
        s_press_init = true;
    }
    return &s_press;
}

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

/* ---- build --------------------------------------------------------------- */

void gz_ui_list_build(lv_obj_t *scr, int inset_top, int inset_bottom)
{
    if (inset_top < 0) inset_top = 0;
    if (inset_bottom < 0) inset_bottom = 0;

    lv_obj_set_style_bg_color(scr, lv_color_hex(COL_ABYSS), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

    /* Side margin. On a round panel the list band runs from inset_top to
     * H-inset_bottom; its narrowest chord is at the ends, so inset to that
     * half-chord and every row clears the glass. Rectangular panels take a
     * thin margin. */
    int m;
    if (GZ_UI_ROUND) {
        int r = (GZ_UI_W < GZ_UI_H ? GZ_UI_W : GZ_UI_H) / 2;
        int dy = r - inset_top; if (dy < 0) dy = 0;
        m = GZ_UI_W / 2 - gz_nav_isqrt(r * r - dy * dy) + 2;
        if (m < 6) m = 6;
    } else {
        m = 6;
    }
    const int x0 = m, w = GZ_UI_W - 2 * m;
    const int chip_h = lv_font_get_line_height(&lv_font_montserrat_14) + 8;

    /* Chip row, just below the top bar. */
    s_chip_row = plain_obj(scr);
    lv_obj_set_pos(s_chip_row, x0, inset_top + 4);
    lv_obj_set_size(s_chip_row, w, chip_h);
    /* P2 follow-on: forward chip presses up to the screen's tap router. */
    lv_obj_add_flag(s_chip_row, LV_OBJ_FLAG_EVENT_BUBBLE);
    int cx = 0;
    const int cw = w / GZ_LF_COUNT;
    /* Compact labels when the widest full label, with a two-digit count, would
     * overrun its pill (the 240 px ES3C28P). */
    {
        int widest = 0;
        for (int i = 0; i < GZ_LF_COUNT; ++i) {
            char probe[16];
            snprintf(probe, sizeof probe, "%s 88", gz_list_filter_name(i));
            int tw = (int)lv_text_get_width(probe, (uint32_t)strlen(probe),
                                            &lv_font_montserrat_12, 0);
            if (tw > widest) widest = tw;
        }
        s_chip_compact = widest > (cw - 3) - 6;   /* pill width less a little air */
    }
    for (int i = 0; i < GZ_LF_COUNT; ++i) {
        lv_obj_t *c = plain_obj(s_chip_row);
        lv_obj_set_pos(c, cx, 0);
        lv_obj_set_size(c, cw - 3, chip_h);
        lv_obj_set_style_radius(c, chip_h / 2, 0);
        lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
        lv_obj_t *l = mk_label(c, &lv_font_montserrat_12, COL_FOAM);
        lv_obj_center(l);
        s_chip[i] = l;                  /* label carries the text; parent carries the pill */
        /* P2 follow-on: discrete pressable chip (was whole-screen hit-tested);
         * it still bubbles CLICKED to the screen, which maps x -> filter. */
        lv_obj_add_flag(c, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_flag(c, LV_OBJ_FLAG_EVENT_BUBBLE);
        lv_obj_add_style(c, press_style(), LV_STATE_PRESSED);
        cx += cw;
    }

    /* Scroll list fills the rest of the content rect. */
    s_list_top = inset_top + 4 + chip_h + 4;
    const int list_h = GZ_UI_H - s_list_top - inset_bottom - 4;
    s_list = plain_obj(scr);
    lv_obj_set_pos(s_list, x0, s_list_top);
    lv_obj_set_size(s_list, w, list_h > 0 ? list_h : 1);
    lv_obj_add_flag(s_list, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(s_list, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(s_list, LV_SCROLLBAR_MODE_AUTO);
    /* P2 follow-on: forward row presses up to the screen's tap router. */
    lv_obj_add_flag(s_list, LV_OBJ_FLAG_EVENT_BUBBLE);

    s_row_h = 2 * lv_font_get_line_height(&lv_font_montserrat_14) + 10;
    s_bar_w = BAR_CELLS * (GZ_UI_ROUND ? 5 : (GZ_UI_W >= 400 ? 9 : 6));
    const int line2 = lv_font_get_line_height(&lv_font_montserrat_16) + 4;

    for (int i = 0; i < GZ_LIST_POOL; ++i) {
        row_w_t *r = &s_row[i];
        r->box = plain_obj(s_list);
        lv_obj_set_pos(r->box, 0, i * s_row_h);
        lv_obj_set_size(r->box, w, s_row_h - 3);
        lv_obj_set_style_bg_color(r->box, lv_color_hex(COL_CARD), 0);
        lv_obj_set_style_bg_opa(r->box, LV_OPA_40, 0);
        lv_obj_set_style_radius(r->box, 6, 0);
        /* P2 follow-on: discrete pressable row (was whole-screen hit-tested); it
         * still bubbles CLICKED / LONG_PRESSED to the screen, which maps the
         * point -> hunt-select / pin. Scroll is unaffected (chained to s_list). */
        lv_obj_add_flag(r->box, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_flag(r->box, LV_OBJ_FLAG_EVENT_BUBBLE);
        lv_obj_add_style(r->box, press_style(), LV_STATE_PRESSED);

        r->accent = plain_obj(r->box);
        lv_obj_set_pos(r->accent, 0, 4);
        lv_obj_set_size(r->accent, 4, s_row_h - 11);
        lv_obj_set_style_radius(r->accent, 2, 0);
        lv_obj_set_style_bg_opa(r->accent, LV_OPA_COVER, 0);

        r->dot = plain_obj(r->box);
        lv_obj_set_size(r->dot, 10, 10);
        lv_obj_set_pos(r->dot, 12, 7);
        lv_obj_set_style_radius(r->dot, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_opa(r->dot, LV_OPA_COVER, 0);

        r->title = mk_label(r->box, &lv_font_montserrat_16, COL_FOAM);
        lv_obj_set_pos(r->title, 30, 4);
        r->dbm = mk_label(r->box, &lv_font_montserrat_16, COL_FOAM);
        lv_obj_align(r->dbm, LV_ALIGN_TOP_RIGHT, -6, 4);

        r->sub = mk_label(r->box, &lv_font_montserrat_12, COL_DIM);
        lv_obj_set_pos(r->sub, 30, line2);

        r->bar_bg = plain_obj(r->box);
        lv_obj_set_size(r->bar_bg, s_bar_w, 8);
        lv_obj_align(r->bar_bg, LV_ALIGN_TOP_RIGHT, -44, line2 + 3);
        lv_obj_set_style_radius(r->bar_bg, 2, 0);
        lv_obj_set_style_bg_color(r->bar_bg, lv_color_hex(COL_RING), 0);
        lv_obj_set_style_bg_opa(r->bar_bg, LV_OPA_COVER, 0);
        r->bar_fill = plain_obj(r->bar_bg);
        lv_obj_set_pos(r->bar_fill, 0, 0);
        lv_obj_set_style_radius(r->bar_fill, 2, 0);
        lv_obj_set_style_bg_opa(r->bar_fill, LV_OPA_COVER, 0);

        r->age = mk_label(r->box, &lv_font_montserrat_12, COL_DIM);
        lv_obj_align(r->age, LV_ALIGN_TOP_RIGHT, -6, line2);

        lv_obj_add_flag(r->box, LV_OBJ_FLAG_HIDDEN);
    }

    s_empty = mk_label(scr, &lv_font_montserrat_16, COL_DIM);
    lv_label_set_text(s_empty, "listening...\n\nno signals in range");
    lv_obj_set_style_text_align(s_empty, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(s_empty, LV_ALIGN_CENTER, 0, 0);

    s_foot = mk_label(scr, &lv_font_montserrat_12, COL_DIM);
    lv_obj_align(s_foot, LV_ALIGN_BOTTOM_MID, 0, -(inset_bottom + 2));
    lv_label_set_text(s_foot, "");
}

/* ---- refresh ------------------------------------------------------------- */

static void style_chips(const gz_radar_row_t *rows, int n, uint32_t now)
{
    for (int f = 0; f < GZ_LF_COUNT; ++f) {
        char buf[16];
        snprintf(buf, sizeof buf, "%s %d",
                 gz_list_filter_label(f, s_chip_compact, LV_SYMBOL_WARNING),
                 gz_list_count(rows, n, now, f));
        lv_label_set_text(s_chip[f], buf);
        lv_obj_t *pill = lv_obj_get_parent(s_chip[f]);
        bool on = (f == s_filter);
        lv_obj_set_style_bg_color(pill, lv_color_hex(on ? COL_TEAL : COL_CARD), 0);
        lv_obj_set_style_bg_opa(pill, on ? LV_OPA_COVER : LV_OPA_50, 0);
        lv_obj_set_style_text_color(s_chip[f], lv_color_hex(on ? COL_INK : COL_FOAM), 0);
    }
}

void gz_ui_list_refresh(uint32_t now)
{
    static gz_radar_row_t rows[GZ_RADAR_MAX];
    int n = gz_radar_snapshot(rows, GZ_RADAR_MAX);

    style_chips(rows, n, now);

    static uint8_t order[GZ_RADAR_MAX];
    int m = gz_list_build(rows, n, now, s_filter, s_pin_kind, s_pin_addr, order);

    if (m == 0) lv_obj_remove_flag(s_empty, LV_OBJ_FLAG_HIDDEN);
    else        lv_obj_add_flag(s_empty, LV_OBJ_FLAG_HIDDEN);

    const int shown = m < GZ_LIST_POOL ? m : GZ_LIST_POOL;
    s_shown_n = shown;
    char buf[24];

    for (int i = 0; i < GZ_LIST_POOL; ++i) {
        row_w_t *w = &s_row[i];
        if (i >= shown) { lv_obj_add_flag(w->box, LV_OBJ_FLAG_HIDDEN); s_shown[i].used = false; continue; }
        const gz_radar_row_t *r = &rows[order[i]];
        s_shown[i].kind = r->kind;
        memcpy(s_shown[i].addr, r->addr, 6);
        s_shown[i].used = true;

        uint32_t acc = gz_list_accent(r->family);
        if (acc) { lv_obj_set_style_bg_color(w->accent, lv_color_hex(acc), 0);
                   lv_obj_remove_flag(w->accent, LV_OBJ_FLAG_HIDDEN); }
        else       lv_obj_add_flag(w->accent, LV_OBJ_FLAG_HIDDEN);
        uint32_t dotc = acc ? acc : 0x7FD1DE;
        lv_obj_set_style_bg_color(w->dot, lv_color_hex(dotc), 0);

        /* Dim a row past the fade window, like the dial did. */
        bool faded = (uint32_t)(now - r->last_seen_ms) >= GZ_RADAR_FADE_MS;
        uint32_t tc = faded ? COL_DIM : COL_FOAM;

        gz_list_title(r, buf, sizeof buf);
        lv_label_set_text(w->title, buf);
        lv_obj_set_style_text_color(w->title, lv_color_hex(tc), 0);
        bool pinned = gz_list_is_pin(r, s_pin_kind, s_pin_addr);
        lv_label_set_text_fmt(w->dbm, "%s%d", pinned ? LV_SYMBOL_OK " " : "", (int)r->rssi);
        lv_obj_set_style_text_color(w->dbm, lv_color_hex(tc), 0);
        /* #10: a tracker that has stayed with you a minute or more says so,
         * in amber, in place of its radio detail (always BLE for trackers). */
        uint32_t with_ms = gz_list_with_you_ms(r, now);
        if (with_ms) {
            char d[12];
            gz_dur_short(with_ms, d, sizeof d);
            snprintf(buf, sizeof buf, "with you %s", d);
        } else {
            gz_list_subtitle(r, buf, sizeof buf);
        }
        lv_label_set_text(w->sub, buf);
        lv_obj_set_style_text_color(w->sub, lv_color_hex(with_ms && !faded ? 0xFFB020u : COL_DIM), 0);

        int fill = gz_list_bar(r->rssi, BAR_CELLS);
        lv_obj_set_size(w->bar_fill, s_bar_w * fill / BAR_CELLS, 8);
        lv_obj_set_style_bg_color(w->bar_fill, lv_color_hex(faded ? COL_DIM : dotc), 0);

        char age[12];
        gz_list_age(now - r->last_seen_ms, age, sizeof age);
        lv_label_set_text(w->age, age);
        lv_obj_remove_flag(w->box, LV_OBJ_FLAG_HIDDEN);
    }

    if (m > GZ_LIST_POOL) lv_label_set_text_fmt(s_foot, "top %d of %d", GZ_LIST_POOL, m);
    else                  lv_label_set_text(s_foot, "");
}

/* ---- input --------------------------------------------------------------- */

static int chip_at(int32_t x, int32_t y)
{
    lv_area_t a;
    lv_obj_get_coords(s_chip_row, &a);
    if (y < a.y1 || y > a.y2) return -1;
    int rel = (int)x - a.x1, cw = (int)(a.x2 - a.x1 + 1) / GZ_LF_COUNT;
    if (rel < 0 || cw <= 0) return -1;
    int c = rel / cw;
    return c < GZ_LF_COUNT ? c : -1;
}

static int row_at(int32_t x, int32_t y)
{
    lv_area_t a;
    lv_obj_get_coords(s_list, &a);
    if (x < a.x1 || x > a.x2 || y < a.y1 || y > a.y2) return -1;
    int content_y = (int)(y - a.y1) + (int)lv_obj_get_scroll_y(s_list);
    int i = content_y / s_row_h;
    return (i >= 0 && i < s_shown_n && s_shown[i].used) ? i : -1;
}

bool gz_ui_list_tap(int32_t x, int32_t y, uint32_t now)
{
    (void)now;
    int c = chip_at(x, y);
    if (c >= 0) {
        if (c != s_filter) {
            s_filter = c;
            lv_obj_scroll_to_y(s_list, 0, LV_ANIM_OFF);
            gz_ui_list_refresh(lv_tick_get());
        }
        return false;
    }
    int i = row_at(x, y);
    if (i < 0) return false;
    return gz_radar_store_hunt_select(s_shown[i].kind, s_shown[i].addr);
}

void gz_ui_list_long_press(int32_t x, int32_t y, uint32_t now)
{
    int i = row_at(x, y);
    if (i < 0) return;
    if (s_pin_kind == s_shown[i].kind && memcmp(s_pin_addr, s_shown[i].addr, 6) == 0)
        s_pin_kind = 0xFF;                       /* unpin */
    else {
        s_pin_kind = s_shown[i].kind;
        memcpy(s_pin_addr, s_shown[i].addr, 6);
    }
    gz_ui_list_refresh(now);
}
