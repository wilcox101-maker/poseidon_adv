/*
 * elrs_activity — pure classifier for passive ExpressLRS / TBS Crossfire
 * control-link ACTIVITY detection (not decode: the link is frequency-hopping
 * and its LoRa params/hop sequence are per-UID, so a sniffer can only see
 * "a regular control-link cadence is present", its rate, and strength).
 * Design: docs/proposals/2026-12-04-elrs-crossfire-sniffer.md.
 *
 * Input: timestamps (ms) of packets/preambles the SX1262 detected on a
 * channel. Output: whether the cadence matches a known control-link rate,
 * the estimate, and the nearest known rate.
 *
 * Known rates: ExpressLRS 900 MHz 25..200 Hz (200 is the 900 MHz maximum);
 * TBS Crossfire ~50/150 Hz. Sources: github.com/ExpressLRS/ExpressLRS,
 * github.com/CCNUI/ExpressLRS.
 *
 * Pure: stdint/stdbool only; compiles as C and C++. Native-tested in
 * test/test_elrs_activity. No radio dependency — the SX1262 glue feeds the
 * timestamps (lora_hw changes are a later, on-hardware increment).
 */
#pragma once

#include <stdint.h>
#include <stdbool.h>

/* ELRS 900 MHz packet rates; Crossfire's 50/150 are a subset. */
static const int ELRS_KNOWN_RATES[] = { 25, 50, 100, 150, 200 };
static const int ELRS_KNOWN_RATES_N =
    (int)(sizeof(ELRS_KNOWN_RATES) / sizeof(ELRS_KNOWN_RATES[0]));

#define ELRS_MIN_EVENTS      6     /* need a few events to judge cadence   */
#define ELRS_HZ_MIN          20    /* below this it isn't a control link   */
#define ELRS_HZ_MAX          220   /* ELRS 900 max 200 Hz + margin         */
#define ELRS_RATE_TOL_PCT    15    /* map to a known rate within +/-15%    */
#define ELRS_JITTER_TOL_PCT  25    /* an interval is "regular" within this */
#define ELRS_REGULAR_FRAC    70    /* >= this % of intervals regular        */
#define ELRS_MAX_IV          128   /* bound on intervals processed          */

typedef struct {
    bool link_active;   /* regular cadence inside the control-link window */
    int  est_hz;        /* estimated packet rate (0 if undeterminable)    */
    int  mapped_hz;     /* nearest known rate (0 if none within tol)      */
    bool regular;       /* cadence is regular (low jitter)                */
} elrs_result_t;

static inline uint32_t elrs_median_u32(const uint32_t *v, int n)
{
    if (n <= 0) return 0;
    uint32_t a[ELRS_MAX_IV];
    int k = n > ELRS_MAX_IV ? ELRS_MAX_IV : n;
    for (int i = 0; i < k; i++) a[i] = v[i];
    for (int i = 1; i < k; i++) {                 /* insertion sort */
        uint32_t x = a[i];
        int j = i - 1;
        while (j >= 0 && a[j] > x) { a[j + 1] = a[j]; j--; }
        a[j + 1] = x;
    }
    return a[k / 2];
}

/* Classify a window of received-event timestamps (ascending ms). */
static inline elrs_result_t elrs_classify(const uint32_t *ts_ms, int n)
{
    elrs_result_t r = { false, 0, 0, false };
    if (!ts_ms || n < ELRS_MIN_EVENTS) return r;

    uint32_t iv[ELRS_MAX_IV];
    int m = 0;
    for (int i = 1; i < n && m < ELRS_MAX_IV; i++) {
        if (ts_ms[i] <= ts_ms[i - 1]) continue;   /* skip dupes / out-of-order */
        iv[m++] = ts_ms[i] - ts_ms[i - 1];
    }
    if (m < ELRS_MIN_EVENTS - 1) return r;

    uint32_t med = elrs_median_u32(iv, m);
    if (med == 0) return r;

    uint32_t tol = med * ELRS_JITTER_TOL_PCT / 100;
    if (tol == 0) tol = 1;
    int reg = 0;
    for (int i = 0; i < m; i++) {
        uint32_t d = iv[i] > med ? iv[i] - med : med - iv[i];
        if (d <= tol) reg++;
    }
    r.regular = (reg * 100 / m) >= ELRS_REGULAR_FRAC;

    r.est_hz = (int)((1000u + med / 2) / med);    /* round(1000 / med_ms) */

    for (int i = 0; i < ELRS_KNOWN_RATES_N; i++) {
        int kr = ELRS_KNOWN_RATES[i];
        int d = r.est_hz > kr ? r.est_hz - kr : kr - r.est_hz;
        if (d * 100 <= kr * ELRS_RATE_TOL_PCT) { r.mapped_hz = kr; break; }
    }

    r.link_active = r.regular &&
                    r.est_hz >= ELRS_HZ_MIN && r.est_hz <= ELRS_HZ_MAX &&
                    r.mapped_hz != 0;
    return r;
}
