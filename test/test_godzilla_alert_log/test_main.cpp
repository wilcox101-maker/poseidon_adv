/* Native Unity test for godzilla_node/main/gz_alert_log.h — the on-device
 * alert history ring (PUIE evaluation 2026-12-07, #11):
 *   1. a raise records the device, family, time, hits and with-you time;
 *   2. updates fold the peak RSSI into the newest event for the same device
 *      only;
 *   3. the ring keeps the last GZ_ALERT_LOG_MAX events, newest first, and
 *      counts every raise since boot.
 * Pure, board-agnostic — one TU, hand-built rows. */
#include <unity.h>
#include <string.h>
#include "../../godzilla_node/main/gz_alert_log.h"

void setUp(void) {}
void tearDown(void) {}

static gz_radar_row_t row(uint8_t id, uint8_t family, int8_t rssi,
                          uint32_t first, uint32_t last)
{
    gz_radar_row_t r;
    memset(&r, 0, sizeof r);
    r.addr[0] = 0x02; r.addr[5] = id;
    r.kind = GZ_RADAR_BLE;
    r.family = family;
    r.rssi = rssi;
    r.hits = 9;
    r.first_seen_ms = first;
    r.last_seen_ms = last;
    return r;
}

static void test_empty(void)
{
    gz_alert_log_t l;
    gz_alert_log_clear(&l);
    TEST_ASSERT_EQUAL_INT(0, gz_alert_log_count(&l));
    TEST_ASSERT_NULL(gz_alert_log_at(&l, 0));
    TEST_ASSERT_FALSE(gz_alert_log_update(&l, GZ_RADAR_BLE, (const uint8_t *)"\2\0\0\0\0\1", -40, 1u));
    gz_alert_event_t out[4];
    TEST_ASSERT_EQUAL_INT(0, gz_alert_log_copy(&l, out, 4));
}

static void test_raise_records_the_event(void)
{
    gz_alert_log_t l;
    gz_alert_log_clear(&l);
    gz_radar_row_t r = row(7, POSEI_DET_FAM_AIRTAG, -71, 10000u, 250000u);
    gz_alert_log_raise(&l, &r, 250000u);

    TEST_ASSERT_EQUAL_INT(1, gz_alert_log_count(&l));
    TEST_ASSERT_EQUAL_UINT32(1u, l.total);
    const gz_alert_event_t *e = gz_alert_log_at(&l, 0);
    TEST_ASSERT_NOT_NULL(e);
    TEST_ASSERT_EQUAL_MEMORY(r.addr, e->addr, 6);
    TEST_ASSERT_EQUAL_INT(GZ_RADAR_BLE, e->kind);
    TEST_ASSERT_EQUAL_INT(POSEI_DET_FAM_AIRTAG, e->family);
    TEST_ASSERT_EQUAL_INT(-71, e->peak_rssi);
    TEST_ASSERT_EQUAL_UINT16(9, e->hits);
    TEST_ASSERT_EQUAL_UINT32(250000u, e->raised_ms);
    TEST_ASSERT_EQUAL_UINT32(250000u, e->last_ms);
    TEST_ASSERT_EQUAL_UINT32(240000u, e->with_you_ms);   /* 4 min with you */
}

