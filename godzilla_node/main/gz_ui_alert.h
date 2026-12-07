/*
 * gz_ui_alert.h — priority ALERT overlay (detection §4 item 6, LVGL 9). Called
 * only from the UI task in gz_ui.cpp, like every other LVGL surface.
 *
 * A full-screen overlay on the top layer that pops when a HIGH-confidence
 * surveillance / recording family, or a tracker seen repeatedly, appears in the
 * node's own radar table. The decision core (which family, when, priority,
 * rate-limit, 60 s auto-clear) is the pure, host-tested gz_alert.h; this file is
 * only the rendering and the per-device rate-limit bookkeeping.
 *
 * Passive: it reads the radar snapshot the scanners already fill — no new
 * capture path, nothing transmits.
 */
#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <lvgl.h>
#include "gz_alert_log.h"   /* gz_alert_event_t, GZ_ALERT_LOG_MAX */

/* Build the (hidden) overlay on the top layer. Call once from the UI task. */
void gz_ui_alert_build(void);

/* Poll the radar table and raise / refresh / auto-clear the overlay.
 * `alert_mask` is the persisted per-family enable mask (gz_ui_settings_t);
 * `always_on` dims the overlay for the always-on screen. ~4 Hz from ui_task. */
void gz_ui_alert_tick(uint16_t alert_mask, bool always_on, uint32_t now_ms);

/* A screen tap arrived (call from inside the LVGL event, so the tap point is
 * known). If the overlay is showing, dismiss it and return true — the tap is
 * consumed and must not also act on the screen beneath. A tap on the HUNT
 * button also selects this device as the hunt target; the caller then sees
 * gz_ui_alert_take_hunt() return true and should show the Hunt screen. */
bool gz_ui_alert_tap(void);

/* True once after a HUNT tap selected the alerting device (then cleared). */
bool gz_ui_alert_take_hunt(void);

/* True while the overlay is visible. */
bool gz_ui_alert_active(void);

/* Alert history, UI task only: copy up to `max` of the last GZ_ALERT_LOG_MAX
 * raises, newest first; returns the count. *total (optional) gets the raises
 * since boot, including any the ring has dropped. RAM only: empty after boot. */
int gz_ui_alert_history(gz_alert_event_t *out, int max, uint32_t *total);
