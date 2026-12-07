/*
 * gz_ui_help.cpp — first-run gesture help card. See gz_ui_help.h. Geometry is
 * gz_help.h on the board's safe box (gz_safearea.h), so one widget tree lays
 * out on the round 1.85B, the 410x502 AMOLED-2.06 and the 240x320 ES3C28P.
 *
 * Built once, hidden; shown at most once per node. No per-frame work.
 *
 * Deepwater palette (shared values with gz_ui_chrome.cpp).
 */
#include "gz_ui_help.h"
#include "gz_help.h"
#include "gz_geom.h"
#include "gz_safearea.h"

#include <lvgl.h>

#define COL_ABYSS    0x031627
#define COL_RING     0x123F5C
#define COL_TEAL     0x2EC4B6
#define COL_FOAM     0xBDEBEB
#define COL_CARD     0x0A2A40

#define FONT_TITLE (&lv_font_montserrat_16)

enum { ID_SCRIM = 0, ID_OK };

static gz_ui_help_cb_t s_cb;
static lv_obj_t *s_scrim;
static bool      s_open   = false;
static bool      s_swiped = false;   /* the release that ends a swipe is not a tap */
static lv_style_t s_press;

/* ---- helpers ------------------------------------------------------------- */

static lv_obj_t *plain_obj(lv_obj_t *parent)
{
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    return o;
}

static lv_obj_t *mk_label(lv_obj_t *parent, const lv_font_t *font, uint32_t rgb,
                          const char *text)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(rgb), 0);
    lv_label_set_text(l, text);
    return l;
}

static const char *sym_text(gz_help_sym_t s)
{
    switch (s) {
    case GZ_HELP_SYM_SIDEWAYS: return LV_SYMBOL_LEFT LV_SYMBOL_RIGHT;
    case GZ_HELP_SYM_DOWN:     return LV_SYMBOL_DOWN;
    case GZ_HELP_SYM_TAP:      return LV_SYMBOL_LIST;
    case GZ_HELP_SYM_HOLD:     return LV_SYMBOL_GPS;     /* pointer arrow: "press here" */
    case GZ_HELP_SYM_UP:       return LV_SYMBOL_UP;
    }
    return "";
}

static void help_event_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    int id = (int)(intptr_t)lv_event_get_user_data(e);

    if (code == LV_EVENT_PRESSED) {
        s_swiped = false;
    } else if (code == LV_EVENT_GESTURE) {
        s_swiped = true;                        /* swallowed: no nav under the card */
    } else if (code == LV_EVENT_CLICKED) {
        if (s_swiped || !s_open) return;
        if (id == ID_OK) { if (s_cb.ok) s_cb.ok(); }
        else             { if (s_cb.scrim_tap) s_cb.scrim_tap(); }
    }
}

static void wire(lv_obj_t *o, int id)
{
    lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_GESTURE_BUBBLE);
    void *ud = (void *)(intptr_t)id;
    lv_obj_add_event_cb(o, help_event_cb, LV_EVENT_PRESSED, ud);
    lv_obj_add_event_cb(o, help_event_cb, LV_EVENT_GESTURE, ud);
    lv_obj_add_event_cb(o, help_event_cb, LV_EVENT_CLICKED, ud);
}

/* ---- build --------------------------------------------------------------- */

