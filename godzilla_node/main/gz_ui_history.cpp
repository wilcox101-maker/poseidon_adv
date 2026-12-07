/*
 * gz_ui_history.cpp — the Alert log page. See gz_ui_history.h. Layout inside
 * the board's safe box (gz_safearea.h), so one widget tree works on the round
 * 1.85B, the 410x502 AMOLED-2.06 and the 240x320 ES3C28P. Every object is
 * created once; refresh only restyles. Deepwater palette.
 */
#include "gz_ui_history.h"
#include "gz_ui_alert.h"       /* gz_ui_alert_history (PSPE #220) */
#include "gz_history_view.h"   /* text */
#include "gz_clock.h"          /* gz_clock_now: wall-clock label */
#include "gz_radar.h"
#include "gz_geom.h"
#include "gz_safearea.h"

#include <stdio.h>
#include <string.h>

#define COL_ABYSS    0x031627
#define COL_TEAL     0x2EC4B6
#define COL_FOAM     0xBDEBEB
#define COL_DIM      0x5E8CA8
#define COL_CARD     0x0A2A40
#define COL_SURVEIL  0xFF4D5A
#define COL_TRACKER  0xFFB020

#define FONT_HEAD  (&lv_font_montserrat_14)
#define FONT_TITLE (&lv_font_montserrat_14)
#define FONT_SUB   (&lv_font_montserrat_12)

typedef struct {
    lv_obj_t *box, *accent, *title, *sub;
} row_w_t;

static gz_rect_t  s_box;
static lv_obj_t  *s_head, *s_count, *s_list, *s_empty;
static row_w_t    s_row[GZ_ALERT_LOG_MAX];
static int        s_row_h, s_head_h;
static gz_alert_event_t s_ev[GZ_ALERT_LOG_MAX];
static int        s_n;

static lv_obj_t *plain_obj(lv_obj_t *parent)
{
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    return o;
}

static lv_obj_t *mk_label(lv_obj_t *parent, const lv_font_t *f, uint32_t rgb)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, f, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(rgb), 0);
    lv_label_set_text(l, "");
    lv_obj_remove_flag(l, LV_OBJ_FLAG_CLICKABLE);
    return l;
}

static uint32_t sev_rgb(uint8_t family)
{
    switch (gz_radar_severity(family)) {
    case GZ_SEV_SURVEIL: return COL_SURVEIL;
    case GZ_SEV_TRACKER: return COL_TRACKER;
    default:             return COL_FOAM;
    }
}

