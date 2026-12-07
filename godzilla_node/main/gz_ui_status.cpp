/*
 * gz_ui_status.cpp — GODZILLA Status-screen layout. See gz_ui_status.h.
 *
 * Layout only (host-clean): the live values are written by
 * refresh_status_screen() in gz_ui.cpp, which owns the hardware reads and the
 * label handles declared here. Deepwater palette (shared with gz_ui.cpp).
 */
#include "gz_ui_status.h"

#include "gz_geom.h"        /* GZ_UI_W / GZ_UI_H, gz_geom_col_w */
#include "gz_ui_chrome.h"   /* gz_nav_chrome_t, gz_ui_chrome_geom */

/* Deepwater palette (mirrors the values in gz_ui.cpp). */
#define GZ_COL_ABYSS   0x031627   /* background */
#define GZ_COL_FOAM    0xBDEBEB   /* primary text */
#define GZ_COL_TEAL    0x2EC4B6   /* accent / headings */
#define GZ_COL_DIM     0x5E8CA8   /* secondary text */

lv_obj_t *s_lbl_name, *s_lbl_up, *s_lbl_ble, *s_lbl_wifi,
         *s_lbl_age, *s_lbl_mem, *s_lbl_hw, *s_lbl_touch, *s_lbl_sub;
#if GZ_BOARD_POWER
lv_obj_t *s_lbl_pwr;
#endif
#if GZ_BOARD_HAS_IMU
lv_obj_t *s_lbl_imu;
#endif
#if GZ_BOARD_HAS_SD
lv_obj_t *s_lbl_rec;
#endif

static lv_obj_t *add_label(lv_obj_t *parent, const lv_font_t *font, uint32_t rgb)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(rgb), 0);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text(l, "");
    return l;
}

void gz_ui_status_build(lv_obj_t *scr)
{
    lv_obj_set_style_bg_color(scr, lv_color_hex(GZ_COL_ABYSS), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

    /* Column kept inside the round glass: inscribed radius 180 px, so a
     * ~250 px-wide column centred on the screen stays clear of the edge. */
    lv_obj_t *col = lv_obj_create(scr);
    lv_obj_remove_style_all(col);
    lv_obj_remove_flag(col, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(col, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(col, gz_geom_col_w(250, GZ_UI_W), LV_SIZE_CONTENT);   /* 250 on the 1.85B */
    lv_obj_center(col);
    lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(col, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(col, 6, 0);

    s_lbl_name = add_label(col, &lv_font_montserrat_28, GZ_COL_TEAL);
    lv_obj_t *sub = add_label(col, &lv_font_montserrat_14, GZ_COL_DIM);
    s_lbl_sub = sub;
    s_lbl_up   = add_label(col, &lv_font_montserrat_16, GZ_COL_FOAM);
    s_lbl_ble  = add_label(col, &lv_font_montserrat_16, GZ_COL_FOAM);
    s_lbl_wifi = add_label(col, &lv_font_montserrat_16, GZ_COL_FOAM);
    s_lbl_age  = add_label(col, &lv_font_montserrat_16, GZ_COL_FOAM);
#if GZ_BOARD_HAS_SD
    s_lbl_rec  = add_label(col, &lv_font_montserrat_16, GZ_COL_FOAM);
#endif
    s_lbl_mem  = add_label(col, &lv_font_montserrat_14, GZ_COL_DIM);
    s_lbl_hw   = add_label(col, &lv_font_montserrat_14, GZ_COL_DIM);
    s_lbl_touch = add_label(col, &lv_font_montserrat_14, GZ_COL_DIM);
#if GZ_BOARD_HAS_IMU
    s_lbl_imu   = add_label(col, &lv_font_montserrat_14, GZ_COL_DIM);
#endif
#if GZ_BOARD_POWER
    s_lbl_pwr   = add_label(col, &lv_font_montserrat_14, GZ_COL_DIM);
#endif
    /* Item J: a tap on this screen opens the bench self-test page. On boards
     * with a TF slot a long-press starts / stops a Recon session. */
    lv_obj_t *hint = add_label(col, &lv_font_montserrat_14, GZ_COL_TEAL);
#if GZ_BOARD_HAS_SD
    lv_label_set_text(hint, "tap: self-test | hold: Recon");
#else
    lv_label_set_text(hint, "tap: self-test");
#endif

    /* Chrome-inset fix: the column is centred, so it only reaches a strip when
     * it is taller than the space between them (the 240x320 ES3C28P). Close
     * the row gap, never the text, until it fits. */
    {
        const gz_nav_chrome_t cg = gz_ui_chrome_geom();
        const int avail = GZ_UI_H - cg.inset_top - cg.inset_bottom - 4;
        int pad = 6;
        lv_obj_update_layout(col);
        while (pad > 0 && lv_obj_get_height(col) > avail) {
            lv_obj_set_style_pad_row(col, --pad, 0);
            lv_obj_update_layout(col);
        }
    }
}
