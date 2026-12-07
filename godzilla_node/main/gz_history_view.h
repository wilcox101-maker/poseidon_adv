/*
 * gz_history_view.h — text for "with you" times and the Alert log page
 * (PUIE evaluation 2026-12-07, items #10 and #11). PURE.
 *
 * Data comes from PSPE #220: gz_radar_with_you_ms() on a radar row (the
 * current continuous stay; a 60 s absence starts a new one) and the RAM alert
 * ring read through gz_ui_alert_history(). This header only words it:
 *   - gz_dur_short: "45s", "8m", "1h05m", "26h" — compact, fits a row;
 *   - gz_list_with_you_ms: the with-you time a Signals row should show, or 0.
 *     Only trackers get it (that is what "it's following me" is about), and
 *     only from one minute, so a tag that just walked past isn't flagged;
 *   - gz_history_when: the event's time label — wall clock "14:32" when the
 *     clock is known, else its age "12m ago";
 *   - gz_history_detail: "14:32 | with you 8m | peak -48".
 *
 * Pure: stdint/stdio only; compiles as C and C++. Native-tested in
 * test_godzilla_history_view.
 */
#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>

#include "gz_alert.h"       /* gz_alert_is_tracker; brings gz_radar.h */
#include "gz_alert_log.h"   /* gz_alert_event_t */

#define GZ_WITH_YOU_SHOW_MS 60000u   /* below this a tracker shows no with-you time */

/* Compact duration: <60 s "Ns", <60 m "Nm", <24 h "NhMMm", else "Nh". */
static inline void gz_dur_short(uint32_t ms, char *out, size_t n)
{
    uint32_t s = ms / 1000u;
    if (s < 60u)              snprintf(out, n, "%lus", (unsigned long)s);
    else if (s < 3600u)       snprintf(out, n, "%lum", (unsigned long)(s / 60u));
    else if (s < 24u * 3600u) snprintf(out, n, "%luh%02lum", (unsigned long)(s / 3600u),
                                       (unsigned long)((s / 60u) % 60u));
    else                      snprintf(out, n, "%luh", (unsigned long)(s / 3600u));
}

/* The with-you time to show on a Signals row: the current stay for a tracker
 * that has been here at least GZ_WITH_YOU_SHOW_MS, else 0 (show nothing). */
static inline uint32_t gz_list_with_you_ms(const gz_radar_row_t *r, uint32_t now_ms)
{
    if (!gz_alert_is_tracker(r->family)) return 0u;
    uint32_t w = gz_radar_with_you_ms(r, now_ms);
    return w >= GZ_WITH_YOU_SHOW_MS ? w : 0u;
}

/* Time label for an event: "HH:MM" when the wall clock is known (clock_ok and
 * hh/mm from gz_clock_now(ev.raised_ms)), else its age "Nm ago". */
static inline void gz_history_when(const gz_alert_event_t *e, uint32_t now_ms,
                                   bool clock_ok, int hh, int mm, char *out, size_t n)
{
    if (clock_ok) { snprintf(out, n, "%02d:%02d", hh, mm); return; }
    char d[12];
    gz_dur_short((uint32_t)(now_ms - e->raised_ms), d, sizeof d);
    snprintf(out, n, "%s ago", d);
}

/* Second line of a log row: "<when> | with you <dur> | peak <dBm>". The
 * with-you part is left out when it was under a minute at the raise. */
static inline void gz_history_detail(const gz_alert_event_t *e, const char *when,
                                     char *out, size_t n)
{
    if (e->with_you_ms >= GZ_WITH_YOU_SHOW_MS) {
        char d[12];
        gz_dur_short(e->with_you_ms, d, sizeof d);
        snprintf(out, n, "%s | with you %s | peak %d", when, d, (int)e->peak_rssi);
    } else {
        snprintf(out, n, "%s | peak %d", when, (int)e->peak_rssi);
    }
}
