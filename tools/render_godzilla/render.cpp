/*
 * render.cpp — GODZILLA screen-gallery render harness (host).
 * Links the real screen modules + LVGL 9.2.2 and dumps a PPM per screen for
 * the board it is compiled for (-DGZ_BOARD_* chosen by the build script).
 * Sample data only (stubs.cpp); no device access. Not shipped in firmware.
 */
#include <lvgl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gz_geom.h"        /* GZ_UI_W / GZ_UI_H */
#include "gz_ui_chrome.h"
#include "gz_ui_list.h"
#include "gz_ui_hunt.h"
#include "gz_ui_lab.h"
#include "gz_ui_status.h"
#include "gz_ui_help.h"     /* first-run gesture help card (one extra frame) */
#include "gz_ui_alert.h"    /* priority alert overlay (one extra frame) */
#include "ui/faces/gz_face_customiser.h"   /* Settings screen (one extra frame) */
#include "gz_ui_history.h"   /* Alert log page (one extra frame) */
#if GZ_BOARD_HAS_RTC
#include "gz_ui_watch.h"
#endif

#ifndef BOARD_NAME
#define BOARD_NAME "board"
#endif

static int       G_W, G_H;
static uint16_t *g_fb;   /* captured RGB565 framebuffer */

static void flush_cb(lv_display_t *d, const lv_area_t *a, uint8_t *px)
{
    const uint16_t *src = (const uint16_t *)px;
    for (int y = a->y1; y <= a->y2; ++y)
        for (int x = a->x1; x <= a->x2; ++x)
            g_fb[y * G_W + x] = *src++;
    lv_display_flush_ready(d);
}

