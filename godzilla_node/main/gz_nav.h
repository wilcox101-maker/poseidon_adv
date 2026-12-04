/*
 * gz_nav.h — navigation state for the GODZILLA node UI (nav redesign P1,
 * docs/godzilla-ui-redesign-design.md).
 *
 * The screens stay a ring (left = next, right = previous) with one home
 * screen. P1 adds a hub — a launcher overlay on the top layer, reachable from
 * any screen — and swipe-down = home. This header holds the state and the
 * geometry arithmetic only; gz_ui.cpp owns the LVGL objects and calls go_to()
 * with whatever index these functions settle on.
 *
 * Rules pinned here:
 *   - step / home / hub-pick always leave the hub closed;
 *   - while the hub is open a sideways swipe only dismisses it (no blind step
 *     underneath an overlay); swipe-down dismisses it and goes home;
 *   - an out-of-range tile or index never moves the ring.
 *
 * Also here, as plain int arithmetic: where the two chrome strips sit on a
 * rectangular or a round panel, the insets they cost a screen, the radar dial
 * radius that fits between them, and the hub's tile grid.
 *
 * Pure: no LVGL, no Arduino. Host-tested by test/test_godzilla_nav.
 */
#pragma once

#include <stdint.h>
#include <stdbool.h>

#define GZ_NAV_MAX_SCREENS 8

typedef enum {
    GZ_NAV_SWIPE_LEFT = 0,   /* next */
    GZ_NAV_SWIPE_RIGHT,      /* previous */
    GZ_NAV_SWIPE_DOWN,       /* home */
    GZ_NAV_SWIPE_UP          /* unused in P1 */
} gz_nav_swipe_t;

typedef struct {
    uint8_t count;      /* screens in the ring (board dependent: 4 or 5) */
    uint8_t home;       /* index of the home screen */
    uint8_t cur;        /* screen showing now */
    bool    hub_open;   /* launcher overlay up */
} gz_nav_t;

static inline void gz_nav_init(gz_nav_t *n, uint8_t count, uint8_t home)
{
    if (count == 0) count = 1;
    if (count > GZ_NAV_MAX_SCREENS) count = GZ_NAV_MAX_SCREENS;
    if (home >= count) home = 0;
    n->count = count;
    n->home = home;
    n->cur = home;
    n->hub_open = false;
}

static inline bool gz_nav_valid(const gz_nav_t *n, int idx)
{
    return idx >= 0 && idx < (int)n->count;
}

static inline uint8_t gz_nav_next(const gz_nav_t *n)
{
    return (uint8_t)((n->cur + 1u) % n->count);
}

static inline uint8_t gz_nav_prev(const gz_nav_t *n)
{
    return (uint8_t)((n->cur + n->count - 1u) % n->count);
}

/* Each action returns true when the visible screen changed (caller go_to()s
 * n->cur). The hub flag may change either way; read n->hub_open after. */

static inline bool gz_nav_goto(gz_nav_t *n, int idx)
{
    if (!gz_nav_valid(n, idx)) return false;
    n->hub_open = false;
    if ((uint8_t)idx == n->cur) return false;
    n->cur = (uint8_t)idx;
    return true;
}

static inline bool gz_nav_step(gz_nav_t *n, bool forward)
{
    if (n->count < 2) { n->hub_open = false; return false; }
    return gz_nav_goto(n, forward ? gz_nav_next(n) : gz_nav_prev(n));
}

static inline bool gz_nav_go_home(gz_nav_t *n)
{
    return gz_nav_goto(n, n->home);
}

static inline void gz_nav_hub_toggle(gz_nav_t *n)
{
    n->hub_open = !n->hub_open;
}

/* A hub tile was tapped: tile index == screen index. */
static inline bool gz_nav_hub_pick(gz_nav_t *n, int tile)
{
    if (!n->hub_open) return false;
    if (!gz_nav_valid(n, tile)) return false;      /* stays open on a miss */
    return gz_nav_goto(n, tile);
}