static void test_update_keeps_peak_for_same_device_only(void)
{
    gz_alert_log_t l;
    gz_alert_log_clear(&l);
    gz_radar_row_t a = row(1, POSEI_DET_FAM_FLOCK, -80, 0u, 1000u);
    gz_radar_row_t b = row(2, POSEI_DET_FAM_TILE, -60, 0u, 1000u);
    gz_alert_log_raise(&l, &a, 1000u);

    TEST_ASSERT_TRUE(gz_alert_log_update(&l, a.kind, a.addr, -65, 2000u));
    TEST_ASSERT_TRUE(gz_alert_log_update(&l, a.kind, a.addr, -75, 3000u));   /* weaker: peak kept */
    const gz_alert_event_t *e = gz_alert_log_at(&l, 0);
    TEST_ASSERT_EQUAL_INT(-65, e->peak_rssi);
    TEST_ASSERT_EQUAL_UINT32(3000u, e->last_ms);

    /* Another device, or the same MAC on the other radio, is not this event. */
    TEST_ASSERT_FALSE(gz_alert_log_update(&l, b.kind, b.addr, -30, 4000u));
    TEST_ASSERT_FALSE(gz_alert_log_update(&l, GZ_RADAR_WIFI, a.addr, -30, 4000u));
    TEST_ASSERT_EQUAL_INT(-65, e->peak_rssi);

    /* Once b is raised, a's event is history: updates for a no longer apply. */
    gz_alert_log_raise(&l, &b, 5000u);
    TEST_ASSERT_FALSE(gz_alert_log_update(&l, a.kind, a.addr, -20, 6000u));
    TEST_ASSERT_EQUAL_INT(-65, gz_alert_log_at(&l, 1)->peak_rssi);
}

static void test_ring_keeps_last_n_newest_first(void)
{
    gz_alert_log_t l;
    gz_alert_log_clear(&l);
    const int total = GZ_ALERT_LOG_MAX + 7;
    for (int k = 0; k < total; ++k) {
        gz_radar_row_t r = row((uint8_t)(k + 1), POSEI_DET_FAM_RAVEN, -50, 0u, (uint32_t)k * 100u);
        gz_alert_log_raise(&l, &r, (uint32_t)k * 100u);
    }
    TEST_ASSERT_EQUAL_INT(GZ_ALERT_LOG_MAX, gz_alert_log_count(&l));
    TEST_ASSERT_EQUAL_UINT32((uint32_t)total, l.total);
    for (int i = 0; i < GZ_ALERT_LOG_MAX; ++i) {
        const gz_alert_event_t *e = gz_alert_log_at(&l, i);
        TEST_ASSERT_EQUAL_UINT8((uint8_t)(total - i), e->addr[5]);   /* newest first */
    }
    TEST_ASSERT_NULL(gz_alert_log_at(&l, GZ_ALERT_LOG_MAX));
    TEST_ASSERT_NULL(gz_alert_log_at(&l, -1));

    gz_alert_event_t out[GZ_ALERT_LOG_MAX + 4];
    TEST_ASSERT_EQUAL_INT(GZ_ALERT_LOG_MAX, gz_alert_log_copy(&l, out, GZ_ALERT_LOG_MAX + 4));
    TEST_ASSERT_EQUAL_UINT8((uint8_t)total, out[0].addr[5]);
    TEST_ASSERT_EQUAL_UINT8((uint8_t)(total - GZ_ALERT_LOG_MAX + 1), out[GZ_ALERT_LOG_MAX - 1].addr[5]);
    TEST_ASSERT_EQUAL_INT(3, gz_alert_log_copy(&l, out, 3));
    TEST_ASSERT_EQUAL_UINT8((uint8_t)(total - 2), out[2].addr[5]);
}

static void test_stale_row_raises_with_zero_with_you(void)
{
    gz_alert_log_t l;
    gz_alert_log_clear(&l);
    gz_radar_row_t r = row(3, POSEI_DET_FAM_SMARTTAG, -66, 0u, 0u);
    gz_alert_log_raise(&l, &r, GZ_RADAR_TTL_MS);              /* not live any more */
    TEST_ASSERT_EQUAL_UINT32(0u, gz_alert_log_at(&l, 0)->with_you_ms);
}

int main(int, char **)
{
    UNITY_BEGIN();
    RUN_TEST(test_empty);
    RUN_TEST(test_raise_records_the_event);
    RUN_TEST(test_update_keeps_peak_for_same_device_only);
    RUN_TEST(test_ring_keeps_last_n_newest_first);
    RUN_TEST(test_stale_row_raises_with_zero_with_you);
    return UNITY_END();
}
