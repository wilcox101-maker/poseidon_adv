/*
 * gz_ui_chrome.h — persistent navigation chrome + hub launcher for the
 * GODZILLA node UI (nav redesign P1, docs/godzilla-ui-redesign-design.md).
 * LVGL 9; called only from the UI task in gz_ui.cpp, like every LVGL surface.
 *
 * Built once on the top layer, so it survives lv_screen_load():
 *   - top bar: screen name, one dot per screen (current lit), alert count,
 *     link dot. A tap opens / closes the hub.
 *   - bottom bar: previous, home, next.
 *   - hub: a launcher overlay with one tile per screen, plus optional
 *     Log and Settings (gear) tiles; a tap on a tile jumps there, a tap outside the grid
 *     closes it.
 *
 * This file only draws and reports input. The navigation rules are the pure,
 * host-tested gz_nav.h; gz_ui.cpp owns the gz_nav_t and the screens, and is
 * told what was pressed through gz_ui_chrome_cb_t.
 */
#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <lvgl.h>

#include "gz_nav.h"

/* Link dot. The node keeps no peer table, so this is link state, not a peer
 * count: has a detection batch gone out, and how recently. */
typedef enum {
    GZ_CHROME_LINK_NEVER = 0,   /* nothing published since boot */
    GZ_CHROME_LINK_STALE,       /* published, but not lately     */
    GZ_CHROME_LINK_FRESH        /* published within the window   */
} gz_chrome_link_t;

#define GZ_CHROME_LINK_FRESH_MS 60000u

typedef struct {
    void (*step)(int dir);          /* -1 previous, +1 next          */
    void (*home)(void);
    void (*hub_toggle)(void);       /* top bar, or a tap outside the grid */
    void (*hub_pick)(int tile);     /* tile index == screen index    */
    void (*gesture)(lv_dir_t dir);  /* a swipe that began on the chrome / hub */
    void (*settings)(void);         /* optional: adds a gear tile after the
                                     * screens; tapping it calls this. NULL =
                                     * no tile. */
    void (*alert_log)(void);        /* optional: adds an alert-log tile before
                                     * Settings. NULL = no tile. */
} gz_ui_chrome_cb_t;

/* Where the strips sit on this board and what they cost a screen. Pure
 * (gz_nav_chrome_layout on the board's dims); valid before the build, so a
 * screen can be laid out between the insets. */
gz_nav_chrome_t gz_ui_chrome_geom(void);

/* Build the chrome and the (hidden) hub. `names` / `icons` are `count` static
 * strings in screen order; `badge_tile` is the tile that carries the alert
 * count (the radar), or -1. Call once, after the screens exist. */
void gz_ui_chrome_build(const char *const *names, const char *const *icons,
                        int count, int badge_tile, const gz_ui_chrome_cb_t *cb);

/* Show the current screen, alert count and link state. Cheap when nothing
 * changed; call after every screen change and on the ~4 Hz refresh. */
void gz_ui_chrome_update(int cur, int alerts, gz_chrome_link_t link);

/* Open / close the hub overlay. */
void gz_ui_chrome_hub_show(bool open);

/* P2 touch feedback: briefly flash an edge chevron confirming a recognised
 * swipe (the screen swap is un-animated, so this is the only motion cue).
 * dir is LV_DIR_LEFT / _RIGHT / _BOTTOM; anything else is ignored. */
void gz_ui_chrome_flash(lv_dir_t dir);

/* Hide the whole chrome (and the hub) under a full-screen page — the bench
 * self-test, the priority alert — and bring it back after. */
void gz_ui_chrome_set_visible(bool on);
