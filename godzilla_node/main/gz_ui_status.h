/*
 * gz_ui_status.h — GODZILLA Status-screen layout.
 *
 * Extracted from gz_ui.cpp (the layout half only) so the screen can be
 * host-rendered for the README gallery by tools/render_godzilla, the same way
 * the other screens (gz_ui_list / _hunt / _lab) already live in their own
 * host-clean modules. gz_ui_status_build() just creates the label column; the
 * hardware refresh (heap / touch / IMU / power reads) stays in gz_ui.cpp and
 * fills the labels below. LVGL 9; built only from the UI task.
 */
#pragma once

#include <lvgl.h>

#include "gz_board.h"   /* GZ_BOARD_HAS_IMU / GZ_BOARD_POWER guards */

/* The status labels. Defined here, filled by refresh_status_screen() in
 * gz_ui.cpp (and with sample text by the gallery render harness). */
extern lv_obj_t *s_lbl_name, *s_lbl_up, *s_lbl_ble, *s_lbl_wifi,
                *s_lbl_age, *s_lbl_mem, *s_lbl_hw, *s_lbl_touch, *s_lbl_sub;
#if GZ_BOARD_POWER
extern lv_obj_t *s_lbl_pwr;
#endif
#if GZ_BOARD_HAS_IMU
extern lv_obj_t *s_lbl_imu;
#endif
#if GZ_BOARD_HAS_SD
/* Recon line ("Recon off" / "Recon REC 12" ...). Recon's on-screen home since
 * the radar dial left the ring: a long-press on Status starts / stops it. */
extern lv_obj_t *s_lbl_rec;
#endif

/* Build the status label column into `scr` (laid out inside the chrome insets). */
void gz_ui_status_build(lv_obj_t *scr);
