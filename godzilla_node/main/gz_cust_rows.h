/*
 * gz_cust_rows.h — which rows the Settings (customiser) main page shows on
 * this board. PURE; native-tested in test_godzilla_cust_rows.
 *
 * The customiser was built for a face dispatcher that never landed: the watch
 * screen is always the Classic face, which reads the case finish and nothing
 * else, and "always-on" only dims the alert overlay. Offering rows that change
 * nothing visible would be dishonest, so the page shows only settings with a
 * live consumer:
 *   - Alerts  (every board) — the per-family alert mask the overlay reads;
 *   - Finish  (watch boards: RTC) — the Classic case metal;
 *   - Done    — leaves Settings (it lives outside the swipe ring).
 * With face_rows (GZ_CUST_FACE_ROWS, for when a face dispatcher exists) the
 * full original set comes back, Finish still only where there is a watch.
 *
 * Pure: stdint/stdbool only; compiles as C and C++.
 */
#pragma once

#include <stdint.h>
#include <stdbool.h>

/* Every main-page row the customiser knows. Order is the full-page order. */
enum {
    GZ_CUST_ROW_FACE = 0,
    GZ_CUST_ROW_ACCENT,
    GZ_CUST_ROW_FINISH,
    GZ_CUST_ROW_BG,
    GZ_CUST_ROW_AON,
    GZ_CUST_ROW_ALERTS,
    GZ_CUST_ROW_SLOT0,
    GZ_CUST_ROW_SLOT1,
    GZ_CUST_ROW_SLOT2,
    GZ_CUST_ROW_SLOT3,
    GZ_CUST_ROW_DONE,
    GZ_CUST_ROW_COUNT
};

/* Fill out[] (room for GZ_CUST_ROW_COUNT) with the row ids to show, in order;
 * returns how many. Done is always last. */
static inline int gz_cust_main_rows(bool has_watch, bool face_rows, uint8_t *out)
{
    int n = 0;
    if (!out) return 0;
    if (face_rows) {
        out[n++] = GZ_CUST_ROW_FACE;
        out[n++] = GZ_CUST_ROW_ACCENT;
        if (has_watch) out[n++] = GZ_CUST_ROW_FINISH;
        out[n++] = GZ_CUST_ROW_BG;
        out[n++] = GZ_CUST_ROW_AON;
        out[n++] = GZ_CUST_ROW_ALERTS;
        out[n++] = GZ_CUST_ROW_SLOT0;
        out[n++] = GZ_CUST_ROW_SLOT1;
        out[n++] = GZ_CUST_ROW_SLOT2;
        out[n++] = GZ_CUST_ROW_SLOT3;
    } else {
        out[n++] = GZ_CUST_ROW_ALERTS;
        if (has_watch) out[n++] = GZ_CUST_ROW_FINISH;
    }
    out[n++] = GZ_CUST_ROW_DONE;
    return n;
}

/* Index of row id `row` in the shown list, or -1 if it isn't shown. */
static inline int gz_cust_row_index(const uint8_t *rows, int n, int row)
{
    for (int i = 0; i < n; ++i)
        if (rows[i] == row) return i;
    return -1;
}

/* Cap a computed row height so a short page (three rows) keeps list-like rows
 * instead of stretching each to a third of the panel. */
static inline int gz_cust_cap_row_h(int row_h, int cap)
{
    return (cap > 0 && row_h > cap) ? cap : row_h;
}
