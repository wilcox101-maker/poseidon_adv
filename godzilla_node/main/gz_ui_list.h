/*
 * gz_ui_list.h — the GODZILLA home screen: a strength-ranked detection list
 * (list-view redesign, docs/godzilla-list-view-design.md). It replaces the
 * radar dial, whose hashed bearing implied a direction a single-vantage node
 * cannot derive. LVGL 9; called only from the UI task in gz_ui.cpp.
 *
 * Presenter only: it reads a gz_radar snapshot and lays out rows. The filter,
 * sort and formatting are the pure, host-tested gz_list.h; the table, the
 * store and the hunt screen are unchanged.
 */
#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <lvgl.h>

/* Build the list into `scr`. inset_top / inset_bottom are the px the P1 chrome
 * takes at each end (gz_ui_chrome_geom), so the chips and list sit between the
 * bars. `on_pick` is called after a row selects its hunt target — gz_ui.cpp
 * sit between the bars. */
void gz_ui_list_build(lv_obj_t *scr, int inset_top, int inset_bottom);

/* Re-read the table and repaint the chips and visible rows. ~4 Hz. */
void gz_ui_list_refresh(uint32_t now_ms);

/* A tap at (x, y): a chip changes the filter (returns false); a row selects
 * that contact as the hunt target (returns true — the caller loads hunt). */
bool gz_ui_list_tap(int32_t x, int32_t y, uint32_t now_ms);

/* A long-press at (x, y): pin / unpin the row under it (sticky above the
 * strength sort). No navigation. */
void gz_ui_list_long_press(int32_t x, int32_t y, uint32_t now_ms);
