/*
 * gz_ui_history.h — the Alert log page (PUIE evaluation 2026-12-07, #11).
 * LVGL 9; called only from the UI task in gz_ui.cpp, like every LVGL surface.
 *
 * A standalone page (outside the swipe ring, chrome hidden), opened from the
 * hub's Log tile. It lists the last GZ_ALERT_LOG_MAX priority alerts newest
 * first, from PSPE's RAM ring (gz_ui_alert_history, #220): family + address
 * tail, then "when | with you | peak". Tap a row to hunt that device; tap the
 * header (or swipe down / right) to go back. RAM only: empty after a boot.
 * Text is the pure gz_history_view.h.
 */
#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <lvgl.h>
#include "gz_alert_log.h"   /* gz_alert_event_t */

#define GZ_UI_HISTORY_BACK (-2)   /* gz_ui_history_tap: the header (Back) */

/* Build the page into `scr` (an lv_obj_create(NULL) screen). */
void gz_ui_history_build(lv_obj_t *scr);

/* Re-read the log and redraw. Call on open and ~4 Hz while open. */
void gz_ui_history_refresh(uint32_t now_ms);

/* Scroll back to the newest event (call when the page opens). */
void gz_ui_history_show(void);

/* A tap at (x, y): GZ_UI_HISTORY_BACK on the header, the row index (0 =
 * newest) on an event, else -1. */
int gz_ui_history_tap(int32_t x, int32_t y);

/* The event at row `i` as last drawn. False if there is none. */
bool gz_ui_history_event(int i, gz_alert_event_t *out);