static inline bool gz_nav_swipe(gz_nav_t *n, gz_nav_swipe_t dir)
{
    if (n->hub_open) {
        n->hub_open = false;
        return dir == GZ_NAV_SWIPE_DOWN ? gz_nav_go_home(n) : false;
    }
    switch (dir) {
    case GZ_NAV_SWIPE_LEFT:  return gz_nav_step(n, true);
    case GZ_NAV_SWIPE_RIGHT: return gz_nav_step(n, false);
    case GZ_NAV_SWIPE_DOWN:  return gz_nav_go_home(n);
    default:                 return false;
    }
}

/* ---- dot strip (top bar) --------------------------------------------------
 * `count` dots of `dot` px on a `gap` px gap, centred in `avail` px. The gap
 * shrinks (never below 1) until the strip fits. Returns the pitch and writes
 * the x of dot 0 relative to the strip's left edge; 0 when it cannot fit. */
static inline int gz_nav_dots_pitch(int count, int avail, int dot, int gap, int *x0)
{
    if (count <= 0 || dot <= 0) return 0;
    if (gap < 1) gap = 1;
    int w = count * dot + (count - 1) * gap;
    while (w > avail && gap > 1) { --gap; w = count * dot + (count - 1) * gap; }
    if (w > avail) return 0;
    if (x0) *x0 = (avail - w) / 2;
    return dot + gap;
}

/* ---- hub grid --------------------------------------------------------------
 * Two columns up to four tiles, three beyond (5 screens on the RTC boards):
 * 2x2 on the ES3C28P, 3x2 with one empty cell on the 1.85B / AMOLED. */
static inline int gz_nav_hub_cols(int count)
{
    return count <= 1 ? 1 : (count <= 4 ? 2 : 3);
}

static inline int gz_nav_hub_rows(int count)
{
    int c = gz_nav_hub_cols(count);
    return count <= 0 ? 0 : (count + c - 1) / c;
}

/* Which tile is at (x, y)? The grid fills the box bx,by,bw,bh with `gap` px
 * between cells. -1 for a gap, an empty cell, or outside the box. */
static inline int gz_nav_hub_hit(int count, int bx, int by, int bw, int bh,
                                 int gap, int x, int y)
{
    int cols = gz_nav_hub_cols(count), rows = gz_nav_hub_rows(count);
    if (rows == 0 || bw <= 0 || bh <= 0) return -1;
    if (x < bx || y < by || x >= bx + bw || y >= by + bh) return -1;
    int cw = (bw - (cols - 1) * gap) / cols;
    int ch = (bh - (rows - 1) * gap) / rows;
    if (cw <= 0 || ch <= 0) return -1;
    int col = (x - bx) / (cw + gap), row = (y - by) / (ch + gap);
    if (col >= cols || row >= rows) return -1;
    if ((x - bx) - col * (cw + gap) >= cw) return -1;     /* in the gap */
    if ((y - by) - row * (ch + gap) >= ch) return -1;
    int tile = row * cols + col;
    return tile < count ? tile : -1;
}

/* Rectangle of tile `tile` in the same grid gz_nav_hub_hit() tests. False for
 * a tile that does not exist or a box too small to hold the grid. */
static inline bool gz_nav_hub_cell(int count, int bx, int by, int bw, int bh,
                                   int gap, int tile, int *x, int *y, int *w, int *h)
{
    int cols = gz_nav_hub_cols(count), rows = gz_nav_hub_rows(count);
    if (rows == 0 || tile < 0 || tile >= count) return false;
    int cw = (bw - (cols - 1) * gap) / cols;
    int ch = (bh - (rows - 1) * gap) / rows;
    if (cw <= 0 || ch <= 0) return false;
    *x = bx + (tile % cols) * (cw + gap);
    *y = by + (tile / cols) * (ch + gap);
    *w = cw;
    *h = ch;
    return true;
}

/* ---- chrome strips ---------------------------------------------------------
 * Top bar and bottom bar, `bar_h` px tall.
 *   - rectangular panel: full width, flush with the top and bottom edges;
 *   - round panel: `round_w` px wide chords, pushed in from the rim just far
 *     enough that all four corners stay inside the glass.
 * inset_top / inset_bottom are what a screen loses at each end. */
