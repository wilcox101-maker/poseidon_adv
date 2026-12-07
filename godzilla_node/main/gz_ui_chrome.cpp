/*
 * gz_ui_chrome.cpp — persistent navigation chrome + hub launcher. See
 * gz_ui_chrome.h. Geometry is gz_nav.h (strips, dot strip, hub grid) on the
 * board's dims from gz_geom.h, so one widget tree lays out on the round 1.85B,
 * the 410x502 AMOLED-2.06 and the 240x320 ES3C28P.
 *
 * Every object is created once here and only restyled afterwards: no per-frame
 * allocation, nothing rebuilt on a screen change.
 *
 * Deepwater palette (shared values with gz_ui_radar.cpp).
 */
#include "gz_ui_chrome.h"
#include "gz_geom.h"
#include "gz_safearea.h"

#include <stdio.h>
#include <string.h>

#define COL_ABYSS    0x031627
#define COL_RING     0x123F5C
#define COL_TEAL     0x2EC4B6
#define COL_FOAM     0xBDEBEB
#define COL_DIM      0x5E8CA8
#define COL_CARD     0x0A2A40
#define COL_SURVEIL  0xFF4D5A

#define FONT_BAR   (&lv_font_montserrat_14)
#define FONT_ICON  (&lv_font_montserrat_20)
#define FONT_BADGE (&lv_font_montserrat_12)

#define DOT_GAP    6
#define HUB_GAP    8

enum { ID_TOP = 0, ID_PREV, ID_HOME, ID_NEXT, ID_HUB };

static gz_ui_chrome_cb_t s_cb;
static const char *const *s_names;
static int       s_count;
static int       s_ntiles;      /* hub tiles: s_count + s_nextra             */
/* Extra hub tiles after the screens (not screens: each opens a page). */
typedef struct { const char *icon, *name; void (*fn)(void); } extra_tile_t;
static extra_tile_t s_extra[2];
static int          s_nextra;
static int       s_badge_tile = -1;

static lv_obj_t *s_top, *s_bottom, *s_hub;
static lv_obj_t *s_name, *s_alert, *s_link;
static lv_obj_t *s_dot[GZ_NAV_MAX_SCREENS];
static lv_obj_t *s_tile[GZ_NAV_MAX_SCREENS];
static lv_obj_t *s_badge;
static gz_rect_t s_hub_box;

static int  s_last_cur = -1, s_last_alerts = -1, s_last_link = -1;
static bool s_visible = true, s_hub_open = false;

/* P2: a shared pressed style for the nav controls, and the swipe-confirm
 * chevron (a label on the top layer, shown for GZ_CHROME_FLASH_MS). */
static lv_style_t s_press;
static bool       s_press_init = false;
static lv_obj_t  *s_flash;
static uint32_t   s_flash_until = 0;
#define GZ_CHROME_FLASH_MS 260u
static bool s_swiped = false;      /* the release that ends a swipe is not a tap */

/* ---- geometry ------------------------------------------------------------ */

static int bar_h(void)
{
    int h = lv_font_get_line_height(FONT_BAR) + 4;   /* ~21 px: fits 240x320 */
    int s = GZ_UI_S(22);                              /* taller on the AMOLED */
    return s > h ? s : h;
}

static int bar_pad(void)
{
    if (GZ_UI_ROUND) return 10;
    int p = GZ_UI_S(12);           /* clear of the AMOLED's rounded corners */
    return p > 8 ? p : 8;
}

gz_nav_chrome_t gz_ui_chrome_geom(void)
{
    return gz_nav_chrome_layout(GZ_UI_W, GZ_UI_H, GZ_UI_ROUND, bar_h(), GZ_UI_S(180));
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

static lv_obj_t *mk_label(lv_obj_t *parent, const lv_font_t *font, uint32_t rgb,
                          const char *text)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(rgb), 0);
    lv_label_set_text(l, text);
    return l;
}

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

static void chrome_event_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    int id = (int)(intptr_t)lv_event_get_user_data(e);

    if (code == LV_EVENT_PRESSED) {
        s_swiped = false;
    } else if (code == LV_EVENT_GESTURE) {
        s_swiped = true;
        if (s_cb.gesture) s_cb.gesture(lv_indev_get_gesture_dir(lv_indev_active()));
    } else if (code == LV_EVENT_CLICKED) {
        if (s_swiped) return;
        if (id == ID_TOP)       { if (s_cb.hub_toggle) s_cb.hub_toggle(); }
        else if (id == ID_PREV) { if (s_cb.step) s_cb.step(-1); }
        else if (id == ID_NEXT) { if (s_cb.step) s_cb.step(+1); }
        else if (id == ID_HOME) { if (s_cb.home) s_cb.home(); }
        else if (id == ID_HUB) {
            lv_point_t p;
            lv_indev_get_point(lv_indev_active(), &p);
            int t = gz_nav_hub_hit(s_ntiles, s_hub_box.x, s_hub_box.y, s_hub_box.w,
                                   s_hub_box.h, HUB_GAP, (int)p.x, (int)p.y);
            if (t >= s_count) {
                int x = t - s_count;                      /* an extra tile */
                if (x < s_nextra && s_extra[x].fn) s_extra[x].fn();
            } else if (t >= 0) {
                if (s_cb.hub_pick) s_cb.hub_pick(t);
            } else if (p.x < s_hub_box.x || p.y < s_hub_box.y ||
                       p.x >= s_hub_box.x + s_hub_box.w ||
                       p.y >= s_hub_box.y + s_hub_box.h) {
                if (s_cb.hub_toggle) s_cb.hub_toggle();   /* outside the grid: close */
            }                                             /* a gap: stays open */
        }
    }
}