void gz_ui_history_build(lv_obj_t *scr)
{
    lv_obj_set_style_bg_color(scr, lv_color_hex(COL_ABYSS), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

    s_box = gz_safe_box(GZ_UI_W, GZ_UI_H, GZ_UI_ROUND, GZ_UI_S(6));
    const int lh14 = lv_font_get_line_height(FONT_TITLE);
    const int lh12 = lv_font_get_line_height(FONT_SUB);
    s_head_h = lh14 + 10;
    s_row_h  = lh14 + lh12 + 10;

    /* Header: Back + title on the left, the since-boot count on the right. */
    s_head = mk_label(scr, FONT_HEAD, COL_TEAL);
    lv_label_set_text(s_head, LV_SYMBOL_LEFT " ALERT LOG");
    lv_obj_set_pos(s_head, s_box.x + 2, s_box.y + (s_head_h - lh14) / 2);
    s_count = mk_label(scr, FONT_SUB, COL_DIM);
    lv_obj_align(s_count, LV_ALIGN_TOP_RIGHT, -(GZ_UI_W - (s_box.x + s_box.w)) - 2,
                 s_box.y + (s_head_h - lh12) / 2);

    /* The list: scrolls when the events outrun the box. Taps bubble up to the
     * screen's router, which maps them with gz_ui_history_tap. */
    s_list = lv_obj_create(scr);
    lv_obj_remove_style_all(s_list);
    lv_obj_set_pos(s_list, s_box.x, s_box.y + s_head_h);
    lv_obj_set_size(s_list, s_box.w, s_box.h - s_head_h);
    lv_obj_add_flag(s_list, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_set_scroll_dir(s_list, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(s_list, LV_SCROLLBAR_MODE_OFF);

    for (int i = 0; i < GZ_ALERT_LOG_MAX; ++i) {
        row_w_t *w = &s_row[i];
        w->box = plain_obj(s_list);
        lv_obj_set_pos(w->box, 0, i * s_row_h);
        lv_obj_set_size(w->box, s_box.w, s_row_h - 4);
        lv_obj_set_style_bg_color(w->box, lv_color_hex(COL_CARD), 0);
        lv_obj_set_style_bg_opa(w->box, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(w->box, 6, 0);
        lv_obj_add_flag(w->box, LV_OBJ_FLAG_EVENT_BUBBLE);

        w->accent = plain_obj(w->box);
        lv_obj_set_pos(w->accent, 0, 0);
        lv_obj_set_size(w->accent, 3, s_row_h - 4);
        lv_obj_set_style_bg_opa(w->accent, LV_OPA_COVER, 0);

        w->title = mk_label(w->box, FONT_TITLE, COL_FOAM);
        lv_obj_set_pos(w->title, 10, 3);
        w->sub = mk_label(w->box, FONT_SUB, COL_DIM);
        lv_obj_set_pos(w->sub, 10, 3 + lh14 + 1);
        lv_obj_set_width(w->sub, s_box.w - 14);
        lv_label_set_long_mode(w->sub, LV_LABEL_LONG_DOT);

        lv_obj_add_flag(w->box, LV_OBJ_FLAG_HIDDEN);
    }

    s_empty = mk_label(scr, FONT_SUB, COL_DIM);
    lv_label_set_text(s_empty, "No alerts since boot.\n\nThe log is kept in memory\nand clears on restart.");
    lv_obj_set_style_text_align(s_empty, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(s_empty, LV_ALIGN_CENTER, 0, 0);
}

void gz_ui_history_refresh(uint32_t now)
{
    uint32_t total = 0;
    s_n = gz_ui_alert_history(s_ev, GZ_ALERT_LOG_MAX, &total);
    lv_label_set_text_fmt(s_count, "%lu since boot", (unsigned long)total);

    if (s_n == 0) lv_obj_remove_flag(s_empty, LV_OBJ_FLAG_HIDDEN);
    else          lv_obj_add_flag(s_empty, LV_OBJ_FLAG_HIDDEN);

    for (int i = 0; i < GZ_ALERT_LOG_MAX; ++i) {
        row_w_t *w = &s_row[i];
        if (i >= s_n) { lv_obj_add_flag(w->box, LV_OBJ_FLAG_HIDDEN); continue; }
        const gz_alert_event_t *e = &s_ev[i];
        uint32_t rgb = sev_rgb(e->family);
        lv_obj_set_style_bg_color(w->accent, lv_color_hex(rgb), 0);
        lv_label_set_text_fmt(w->title, "%s  %02X:%02X", gz_radar_family_name(e->family),
                              e->addr[4], e->addr[5]);
        lv_obj_set_style_text_color(w->title, lv_color_hex(rgb), 0);

        gz_datetime_t dt;
        bool clk = gz_clock_now(e->raised_ms, &dt);
        char when[16], line[48];
        gz_history_when(e, now, clk, clk ? dt.hour : 0, clk ? dt.minute : 0, when, sizeof when);
        gz_history_detail(e, when, line, sizeof line);
        lv_label_set_text(w->sub, line);
        lv_obj_remove_flag(w->box, LV_OBJ_FLAG_HIDDEN);
    }
}

void gz_ui_history_show(void)
{
    if (s_list) lv_obj_scroll_to_y(s_list, 0, LV_ANIM_OFF);
}

int gz_ui_history_tap(int32_t x, int32_t y)
{
    if (y < s_box.y + s_head_h) return GZ_UI_HISTORY_BACK;   /* the header band */
    lv_area_t a;
    lv_obj_get_coords(s_list, &a);
    if (x < a.x1 || x > a.x2 || y < a.y1 || y > a.y2) return -1;
    int cy = (int)(y - a.y1) + (int)lv_obj_get_scroll_y(s_list);
    int i = cy / s_row_h;
    if (cy % s_row_h >= s_row_h - 4) return -1;              /* the gap between rows */
    return (i >= 0 && i < s_n) ? i : -1;
}

bool gz_ui_history_event(int i, gz_alert_event_t *out)
{
    if (i < 0 || i >= s_n || !out) return false;
    *out = s_ev[i];
    return true;
}
