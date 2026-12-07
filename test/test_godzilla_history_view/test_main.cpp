/* Native Unity test for gz_history_view.h (with-you text + Alert log rows).
 *
 *   1. gz_dur_short at every unit boundary;
 *   2. with-you on Signals: trackers only, from one minute, 0 once not live,
 *      and a 60 s absence starts the count again (PSPE #220 semantics);
 *   3. the time label: wall clock when known, else the age;
 *   4. the detail line with and without the with-you part. */
#include <unity.h>
#include <string.h>
#include "../../godzilla_node/main/gz_history_view.h"

void setUp(void) {}
void tearDown(void) {}

static void test_dur_short(void)
{
    char b[16];
    gz_dur_short(0, b, sizeof b);              TEST_ASSERT_EQUAL_STRING("0s", b);
    gz_dur_short(59999, b, sizeof b);          TEST_ASSERT_EQUAL_STRING("59s", b);
    gz_dur_short(60000, b, sizeof b);          TEST_ASSERT_EQUAL_STRING("1m", b);
    gz_dur_short(3599999, b, sizeof b);        TEST_ASSERT_EQUAL_STRING("59m", b);
    gz_dur_short(3600000, b, sizeof b);        TEST_ASSERT_EQUAL_STRING("1h00m", b);
    gz_dur_short(3900000, b, sizeof b);        TEST_ASSERT_EQUAL_STRING("1h05m", b);
    gz_dur_short(24u * 3600000u, b, sizeof b); TEST_ASSERT_EQUAL_STRING("24h", b);
}

static gz_radar_row_t row(uint8_t fam)
{
    gz_radar_row_t r;
    memset(&r, 0, sizeof r);
    r.kind = GZ_RADAR_BLE; r.family = fam; r.rssi = -60;
    return r;
}

static void test_with_you_rules(void)
{
    gz_radar_table_t t;
    memset(&t, 0, sizeof t);
    const uint8_t a[6] = { 1, 2, 3, 4, 5, 6 };
    /* A tracker seen continuously from t=1000. */
    gz_radar_note(&t, GZ_RADAR_BLE, a, 1, -60, POSEI_DET_FAM_AIRTAG, 1000);
    gz_radar_note(&t, GZ_RADAR_BLE, a, 1, -60, POSEI_DET_FAM_AIRTAG, 50000);
    const gz_radar_row_t *r = &t.e[0];
    TEST_ASSERT_EQUAL_UINT32(0, gz_list_with_you_ms(r, 50000));          /* 49 s: too soon */
    gz_radar_note(&t, GZ_RADAR_BLE, a, 1, -60, POSEI_DET_FAM_AIRTAG, 100000);
    TEST_ASSERT_EQUAL_UINT32(99000, gz_list_with_you_ms(r, 100000));     /* shown */
    /* Gone a full TTL: not live, so nothing. */
    TEST_ASSERT_EQUAL_UINT32(0, gz_list_with_you_ms(r, 100000 + GZ_RADAR_TTL_MS));
    /* Back after the absence: a new stay, too short to show. */
    gz_radar_note(&t, GZ_RADAR_BLE, a, 1, -60, POSEI_DET_FAM_AIRTAG, 100000 + GZ_RADAR_TTL_MS);
    TEST_ASSERT_EQUAL_UINT32(0, gz_list_with_you_ms(r, 100000 + GZ_RADAR_TTL_MS + 1000));

    /* Not a tracker: never shown, however long. */
    gz_radar_row_t ap = row(POSEI_DET_FAM_WIFI_AP);
    ap.first_seen_ms = 0; ap.last_seen_ms = 500000;
    TEST_ASSERT_EQUAL_UINT32(0, gz_list_with_you_ms(&ap, 500000));
}

static void test_when_label(void)
{
    gz_alert_event_t e;
    memset(&e, 0, sizeof e);
    e.raised_ms = 1000;
    char b[16];
    gz_history_when(&e, 999999, true, 9, 5, b, sizeof b);
    TEST_ASSERT_EQUAL_STRING("09:05", b);
    gz_history_when(&e, 1000 + 12 * 60000, false, 0, 0, b, sizeof b);
    TEST_ASSERT_EQUAL_STRING("12m ago", b);
}

static void test_detail_line(void)
{
    gz_alert_event_t e;
    memset(&e, 0, sizeof e);
    e.peak_rssi = -48;
    char b[48];
    e.with_you_ms = 8 * 60000;
    gz_history_detail(&e, "14:32", b, sizeof b);
    TEST_ASSERT_EQUAL_STRING("14:32 | with you 8m | peak -48", b);
    e.with_you_ms = 30000;
    gz_history_detail(&e, "14:32", b, sizeof b);
    TEST_ASSERT_EQUAL_STRING("14:32 | peak -48", b);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_dur_short);
    RUN_TEST(test_with_you_rules);
    RUN_TEST(test_when_label);
    RUN_TEST(test_detail_line);
    return UNITY_END();
}
