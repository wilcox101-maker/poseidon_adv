/*
 * gz_face_customiser.h — the on-device UI customiser screen
 * (watch-faces orders, unit 4).
 *
 * The Settings screen, opened from the hub's gear tile (gz_ui.cpp): a column of
 * rows laid inside the shape safe-area box (gz_safearea.h) so nothing clips on
 * a round or rectangular panel. Only rows with a live consumer on this board
 * are shown (gz_cust_rows.h): Alerts, Case finish on watch boards, and Done;
 * the face picker, accent, background, always-on and pod rows return with
 * GZ_CUST_FACE_ROWS=1 once a face dispatcher exists. A tap on a row steps that setting with
 * the pure cyclers in gz_customiser.h (the pod picker offers only board-
 * sourceable complications) and persists the result through the unit-1 NVS
 * writer (gz_face_store.h). No face/complication a board can't source is ever
 * offered.
 *
 * Firmware-only (LVGL). The pure model (options, cyclers, safe-area box) is
 * native-tested in test_godzilla_customiser and test_godzilla_cust_rows; this
 * file is the rendering, checked with tools/render_godzilla.
 */
#pragma once

#include <lvgl.h>
#include "gz_faces.h"           /* gz_ui_settings_t (same dir: ui/faces/) */

/* Build the customiser onto `parent`, loading the saved settings. */
void gz_face_customiser_build(lv_obj_t *parent);

/* Reload the saved settings and redraw every row (call when the screen opens). */
void gz_face_customiser_show(void);

/* Route a tap at (x, y): the row it hits steps that setting and is persisted. */
void gz_face_customiser_tap(int x, int y);

/* The settings currently shown/edited (for the face dispatcher to apply). */
const gz_ui_settings_t *gz_face_customiser_settings(void);

/* Called when the Done row is tapped (gz_ui.cpp leaves Settings). */
void gz_face_customiser_set_on_done(void (*fn)(void));

/* Back one level: if the Alerts subpage is up, close it and return true;
 * on the main page return false (the caller leaves Settings). */
bool gz_face_customiser_back(void);
