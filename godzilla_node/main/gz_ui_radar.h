/*
 * gz_ui_radar.h — the P2b radar screen (LVGL 9). Called only from the UI task
 * in gz_ui.cpp, like everything else that touches LVGL.
 */
#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <lvgl.h>

/* The dial is retired from the UI (list-view redesign): the home screen is now
 * gz_ui_list. The presenter below is kept compiled out for one release behind
 * this flag (bench-before-burn); -DGZ_UI_RADAR_LEGACY=1 restores the dial as
 * home. gz_radar.h's geometry stays either way (native tests reference it). */
#ifndef GZ_UI_RADAR_LEGACY
#define GZ_UI_RADAR_LEGACY 0
#endif

/* Build the radar into `scr` (an lv_obj_create(NULL) screen). `inset_top` /
 * `inset_bottom` are the px the navigation chrome takes at each end
 * (gz_ui_chrome_geom): the dial is centred and sized in what is left, and the
 * footer lines sit above the bottom strip. 0, 0 gives the full-panel layout. */
void gz_ui_radar_build(lv_obj_t *scr, int inset_top, int inset_bottom);

/* Re-read the radar table and move the dots / sweep / card. ~4 Hz. */
void gz_ui_radar_refresh(uint32_t now_ms);

/* Long-press on the radar. With a detail card open: pick that contact for the
 * Hunt screen and return true (the caller shows it). Otherwise start a Recon
 * session on the SD card, or stop the running one, and return false; the REC
 * line above the footer shows the result. */
bool gz_ui_radar_long_press(void);

/* A tap at (x, y) on the radar screen: closes an open card, or opens the
 * card for the nearest dot within a finger's width. */
void gz_ui_radar_tap(int32_t x, int32_t y, uint32_t now_ms);
