/*
 * gz_help.h — pure decision + layout core for the first-run gesture help card
 * (nav redesign §3, docs/godzilla-ui-redesign-design.md). PURE.
 *
 * The card names the gesture set once per node, since gestures are otherwise
 * invisible. It is shown at boot while gz_ui_settings_t.ui_flags lacks
 * GZ_UI_FLAG_HELP_SEEN (PSPE #215, settings blob v4) and dismissed only by its
 * own button, which sets the bit and persists it. A tap elsewhere on the card
 * never dismisses it, so a stray boot tap can't bury it unread.
 *
 * This header holds everything that can be decided without LVGL:
 *   - should-show / mark-seen over the flags byte;
 *   - the line table (the watch-face swipe-up line only where there is a watch
 *     face, i.e. RTC boards);
 *   - the panel layout inside a safe box: a panel sized to its content and
 *     centred, title band, one band per line, button band.
 * gz_ui_help.cpp draws it; gz_ui.cpp decides when and persists.
 *
 * Pure: stdint/stdbool only; compiles as C and C++. Native-tested in
 * test_godzilla_help.
 */
#pragma once

#include <stdint.h>
#include <stdbool.h>

#include "gz_safearea.h"        /* gz_rect_t */
#include "ui/faces/gz_faces.h"  /* GZ_UI_FLAG_HELP_SEEN */

/* ---- show / dismiss ------------------------------------------------------ */

static inline bool gz_help_should_show(uint8_t ui_flags)
{
    return (ui_flags & GZ_UI_FLAG_HELP_SEEN) == 0;
}

/* The flags byte after the card's button is pressed. Every other bit kept. */
static inline uint8_t gz_help_mark_seen(uint8_t ui_flags)
{
    return (uint8_t)(ui_flags | GZ_UI_FLAG_HELP_SEEN);
}

/* ---- lines --------------------------------------------------------------- */

/* Glyph per line; gz_ui_help.cpp maps these to LV_SYMBOL_* so this header
 * stays free of LVGL. */
typedef enum {
    GZ_HELP_SYM_SIDEWAYS = 0,   /* swipe left / right */
    GZ_HELP_SYM_DOWN,           /* swipe down         */
    GZ_HELP_SYM_TAP,            /* tap the top bar    */
    GZ_HELP_SYM_HOLD,           /* long-press         */
    GZ_HELP_SYM_UP              /* swipe up           */
} gz_help_sym_t;

typedef struct {
    gz_help_sym_t sym;
    const char   *text;
} gz_help_line_t;

#define GZ_HELP_MAX_LINES 5

/* Short enough for Montserrat 14 inside the 240x320 safe box. */
static const gz_help_line_t gz_help_line_table[GZ_HELP_MAX_LINES] = {
    { GZ_HELP_SYM_SIDEWAYS, "Swipe: next / back" },
    { GZ_HELP_SYM_DOWN,     "Swipe down: home"   },
    { GZ_HELP_SYM_TAP,      "Tap top bar: all"   },
    { GZ_HELP_SYM_HOLD,     "Hold: screen action" },
    { GZ_HELP_SYM_UP,       "Watch: swipe up"    },   /* RTC boards only */
};

/* Number of lines this board shows: the swipe-up line needs a watch face,
 * which only RTC boards build. The table is ordered so the first n apply. */
static inline int gz_help_line_count(bool has_watch)
{
    return has_watch ? GZ_HELP_MAX_LINES : GZ_HELP_MAX_LINES - 1;
}

/* ---- layout -------------------------------------------------------------- */

typedef struct {
    gz_rect_t panel;    /* the card itself, centred in the box     */
    gz_rect_t title;    /* title band                              */
    gz_rect_t button;   /* "GOT IT" button, centred horizontally   */
    int rows_x, rows_y; /* top-left of line 0                      */
    int rows_w;         /* width of every line band                */
    int row_h;          /* height of one line band                 */
    int n_rows;
} gz_help_layout_t;

/* Lay the card out inside `box` (normally gz_safe_box for the board). `pad` is
 * the inner margin, `gap` the space between title / lines / button. The panel
 * is exactly as tall as its content and centred vertically; it takes the full
 * box width. The button is `btn_w` wide, clamped to the panel's inner width.
 * Returns false (and leaves *L zeroed) if the content can't fit the box —
 * the caller then retries with a smaller font. */
static inline bool gz_help_layout(gz_rect_t box, int pad, int gap, int title_h,
                                  int row_h, int n_rows, int btn_w, int btn_h,
                                  gz_help_layout_t *L)
{
    if (!L) return false;
    gz_help_layout_t z = { {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, 0, 0, 0, 0, 0 };
    *L = z;
    if (pad < 0 || gap < 0 || title_h <= 0 || row_h <= 0 || btn_w <= 0 || btn_h <= 0 ||
        n_rows < 0 || n_rows > GZ_HELP_MAX_LINES)
        return false;

    int inner_w = box.w - 2 * pad;
    int need_h  = pad + title_h + gap + n_rows * row_h + gap + btn_h + pad;
    if (inner_w <= 0 || need_h > box.h) return false;

    L->panel.x = box.x;
    L->panel.w = box.w;
    L->panel.h = need_h;
    L->panel.y = box.y + (box.h - need_h) / 2;

    L->title.x = L->panel.x + pad;
    L->title.y = L->panel.y + pad;
    L->title.w = inner_w;
    L->title.h = title_h;

    L->rows_x = L->panel.x + pad;
    L->rows_y = L->title.y + title_h + gap;
    L->rows_w = inner_w;
    L->row_h  = row_h;
    L->n_rows = n_rows;

    int bw = btn_w < inner_w ? btn_w : inner_w;
    L->button.w = bw;
    L->button.h = btn_h;
    L->button.x = L->panel.x + (L->panel.w - bw) / 2;
    L->button.y = L->rows_y + n_rows * row_h + gap;
    return true;
}

/* Top-left y of line `i` (0-based) in a laid-out card. */
static inline int gz_help_row_y(const gz_help_layout_t *L, int i)
{
    return L->rows_y + i * L->row_h;
}

/* True iff (x, y) falls on the button. Used by the draw layer only as a
 * cross-check; the button is a discrete LVGL object. */
static inline bool gz_help_hit_button(const gz_help_layout_t *L, int x, int y)
{
    return x >= L->button.x && x < L->button.x + L->button.w &&
           y >= L->button.y && y < L->button.y + L->button.h;
}
