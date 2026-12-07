/*
 * gz_recon_line.h — the one-line Recon status text, shared by every screen
 * that shows it (Status, and the legacy radar dial behind GZ_UI_RADAR_LEGACY).
 *
 *   session running              "REC 12"           / "REC 12 (3 lost)"
 *   start failed, no card        "no SD card"       (for GZ_RECON_NOTE_MS)
 *   card stopped taking writes   "SD error"         (for GZ_RECON_NOTE_MS)
 *   session just stopped         "saved 12 rows"    (for GZ_RECON_NOTE_MS)
 *   otherwise                    `idle` (the caller's choice: "" or "off")
 *
 * The notes fade back to `idle` after GZ_RECON_NOTE_MS so a stale failure
 * doesn't sit on screen. Wording is the radar's original, unchanged.
 *
 * Pure: no Arduino / LVGL; host-tested by test/test_godzilla_recon_line.
 */
#pragma once

#include <stdint.h>
#include <stdio.h>

#include "gz_recon_task.h"   /* gz_recon_state_t / gz_recon_status_t (types only) */
#include "gz_fmt.h"          /* gz_plural */

#define GZ_RECON_NOTE_MS 4000u   /* how long a failed-start / saved note stays */

static inline void gz_recon_line(char *buf, size_t n, const gz_recon_status_t *rs,
                                 uint32_t now_ms, const char *idle)
{
    if (!buf || n == 0) return;
    const bool fresh = (uint32_t)(now_ms - rs->state_ms) < GZ_RECON_NOTE_MS;
    if (rs->state == GZ_RECON_REC) {
        if (rs->dropped) snprintf(buf, n, "REC %lu (%lu lost)",
                                  (unsigned long)rs->rows, (unsigned long)rs->dropped);
        else             snprintf(buf, n, "REC %lu", (unsigned long)rs->rows);
    } else if (rs->state == GZ_RECON_NO_CARD && fresh) {
        snprintf(buf, n, "no SD card");
    } else if (rs->state == GZ_RECON_ERROR && fresh) {
        snprintf(buf, n, "SD error");
    } else if (rs->state == GZ_RECON_IDLE && fresh && rs->rows > 0) {
        snprintf(buf, n, "saved %lu %s", (unsigned long)rs->rows,
                 gz_plural(rs->rows, "row", "rows"));
    } else {
        snprintf(buf, n, "%s", idle ? idle : "");
    }
}