static void wire(lv_obj_t *o, int id)
{
    lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE);
    /* P2 touch feedback: a visible press on every discrete control. The hub
     * overlay (ID_HUB) is excluded — it is the full-screen catcher, not a
     * button, so it must not flash on a tap-to-dismiss. */
    if (id != ID_HUB) {
        lv_obj_add_style(o, press_style(), LV_STATE_PRESSED);
    }
    void *ud = (void *)(intptr_t)id;
    lv_obj_add_event_cb(o, chrome_event_cb, LV_EVENT_PRESSED, ud);
    lv_obj_add_event_cb(o, chrome_event_cb, LV_EVENT_GESTURE, ud);
    lv_obj_add_event_cb(o, chrome_event_cb, LV_EVENT_CLICKED, ud);
}

static lv_obj_t *mk_bar(lv_obj_t *parent, const gz_nav_rect_t *r)
{
    lv_obj_t *b = plain_obj(parent);
    lv_obj_set_pos(b, r->x, r->y);
    lv_obj_set_size(b, r->w, r->h);
    lv_obj_set_style_bg_color(b, lv_color_hex(COL_CARD), 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    if (GZ_UI_ROUND) lv_obj_set_style_radius(b, r->h / 2, 0);   /* pill inside the glass */
    return b;
}

/* ---- build --------------------------------------------------------------- */

static void build_hub(lv_obj_t *top, const gz_nav_chrome_t *g,
                      const char *const *icons)
{
    s_hub = plain_obj(top);
    lv_obj_set_pos(s_hub, 0, 0);
    lv_obj_set_size(s_hub, GZ_UI_W, GZ_UI_H);
    lv_obj_set_style_bg_color(s_hub, lv_color_hex(COL_ABYSS), 0);
    lv_obj_set_style_bg_opa(s_hub, LV_OPA_90, 0);
    wire(s_hub, ID_HUB);
    lv_obj_add_flag(s_hub, LV_OBJ_FLAG_HIDDEN);

    /* Grid box: the safe box on the round glass (already clear of both
     * strips); between the strips on a rectangular panel. */
    int m = GZ_UI_S(10); if (m < 8) m = 8;
    s_hub_box = gz_safe_box(GZ_UI_W, GZ_UI_H, GZ_UI_ROUND, m);
    if (!GZ_UI_ROUND) {
        s_hub_box.y = g->inset_top + m;
        s_hub_box.h = GZ_UI_H - g->inset_top - g->inset_bottom - 2 * m;
    }

    for (int i = 0; i < s_ntiles; ++i) {
        int x, y, w, h;
        if (!gz_nav_hub_cell(s_ntiles, s_hub_box.x, s_hub_box.y, s_hub_box.w,
                             s_hub_box.h, HUB_GAP, i, &x, &y, &w, &h)) continue;
        lv_obj_t *t = plain_obj(s_hub);
        lv_obj_set_pos(t, x, y);
        lv_obj_set_size(t, w, h);
        lv_obj_set_style_bg_color(t, lv_color_hex(COL_CARD), 0);
        lv_obj_set_style_bg_opa(t, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(t, 10, 0);
        lv_obj_set_style_border_width(t, 2, 0);
        lv_obj_set_style_border_color(t, lv_color_hex(COL_RING), 0);
        lv_obj_set_style_border_opa(t, LV_OPA_COVER, 0);
        s_tile[i] = t;

        /* P2 follow-on: the tile is now a discrete pressable object (it was a
         * region of the full-screen catcher), so a press lights it. It still
         * reports the pick by bubbling CLICKED up to the catcher, which maps
         * the point with gz_nav_hub_hit -- pick / gesture / close unchanged. */
        lv_obj_add_flag(t, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_flag(t, LV_OBJ_FLAG_EVENT_BUBBLE);
        lv_obj_add_style(t, press_style(), LV_STATE_PRESSED);

        int ih = lv_font_get_line_height(FONT_ICON);
        int nh = lv_font_get_line_height(FONT_BAR);
        int y0 = (h - ih - 4 - nh) / 2;
        bool extra = (i >= s_count);               /* Log / Settings, after the screens */
        const extra_tile_t *xt = extra ? &s_extra[i - s_count] : nullptr;
        lv_obj_t *ic = mk_label(t, FONT_ICON, extra ? COL_DIM : COL_TEAL,
                                extra ? xt->icon : icons[i]);
        lv_obj_align(ic, LV_ALIGN_TOP_MID, 0, y0);
        lv_obj_t *nm = mk_label(t, FONT_BAR, COL_FOAM, extra ? xt->name : s_names[i]);
        lv_obj_align(nm, LV_ALIGN_TOP_MID, 0, y0 + ih + 4);

        if (i == s_badge_tile) {
            s_badge = mk_label(t, FONT_BADGE, COL_SURVEIL, "");
            lv_obj_align(s_badge, LV_ALIGN_TOP_RIGHT, -6, 4);
        }
    }
}

static void build_top(lv_obj_t *top, const gz_nav_chrome_t *g)
{
    s_top = mk_bar(top, &g->top);
    wire(s_top, ID_TOP);
    lv_obj_set_ext_click_area(s_top, 6);

    int pad = bar_pad();
    /* Name zone: as wide as the widest screen name in the bar font, so the
     * dots never start under the title (a fixed 56 px overlapped "SIGNALS"
     * on the round 1.85B). */
    int namew = 0;
    for (int i = 0; i < s_count; ++i) {
        int w = (int)lv_text_get_width(s_names[i], (uint32_t)strlen(s_names[i]), FONT_BAR, 0);
        if (w > namew) namew = w;
    }
    int nz = pad + namew + DOT_GAP;
    int rz = pad + 46;                 /* "!9+" alert count + link dot         */

    s_name = mk_label(s_top, FONT_BAR, COL_FOAM, "");
    lv_obj_align(s_name, LV_ALIGN_LEFT_MID, pad, 0);

    int dot = GZ_UI_S(6); if (dot < 6) dot = 6;
    int x0 = 0;
    int pitch = gz_nav_dots_pitch(s_count, g->top.w - nz - rz, dot, DOT_GAP, &x0);
    for (int i = 0; i < s_count; ++i) {
        if (pitch == 0) { s_dot[i] = nullptr; continue; }   /* no room: name only */
        lv_obj_t *d = plain_obj(s_top);
        lv_obj_set_size(d, dot, dot);
        lv_obj_set_pos(d, nz + x0 + i * pitch, (g->top.h - dot) / 2);
        lv_obj_set_style_radius(d, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(d, lv_color_hex(COL_RING), 0);
        lv_obj_set_style_bg_opa(d, LV_OPA_COVER, 0);
        s_dot[i] = d;
    }

    s_link = plain_obj(s_top);
    lv_obj_set_size(s_link, 8, 8);
    lv_obj_align(s_link, LV_ALIGN_RIGHT_MID, -pad, 0);
    lv_obj_set_style_radius(s_link, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_color(s_link, lv_color_hex(COL_DIM), 0);
    lv_obj_set_style_border_opa(s_link, LV_OPA_COVER, 0);

    s_alert = mk_label(s_top, FONT_BADGE, COL_SURVEIL, "");
    lv_obj_align(s_alert, LV_ALIGN_RIGHT_MID, -(pad + 8 + 5), 0);
}

static void build_bottom(lv_obj_t *top, const gz_nav_chrome_t *g)
{
    s_bottom = mk_bar(top, &g->bottom);
    static const char *const sym[3] = { LV_SYMBOL_LEFT, LV_SYMBOL_HOME, LV_SYMBOL_RIGHT };
    static const int id[3] = { ID_PREV, ID_HOME, ID_NEXT };
    int bw = g->bottom.w / 3;
    for (int i = 0; i < 3; ++i) {
        lv_obj_t *b = plain_obj(s_bottom);
        lv_obj_set_pos(b, i * bw, 0);
        lv_obj_set_size(b, i == 2 ? g->bottom.w - 2 * bw : bw, g->bottom.h);
        wire(b, id[i]);
        lv_obj_set_ext_click_area(b, 8);      /* a 21 px strip is a small target */
        lv_obj_t *l = mk_label(b, FONT_BAR, i == 1 ? COL_TEAL : COL_FOAM, sym[i]);
        lv_obj_center(l);
    }
}

void gz_ui_chrome_build(const char *const *names, const char *const *icons,
                        int count, int badge_tile, const gz_ui_chrome_cb_t *cb)
{
    if (!names || !icons || !cb || count <= 0) return;
    if (count > GZ_NAV_MAX_SCREENS) count = GZ_NAV_MAX_SCREENS;
    s_names = names;
    s_count = count;
    s_nextra = 0;
    if (cb->alert_log && count + s_nextra < GZ_NAV_MAX_SCREENS)
        s_extra[s_nextra++] = (extra_tile_t){ LV_SYMBOL_WARNING, "Log", cb->alert_log };
    if (cb->settings && count + s_nextra < GZ_NAV_MAX_SCREENS)
        s_extra[s_nextra++] = (extra_tile_t){ LV_SYMBOL_SETTINGS, "Settings", cb->settings };
    s_ntiles = count + s_nextra;
    s_badge_tile = badge_tile;
    s_cb = *cb;

    gz_nav_chrome_t g = gz_ui_chrome_geom();
    lv_obj_t *top = lv_layer_top();
    build_hub(top, &g, icons);      /* first: the strips stay above it */
    build_top(top, &g);
    build_bottom(top, &g);

    s_flash = mk_label(top, FONT_ICON, COL_TEAL, "");
    lv_obj_add_flag(s_flash, LV_OBJ_FLAG_HIDDEN);
}

void gz_ui_chrome_flash(lv_dir_t dir)
{
    if (!s_flash) return;
    const char *sym;
    lv_align_t al;
    switch (dir) {
    case LV_DIR_LEFT:   sym = LV_SYMBOL_LEFT;  al = LV_ALIGN_LEFT_MID;   break;  /* -> next */
    case LV_DIR_RIGHT:  sym = LV_SYMBOL_RIGHT; al = LV_ALIGN_RIGHT_MID;  break;  /* -> prev */
    case LV_DIR_BOTTOM: sym = LV_SYMBOL_HOME;  al = LV_ALIGN_BOTTOM_MID; break;  /* -> home */
    default: return;
    }
    lv_label_set_text(s_flash, sym);
    lv_obj_align(s_flash, al, 0, 0);
    lv_obj_remove_flag(s_flash, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(s_flash);
    s_flash_until = lv_tick_get() + GZ_CHROME_FLASH_MS;
}

/* ---- live state ---------------------------------------------------------- */

void gz_ui_chrome_update(int cur, int alerts, gz_chrome_link_t link)
{
    if (!s_top) return;

    if (s_flash && !lv_obj_has_flag(s_flash, LV_OBJ_FLAG_HIDDEN) &&
        (uint32_t)(lv_tick_get() - s_flash_until) < 0x80000000u)
        lv_obj_add_flag(s_flash, LV_OBJ_FLAG_HIDDEN);     /* window elapsed */

    if (cur != s_last_cur && cur >= 0 && cur < s_count) {
        lv_label_set_text(s_name, s_names[cur]);
        for (int i = 0; i < s_count; ++i) {
            if (s_dot[i])
                lv_obj_set_style_bg_color(s_dot[i],
                    lv_color_hex(i == cur ? COL_TEAL : COL_RING), 0);
            if (s_tile[i])
                lv_obj_set_style_border_color(s_tile[i],
                    lv_color_hex(i == cur ? COL_TEAL : COL_RING), 0);
        }
        s_last_cur = cur;
    }

    if (alerts != s_last_alerts) {
        char buf[16];
        if (alerts <= 0)      buf[0] = '\0';
        else if (alerts > 9)  snprintf(buf, sizeof buf, LV_SYMBOL_WARNING "9+");
        else                  snprintf(buf, sizeof buf, LV_SYMBOL_WARNING "%d", alerts);
        lv_label_set_text(s_alert, buf);
        if (s_badge) lv_label_set_text(s_badge, buf);
        s_last_alerts = alerts;
    }

    if ((int)link != s_last_link) {
        /* Fresh: solid teal. Stale: solid dim. Never: hollow ring. */
        bool solid = link != GZ_CHROME_LINK_NEVER;
        lv_obj_set_style_bg_color(s_link,
            lv_color_hex(link == GZ_CHROME_LINK_FRESH ? COL_TEAL : COL_DIM), 0);
        lv_obj_set_style_bg_opa(s_link, solid ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(s_link, solid ? 0 : 1, 0);
        s_last_link = (int)link;
    }
}

static void apply_visibility(void)
{
    if (!s_top) return;
    if (s_visible) {
        lv_obj_remove_flag(s_top, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(s_bottom, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(s_top, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(s_bottom, LV_OBJ_FLAG_HIDDEN);
    }
    if (s_visible && s_hub_open) lv_obj_remove_flag(s_hub, LV_OBJ_FLAG_HIDDEN);
    else                         lv_obj_add_flag(s_hub, LV_OBJ_FLAG_HIDDEN);
}

void gz_ui_chrome_hub_show(bool open)
{
    if (open == s_hub_open) return;
    s_hub_open = open;
    apply_visibility();
}

void gz_ui_chrome_set_visible(bool on)
{
    if (on == s_visible) return;
    s_visible = on;
    apply_visibility();
}
