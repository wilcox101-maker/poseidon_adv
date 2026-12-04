/*
 * stubs.cpp — only the About screen now. Everything else is implemented.
 */
#include "app.h"
#include "../theme.h"
#include "ui.h"
#include "input.h"
#include "../version.h"

void feat_about(void)
{
    ui_clear_body();
    auto &d = M5Cardputer.Display;
    d.setTextColor(T_ACCENT, T_BG);
    d.setCursor(4, BODY_Y + 2);
    d.print("POSEIDON");
    d.drawFastHLine(4, BODY_Y + 12, 90, T_ACCENT);
    d.setTextColor(T_FG, T_BG);
    d.setCursor(4, BODY_Y + 22); d.printf("v%s  built %s", poseidon_version(), poseidon_build_date());
    d.setCursor(4, BODY_Y + 34); d.print("keyboard-first RF lab");
    d.setCursor(4, BODY_Y + 44); d.print("3 nodes: S3 / C5 / GODZILLA");
    d.drawFastHLine(4, BODY_Y + 54, SCR_W - 8, T_DIM);
    d.setTextColor(T_ACCENT, T_BG);
    d.setCursor(4, BODY_Y + 60); d.print("github.com/wilcox101-maker");
    d.setTextColor(T_DIM, T_BG);
    d.setCursor(4, BODY_Y + 70); d.print("fork of Evil0ctopus/poseidon_adv");
    d.setTextColor(T_ACCENT, T_BG);
    d.setCursor(4, BODY_Y + 84); d.print("commander of the deep");
    ui_draw_footer("`=back");
    while (true) {
        uint16_t k = input_poll();
        if (k == PK_NONE) { delay(20); continue; }
        if (k == PK_ESC) break;
    }
}
