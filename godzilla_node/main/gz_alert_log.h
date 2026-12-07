/*
 * gz_alert_log.h — on-device alert history (PUIE evaluation 2026-12-07, #11). PURE.
 *
 * A bounded RAM ring of the last GZ_ALERT_LOG_MAX priority-alert events, so a
 * user can review what raised the overlay without the SD card or Recon. One
 * event per raise: the device, its family, when it was raised, how long it had
 * been with you at that moment, and the peak RSSI seen while its overlay was
 * up. Nothing persists across a reboot (RAM only, by design: no flash wear).
 *
 * Owner: the alert overlay (gz_ui_alert.cpp) on the UI task writes it — one
 * gz_alert_log_raise() per raise and gz_alert_log_update() on each refresh of
 * the open overlay — and UI-task screens read it through
 * gz_ui_alert_history(). Writer and readers share one task, so no lock.
 *
 * Times are millis(). For a wall-clock label call gz_clock_now(ev.raised_ms,
 * &dt): it maps any millis value through the published clock base.
 *
 * Pure: stdint/string only; compiles as C and C++. Native-tested in
 * test/test_godzilla_alert_log. Passive: bookkeeping only.
 */
#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <string.h>

#include "gz_radar.h"   /* gz_radar_row_t, gz_radar_with_you_ms */

#define GZ_ALERT_LOG_MAX 20   /* events kept (20 x 24 B = 480 B) */

typedef struct {
    uint8_t  addr[6];
    uint8_t  kind;          /* GZ_RADAR_WIFI / GZ_RADAR_BLE             */
    uint8_t  family;        /* POSEI_DET_FAM_* at the raise             */
    int8_t   peak_rssi;     /* strongest dBm while the overlay was up   */
    uint8_t  aux;           /* Wi-Fi: channel · BLE: addr_type          */
    uint16_t hits;          /* the row's hit count at the raise         */
    uint32_t raised_ms;     /* millis() when the overlay was raised     */
    uint32_t last_ms;       /* millis() of the last refresh while open  */
    uint32_t with_you_ms;   /* gz_radar_with_you_ms() at the raise      */
} gz_alert_event_t;

typedef struct {
    gz_alert_event_t ev[GZ_ALERT_LOG_MAX];
    uint8_t  head;          /* next slot to write                       */
    uint8_t  n;             /* events held, <= GZ_ALERT_LOG_MAX         */
    uint32_t total;         /* raises since boot (saturating), incl. evicted */
} gz_alert_log_t;

static inline void gz_alert_log_clear(gz_alert_log_t *l)
{
    memset(l, 0, sizeof *l);
}

/* Events held (0..GZ_ALERT_LOG_MAX). */
static inline int gz_alert_log_count(const gz_alert_log_t *l) { return l->n; }

/* Record one raise of the overlay for row r. When full, the oldest event is
 * replaced. */
static inline void gz_alert_log_raise(gz_alert_log_t *l, const gz_radar_row_t *r,
                                      uint32_t now_ms)
{
    gz_alert_event_t *e = &l->ev[l->head];
    memcpy(e->addr, r->addr, 6);
    e->kind        = r->kind;
    e->family      = r->family;
    e->peak_rssi   = r->rssi;
    e->aux         = r->aux;
    e->hits        = r->hits;
    e->raised_ms   = now_ms;
    e->last_ms     = now_ms;
    e->with_you_ms = gz_radar_with_you_ms(r, now_ms);
    l->head = (uint8_t)((l->head + 1u) % GZ_ALERT_LOG_MAX);
    if (l->n < GZ_ALERT_LOG_MAX) l->n++;
    if (l->total < 0xFFFFFFFFu) l->total++;
}

/* i-th event, 0 = newest. NULL if i is out of range. */
static inline const gz_alert_event_t *gz_alert_log_at(const gz_alert_log_t *l, int i)
{
    if (i < 0 || i >= l->n) return (const gz_alert_event_t *)0;
    int slot = ((int)l->head - 1 - i + 2 * GZ_ALERT_LOG_MAX) % GZ_ALERT_LOG_MAX;
    return &l->ev[slot];
}

/* The open overlay refreshed with a new reading for its device: fold it into
 * the NEWEST event if that event is this device (peak RSSI, last_ms). Returns
 * false, and changes nothing, if the newest event is another device. */
static inline bool gz_alert_log_update(gz_alert_log_t *l, uint8_t kind,
                                       const uint8_t addr[6], int8_t rssi,
                                       uint32_t now_ms)
{
    if (l->n == 0) return false;
    gz_alert_event_t *e =
        &l->ev[((int)l->head - 1 + GZ_ALERT_LOG_MAX) % GZ_ALERT_LOG_MAX];
    if (e->kind != kind || memcmp(e->addr, addr, 6) != 0) return false;
    if (rssi > e->peak_rssi) e->peak_rssi = rssi;
    e->last_ms = now_ms;
    return true;
}

/* Copy up to `max` events, newest first; returns the count. */
static inline int gz_alert_log_copy(const gz_alert_log_t *l, gz_alert_event_t *out, int max)
{
    int n = l->n < max ? l->n : max;
    for (int i = 0; i < n; ++i) out[i] = *gz_alert_log_at(l, i);
    return n;
}