void gz_ui_help_build(bool has_watch, const gz_ui_help_cb_t *cb)
{
    if (s_scrim || !cb) return;
    s_cb = *cb;

    lv_style_init(&s_press);
    lv_style_set_bg_color(&s_press, lv_color_hex(COL_TEAL));
    lv_style_set_bg_opa(&s_press, LV_OPA_40);

    /* Scrim: full screen, catches every touch while the card is up. */
    s_scrim = plain_obj(lv_layer_top());
    lv_obj_set_pos(s_scrim, 0, 0);
    lv_obj_set_size(s_scrim, GZ_UI_W, GZ_UI_H);
    lv_obj_set_style_bg_color(s_scrim, lv_color_hex(COL_ABYSS), 0);
    lv_obj_set_style_bg_opa(s_scrim, LV_OPA_80, 0);
    wire(s_scrim, ID_SCRIM);
    lv_obj_add_flag(s_scrim, LV_OBJ_FLAG_HIDDEN);

    /* Layout: Montserrat 14 lines, falling back to 12 if the box is short. */
    int m   = GZ_UI_S(8);  if (m < 8)   m = 8;
    int pad = GZ_UI_S(10); if (pad < 8) pad = 8;
    int gap = GZ_UI_S(8);  if (gap < 6) gap = 6;
    gz_rect_t box = gz_safe_box(GZ_UI_W, GZ_UI_H, GZ_UI_ROUND, m);
    int n = gz_help_line_count(has_watch);
    int title_h = lv_font_get_line_height(FONT_TITLE) + 2;
    int btn_w = GZ_UI_S(130);

    static const lv_font_t *const fonts[2] = { &lv_font_montserrat_14,
                                               &lv_font_montserrat_12 };
    const lv_font_t *font = fonts[0];
    gz_help_layout_t L;
    bool ok = false;
    for (int f = 0; f < 2 && !ok; ++f) {
        font = fonts[f];
        int lh = lv_font_get_line_height(font);
        int row_h = lh + 6;
        int s = GZ_UI_S(24); if (s > row_h) row_h = s;
        int btn_h = lh + 14;
        s = GZ_UI_S(34); if (s > btn_h) btn_h = s;
        ok = gz_help_layout(box, pad, gap, title_h, row_h, n, btn_w, btn_h, &L);
    }
    if (!ok) return;   /* no fit on this panel: never shown (gz_ui_help_active false) */

    /* Card. Children of the scrim; non-clickable, so taps fall to the scrim. */
    lv_obj_t *card = plain_obj(s_scrim);
    lv_obj_set_pos(card, L.panel.x, L.panel.y);
    lv_obj_set_size(card, L.panel.w, L.panel.h);
    lv_obj_set_style_bg_color(card, lv_color_hex(COL_CARD), 0);
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(card, 12, 0);
    lv_obj_set_style_border_width(card, 2, 0);
    lv_obj_set_style_border_color(card, lv_color_hex(COL_RING), 0);
    lv_obj_set_style_border_opa(card, LV_OPA_COVER, 0);

    /* Coordinates below are screen-absolute (gz_help.h); children of the card
     * are placed relative to it. */
    int cx = L.panel.x, cy = L.panel.y;

    lv_obj_t *t = mk_label(card, FONT_TITLE, COL_TEAL, "GESTURES");
    lv_obj_set_width(t, L.title.w);
    lv_obj_set_style_text_align(t, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(t, L.title.x - cx, L.title.y - cy);

    int glyph_w = lv_font_get_line_height(font) * 2;   /* fits the two-arrow glyph */
    int lh = lv_font_get_line_height(font);
    for (int i = 0; i < n; ++i) {
        int y = gz_help_row_y(&L, i) - cy + (L.row_h - lh) / 2;
        lv_obj_t *g = mk_label(card, font, COL_TEAL, sym_text(gz_help_line_table[i].sym));
        lv_obj_set_width(g, glyph_w);
        lv_obj_set_style_text_align(g, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_pos(g, L.rows_x - cx, y);

        lv_obj_t *tx = mk_label(card, font, COL_FOAM, gz_help_line_table[i].text);
        lv_obj_set_width(tx, L.rows_w - glyph_w - 4);
        lv_label_set_long_mode(tx, LV_LABEL_LONG_DOT);
        lv_obj_set_pos(tx, L.rows_x - cx + glyph_w + 4, y);
    }

    /* Button: the only way to dismiss. */
    lv_obj_t *b = plain_obj(card);
    lv_obj_set_pos(b, L.button.x - cx, L.button.y - cy);
    lv_obj_set_size(b, L.button.w, L.button.h);
    lv_obj_set_style_radius(b, L.button.h / 2, 0);
    lv_obj_set_style_border_width(b, 2, 0);
    lv_obj_set_style_border_color(b, lv_color_hex(COL_TEAL), 0);
    lv_obj_set_style_border_opa(b, LV_OPA_COVER, 0);
    lv_obj_add_style(b, &s_press, LV_STATE_PRESSED);
    wire(b, ID_OK);
    lv_obj_set_ext_click_area(b, 6);
    lv_obj_t *bl = mk_label(b, font, COL_FOAM, "GOT IT");
    lv_obj_center(bl);
}

void gz_ui_help_show(bool on)
{
    if (!s_scrim) { s_open = false; return; }
    /* A build that found no fit leaves the scrim without children: stay hidden. */
    if (on && lv_obj_get_child_count(s_scrim) == 0) on = false;
    s_open = on;
    s_swiped = false;
    if (on) {
        lv_obj_remove_flag(s_scrim, LV_OBJ_FLAG_HIDDEN);
        lv_obj_move_foreground(s_scrim);
    } else {
        lv_obj_add_flag(s_scrim, LV_OBJ_FLAG_HIDDEN);
    }
}

bool gz_ui_help_active(void) { return s_open; }