typedef struct { int x, y, w, h; } gz_nav_rect_t;

typedef struct {
    gz_nav_rect_t top, bottom;
    int inset_top, inset_bottom;
} gz_nav_chrome_t;

static inline int gz_nav_isqrt(int v)
{
    int r = 0;
    while ((r + 1) * (r + 1) <= v) ++r;
    return r;
}

static inline gz_nav_chrome_t gz_nav_chrome_layout(int w, int h, bool round,
                                                   int bar_h, int round_w)
{
    gz_nav_chrome_t c;
    if (bar_h < 1) bar_h = 1;
    if (!round) {
        c.top.x = 0;    c.top.y = 0;             c.top.w = w;    c.top.h = bar_h;
        c.bottom.x = 0; c.bottom.y = h - bar_h;  c.bottom.w = w; c.bottom.h = bar_h;
        c.inset_top = bar_h;
        c.inset_bottom = bar_h;
        return c;
    }
    int r = (w < h ? w : h) / 2;
    int half = round_w / 2;
    if (half > r * 7 / 10) half = r * 7 / 10;    /* keep the chord well inside */
    if (half < 1) half = 1;
    /* Outer corners at distance d from the centre line: half^2 + d^2 <= r^2. */
    int d = gz_nav_isqrt(r * r - half * half);
    int y0 = h / 2 - d + 1;                       /* 1 px clear of the rim */
    if (y0 < 0) y0 = 0;
    c.top.x = w / 2 - half;    c.top.y = y0;                c.top.w = 2 * half;    c.top.h = bar_h;
    c.bottom.x = w / 2 - half; c.bottom.y = h - y0 - bar_h; c.bottom.w = 2 * half; c.bottom.h = bar_h;
    c.inset_top = y0 + bar_h;
    c.inset_bottom = y0 + bar_h;
    return c;
}

/* Radar dial radius between the strips: the panel's own radius (`base_r`,
 * gz_geom_radar_r_max) unless the space left between the insets is shorter. */
static inline int gz_nav_radar_r(int base_r, int h, int inset_top, int inset_bottom)
{
    int fit = (h - inset_top - inset_bottom) / 2 - 2;
    if (fit < 1) fit = 1;
    return base_r < fit ? base_r : fit;
}

/* y shift that brings a block [top, bottom) inside [lo, hi): 0 if it already
 * fits where it is, the smallest move if it pokes out one end, centred if it
 * is taller than the space (so both ends lose the same). */
static inline int gz_nav_fit_dy(int top, int bottom, int lo, int hi)
{
    if (bottom - top > hi - lo) return lo + ((hi - lo) - (bottom - top)) / 2 - top;
    if (top < lo) return lo - top;
    if (bottom > hi) return hi - bottom;
    return 0;
}

/* Is the chrome showing? Never under a full-screen page (self-test, priority
 * alert). Always with the hub open. On an auto-hide screen (the watch face)
 * only during a peek: `peek_left_ms` > 0, set on entry and by a swipe-up, so
 * the navigation is discoverable there without sitting on the dial. */
static inline bool gz_nav_chrome_visible(bool full_page, bool hub_open,
                                         bool autohide_screen, uint32_t peek_left_ms)
{
    if (full_page) return false;
    if (hub_open) return true;
    if (autohide_screen) return peek_left_ms > 0u;
    return true;
}

#define GZ_NAV_PEEK_MS 2500u

/* Time left in a peek that ends at `until_ms` (0 when over). Wrap-safe for
 * peeks far shorter than the millis() period. */
static inline uint32_t gz_nav_peek_left(uint32_t now_ms, uint32_t until_ms)
{
    uint32_t left = until_ms - now_ms;
    return (left == 0u || left > GZ_NAV_PEEK_MS) ? 0u : left;
}

/* Bottom offset (px up from the panel edge) of a text line that used to sit
 * `design_off` px up: unchanged unless the bottom strip now reaches it. */
static inline int gz_nav_foot_off(int design_off, int inset_bottom, int gap)
{
    int need = inset_bottom + gap;
    return design_off > need ? design_off : need;
}