static void write_ppm(const char *path)
{
    FILE *f = fopen(path, "wb");
    if (!f) { perror(path); return; }
    fprintf(f, "P6\n%d %d\n255\n", G_W, G_H);
    for (int i = 0; i < G_W * G_H; ++i) {
        uint16_t c = g_fb[i];
        unsigned char rgb[3] = {
            (unsigned char)(((c >> 11) & 0x1F) * 255 / 31),
            (unsigned char)(((c >> 5)  & 0x3F) * 255 / 63),
            (unsigned char)(( c        & 0x1F) * 255 / 31),
        };
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
}

/* no-op chrome callbacks (never fired in a static render) */
static void cb_step(int d){ (void)d; }
static void cb_home(void){}
static void cb_hub_toggle(void){}
static void cb_hub_pick(int t){ (void)t; }
static void cb_gesture(lv_dir_t d){ (void)d; }
static void cb_settings(void){}
static void cb_alert_log(void){}

/* Screen ring, mirroring gz_ui.cpp. */
enum {
    S_SIGNALS = 0, S_HUNT, S_LAB,
#if GZ_BOARD_HAS_RTC
    S_WATCH,
#endif
    S_STATUS, S_COUNT
};
static const char *const k_name[] = {
    "SIGNALS", "HUNT", "LAB",
#if GZ_BOARD_HAS_RTC
    "WATCH",
#endif
    "STATUS",
};
static const char *const k_icon[] = {
    LV_SYMBOL_GPS, LV_SYMBOL_EYE_OPEN, LV_SYMBOL_BLUETOOTH,
#if GZ_BOARD_HAS_RTC
    LV_SYMBOL_BELL,
#endif
    LV_SYMBOL_LIST,
};
static const char *const k_file[] = {
    "signals", "hunt", "lab",
#if GZ_BOARD_HAS_RTC
    "watch",
#endif
    "status",
};

static void fill_status_sample(void)
{
    lv_label_set_text(s_lbl_name, "GODZILLA");
    lv_label_set_text(s_lbl_sub,  "POSEIDON detection node");
    lv_label_set_text(s_lbl_up,   "up 2h 14m  |  ch 6");
    lv_label_set_text(s_lbl_ble,  "BLE  1832 sent | 7 last");
    lv_label_set_text(s_lbl_wifi, "Wi-Fi  964 sent | 4 last");
    lv_label_set_text(s_lbl_age,  "last publish 1s");
#if GZ_BOARD_HAS_SD
    lv_label_set_text(s_lbl_rec,  "Recon REC 128");
#endif
    lv_label_set_text(s_lbl_mem,  "heap 142 KB | PSRAM 2048 KB");
#if GZ_BOARD_DISPLAY == 1
    lv_label_set_text(s_lbl_hw,   "I2C 2 dev | panel rev 2");
#elif GZ_BOARD_DISPLAY == 2
    lv_label_set_text(s_lbl_hw,   "I2C 3 dev | CO5300 AMOLED");
#else
    lv_label_set_text(s_lbl_hw,   "I2C 2 dev | ILI9341V");
#endif
    lv_label_set_text(s_lbl_touch,"touch ready | tap 120,160");
#if GZ_BOARD_HAS_IMU
    lv_label_set_text(s_lbl_imu,  "IMU still | rot 0");
#endif
#if GZ_BOARD_POWER
    lv_label_set_text(s_lbl_pwr,  "batt 92% | 3.95 V");
#endif
}

int main(int argc, char **argv)
{
    const char *outdir = (argc > 1) ? argv[1] : ".";
    lv_init();
    G_W = GZ_UI_W; G_H = GZ_UI_H;
    g_fb = (uint16_t *)calloc((size_t)G_W * G_H, sizeof(uint16_t));

    lv_display_t *disp = lv_display_create(G_W, G_H);
    size_t bufbytes = (size_t)G_W * G_H * 2;
    void *drawbuf = malloc(bufbytes);
    lv_display_set_color_format(disp, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(disp, drawbuf, NULL, bufbytes, LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(disp, flush_cb);
    lv_tick_inc(5000);

    const uint32_t now = 134000;   /* ~2 min uptime, sample */

    gz_nav_chrome_t cg = gz_ui_chrome_geom();

    /* Build every screen as gz_ui.cpp's ui_task does. */
    lv_obj_t *scr[S_COUNT];
    for (int i = 0; i < S_COUNT; ++i) scr[i] = lv_obj_create(NULL);

    gz_ui_list_build(scr[S_SIGNALS], cg.inset_top, cg.inset_bottom);
    gz_ui_hunt_build(scr[S_HUNT]);
    gz_ui_lab_build(scr[S_LAB]);
#if GZ_BOARD_HAS_RTC
    gz_ui_watch_build(scr[S_WATCH]);
#endif
    gz_ui_status_build(scr[S_STATUS]);

    static const gz_ui_chrome_cb_t cb = { cb_step, cb_home, cb_hub_toggle, cb_hub_pick, cb_gesture, cb_settings, cb_alert_log };
    gz_ui_chrome_build(k_name, k_icon, S_COUNT, S_SIGNALS, &cb);

    /* Refresh each screen with the sample data, then snapshot it. */
    for (int i = 0; i < S_COUNT; ++i) {
        if (i == S_SIGNALS)      gz_ui_list_refresh(now);
        else if (i == S_HUNT)    gz_ui_hunt_refresh(now);
        else if (i == S_LAB)     gz_ui_lab_refresh(now);
#if GZ_BOARD_HAS_RTC
        else if (i == S_WATCH) { gz_ui_watch_show(now); gz_ui_watch_refresh(now); }
#endif
        else if (i == S_STATUS)  fill_status_sample();

        lv_screen_load(scr[i]);
        gz_ui_chrome_update(i, 2, GZ_CHROME_LINK_FRESH);
        lv_tick_inc(100);
        lv_refr_now(disp);

        char path[512];
        snprintf(path, sizeof path, "%s/%s-%s.ppm", outdir, BOARD_NAME, k_file[i]);
        write_ppm(path);
        printf("wrote %s (%dx%d, screen=%s)\n", path, G_W, G_H, k_name[i]);
    }

    /* Priority alert overlay, raised from the sample radar rows. */
    {
        gz_ui_alert_build();
        lv_screen_load(scr[S_SIGNALS]);
        gz_ui_alert_tick(0xFFFF, false, now);
        gz_ui_chrome_set_visible(false);       /* gz_ui.cpp hides it under the alert */
        lv_tick_inc(100);
        lv_refr_now(disp);
        char path[512];
        snprintf(path, sizeof path, "%s/%s-alert.ppm", outdir, BOARD_NAME);
        write_ppm(path);
        printf("wrote %s (%dx%d, alert shown=%d)\n", path, G_W, G_H, (int)gz_ui_alert_active());
        (void)gz_ui_alert_tap();               /* no input device: plain dismiss */
        gz_ui_chrome_set_visible(true);
    }

    /* Hub with the Settings gear tile, over the home screen. */
    {
        lv_screen_load(scr[S_SIGNALS]);
        gz_ui_chrome_update(S_SIGNALS, 2, GZ_CHROME_LINK_FRESH);
        gz_ui_chrome_hub_show(true);
        lv_tick_inc(100);
        lv_refr_now(disp);
        char path[512];
        snprintf(path, sizeof path, "%s/%s-hub.ppm", outdir, BOARD_NAME);
        write_ppm(path);
        printf("wrote %s (%dx%d, hub)\n", path, G_W, G_H);
        gz_ui_chrome_hub_show(false);
    }

    /* Settings page, as the gear tile opens it (chrome hidden, full page). */
    {
        lv_obj_t *set = lv_obj_create(NULL);
        gz_face_customiser_build(set);
        gz_face_customiser_show();
        gz_ui_chrome_set_visible(false);
        lv_screen_load(set);
        lv_tick_inc(100);
        lv_refr_now(disp);
        char path[512];
        snprintf(path, sizeof path, "%s/%s-settings.ppm", outdir, BOARD_NAME);
        write_ppm(path);
        printf("wrote %s (%dx%d, settings)\n", path, G_W, G_H);
        gz_ui_chrome_set_visible(true);
    }

    /* Alert log page, as the hub's Log tile opens it (chrome hidden). */
    {
        /* The real alert ring (gz_ui_alert.cpp) holds the event the alert
         * frame above raised, so this is the page with one entry. */
        lv_obj_t *log = lv_obj_create(NULL);
        gz_ui_history_build(log);
        gz_ui_history_refresh(now + 600000u);
        gz_ui_chrome_set_visible(false);
        lv_screen_load(log);
        lv_tick_inc(100);
        lv_refr_now(disp);
        char path[512];
        snprintf(path, sizeof path, "%s/%s-log.ppm", outdir, BOARD_NAME);
        write_ppm(path);
        printf("wrote %s (%dx%d, alert log)\n", path, G_W, G_H);
        gz_ui_chrome_set_visible(true);
    }

    /* First-run gesture help card, over the home screen as at first boot. */
    static const gz_ui_help_cb_t hcb = { cb_home, cb_home };
    gz_ui_help_build(GZ_BOARD_HAS_RTC != 0, &hcb);
    gz_ui_list_refresh(now);
    lv_screen_load(scr[S_SIGNALS]);
    gz_ui_chrome_update(S_SIGNALS, 2, GZ_CHROME_LINK_FRESH);
    gz_ui_help_show(true);
    lv_tick_inc(100);
    lv_refr_now(disp);
    {
        char path[512];
        snprintf(path, sizeof path, "%s/%s-help.ppm", outdir, BOARD_NAME);
        write_ppm(path);
        printf("wrote %s (%dx%d, help card, shown=%d)\n", path, G_W, G_H,
               (int)gz_ui_help_active());
    }
    return 0;
}
