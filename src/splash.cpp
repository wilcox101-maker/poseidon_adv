/*
 * splash.cpp — Poseidon ADV boot splash. The "Sonar sweep" reveal (style 5B,
 * Dale's pick 2026-12-04); art + motion spec by BRAND, drawing code in
 * splash_art.h (shared with tools/render_splash for host previews).
 *
 * Rendered into an off-screen M5Canvas (PSRAM) and pushed per frame so it never
 * flickers; two 1.2 s sweep turns (2.4 s), skippable on any key, and gated on
 * ui_motion_enabled(). Falls back to a single settled frame drawn straight to
 * the panel if the off-screen canvas can't be allocated.
 */
#include "app.h"
#include "ui.h"
#include "input.h"
#include "sfx.h"
#include "version.h"
#include "splash_art.h"
#include <M5Cardputer.h>

using namespace splash_art;

void ui_splash(void)
{
    const uint32_t boot_started = millis();
    auto &disp = M5Cardputer.Display;
    disp.setTextWrap(false, false);
    const char *ver = poseidon_version();

    /* Off-screen canvas in PSRAM: the sweep redraws the whole frame, so an
     * off-screen buffer keeps it tear-free. ~64 KB at 16bpp — PSRAM so it does
     * not compete for the scarce internal DMA RAM at boot. */
    M5Canvas cv(&disp);
    cv.setPsram(true);
    cv.setColorDepth(16);
    const bool have_cv = (cv.createSprite(W, H) != nullptr);

    sfx_boot();  // the SFX queue plays asynchronously

    if (!ui_motion_enabled() || !have_cv) {
        /* No animation: one settled frame (sweep at 12 o'clock, wordmark done). */
        if (have_cv) { splash_draw_frame(cv, FRAMES - 1, ver); cv.pushSprite(0, 0); }
        else         { splash_draw_frame(disp, FRAMES - 1, ver); }
    } else {
        const uint32_t start = millis();
        bool skipped = false;
        for (int i = 0; i < FRAMES && !skipped; ++i) {
            splash_draw_frame(cv, i, ver);
            cv.pushSprite(0, 0);
            const uint32_t target = start + (uint32_t)(i + 1) * 50u;  /* 50 ms/frame */
            while ((int32_t)(millis() - target) < 0) {
                if (input_poll() != PK_NONE) { skipped = true; break; }
                delay(2);
            }
        }
        if (skipped) { splash_draw_frame(cv, FRAMES - 1, ver); cv.pushSprite(0, 0); }
    }

    if (have_cv) cv.deleteSprite();
    disp.setTextSize(1);
    ui_status_invalidate();
    Serial.println("[SPLASH_EXIT]");
    Serial.printf("[UI_BOOT] reveal=%lums canvas=%d\n",
                  (unsigned long)(millis() - boot_started), (int)have_cv);
}
