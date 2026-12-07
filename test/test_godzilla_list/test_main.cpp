/* Native Unity test for godzilla_node/main/gz_list.h — the home list's pure
 * logic (list-view redesign): filter predicate, strength / alerts sort, pin,
 * strength bar and row formatting. Model (gz_radar.h) is unchanged. */
#include <unity.h>
#include <string.h>
#include "../../godzilla_node/main/gz_list.h"

void setUp(void) {}
void tearDown(void) {}

static gz_radar_row_t mk(uint8_t kind, uint8_t last, int8_t rssi, uint8_t fam, uint32_t seen)
{
    gz_radar_row_t r;
    memset(&r, 0, sizeof r);
    r.kind = kind; r.rssi = rssi; r.family = fam; r.last_seen_ms = seen; r.aux = 6;
    for (int i = 0; i < 6; ++i) r.addr[i] = (uint8_t)(0x10 * i + last);
    return r;
}

static const uint8_t NOPIN[6] = { 0 };

static void test_filter_pass_and_count(void)
{
    gz_radar_row_t rows[4] = {
        mk(GZ_RADAR_WIFI, 1, -50, POSEI_DET_FAM_WIFI_AP,  1000),
        mk(GZ_RADAR_WIFI, 2, -60, POSEI_DET_FAM_WIFI_STA, 1000),
        mk(GZ_RADAR_BLE,  3, -40, POSEI_DET_FAM_AIRTAG,   1000),
        mk(GZ_RADAR_BLE,  4, -70, POSEI_DET_FAM_FLOCK,    1000),
    };
    uint32_t now = 1000;
    TEST_ASSERT_EQUAL_INT(4, gz_list_count(rows, 4, now, GZ_LF_ALL));
    TEST_ASSERT_EQUAL_INT(2, gz_list_count(rows, 4, now, GZ_LF_BLE));
    TEST_ASSERT_EQUAL_INT(2, gz_list_count(rows, 4, now, GZ_LF_WIFI));
    TEST_ASSERT_EQUAL_INT(1, gz_list_count(rows, 4, now, GZ_LF_AP));
    TEST_ASSERT_EQUAL_INT(2, gz_list_count(rows, 4, now, GZ_LF_ALERTS)); /* AirTag + Flock */
}

static void test_dead_rows_excluded(void)
{
    gz_radar_row_t rows[2] = {
        mk(GZ_RADAR_BLE, 1, -40, POSEI_DET_FAM_AIRTAG, 1000),
        mk(GZ_RADAR_BLE, 2, -30, POSEI_DET_FAM_TILE,   1000),
    };
    uint32_t now = 1000 + GZ_RADAR_TTL_MS + 1;      /* both past TTL */
    uint8_t out[GZ_RADAR_MAX];
    TEST_ASSERT_EQUAL_INT(0, gz_list_build(rows, 2, now, GZ_LF_ALL, 0xFF, NOPIN, out));
}

static void test_sort_strongest_first(void)
{
    gz_radar_row_t rows[3] = {
        mk(GZ_RADAR_BLE, 1, -70, POSEI_DET_FAM_BLE_GENERIC, 1000),
        mk(GZ_RADAR_BLE, 2, -41, POSEI_DET_FAM_BLE_GENERIC, 1000),
        mk(GZ_RADAR_BLE, 3, -55, POSEI_DET_FAM_BLE_GENERIC, 1000),
    };
    uint8_t out[GZ_RADAR_MAX];
    int m = gz_list_build(rows, 3, 1000, GZ_LF_ALL, 0xFF, NOPIN, out);
    TEST_ASSERT_EQUAL_INT(3, m);
    TEST_ASSERT_EQUAL_UINT8(1, out[0]);   /* -41 */
    TEST_ASSERT_EQUAL_UINT8(2, out[1]);   /* -55 */
    TEST_ASSERT_EQUAL_UINT8(0, out[2]);   /* -70 */
}

static void test_alerts_severity_over_strength(void)
{
    /* A strong neutral is excluded; a weak surveillance outranks a strong tracker. */
    gz_radar_row_t rows[3] = {
        mk(GZ_RADAR_WIFI, 1, -35, POSEI_DET_FAM_WIFI_AP, 1000),  /* strong, neutral */
        mk(GZ_RADAR_BLE,  2, -40, POSEI_DET_FAM_AIRTAG,  1000),  /* strong tracker  */
        mk(GZ_RADAR_WIFI, 3, -80, POSEI_DET_FAM_FLOCK,   1000),  /* weak surveil    */
    };
    uint8_t out[GZ_RADAR_MAX];
    int m = gz_list_build(rows, 3, 1000, GZ_LF_ALERTS, 0xFF, NOPIN, out);
    TEST_ASSERT_EQUAL_INT(2, m);          /* neutral AP dropped */
    TEST_ASSERT_EQUAL_UINT8(2, out[0]);   /* Flock (surveil) first, though weaker */
    TEST_ASSERT_EQUAL_UINT8(1, out[1]);   /* AirTag (tracker) */
}

static void test_pin_floats_to_top(void)
{
    gz_radar_row_t rows[3] = {
        mk(GZ_RADAR_BLE, 1, -41, POSEI_DET_FAM_BLE_GENERIC, 1000),
        mk(GZ_RADAR_BLE, 2, -55, POSEI_DET_FAM_BLE_GENERIC, 1000),
        mk(GZ_RADAR_BLE, 3, -70, POSEI_DET_FAM_BLE_GENERIC, 1000),
    };
    uint8_t out[GZ_RADAR_MAX];
    int m = gz_list_build(rows, 3, 1000, GZ_LF_ALL, GZ_RADAR_BLE, rows[2].addr, out);
    TEST_ASSERT_EQUAL_INT(3, m);
    TEST_ASSERT_EQUAL_UINT8(2, out[0]);   /* pinned weakest is first */
    TEST_ASSERT_EQUAL_UINT8(0, out[1]);   /* then by strength */
    TEST_ASSERT_EQUAL_UINT8(1, out[2]);
}

static void test_equal_rssi_stable(void)
{
    /* Equal strength: ordered by address, so rows don't swap between refreshes. */
    gz_radar_row_t rows[3] = {
        mk(GZ_RADAR_BLE, 9, -50, POSEI_DET_FAM_BLE_GENERIC, 1000),
        mk(GZ_RADAR_BLE, 1, -50, POSEI_DET_FAM_BLE_GENERIC, 1000),
        mk(GZ_RADAR_BLE, 5, -50, POSEI_DET_FAM_BLE_GENERIC, 1000),
    };
    uint8_t out[GZ_RADAR_MAX];
    int m = gz_list_build(rows, 3, 1000, GZ_LF_ALL, 0xFF, NOPIN, out);
    TEST_ASSERT_EQUAL_INT(3, m);
    for (int i = 1; i < m; ++i)
        TEST_ASSERT_TRUE(memcmp(rows[out[i-1]].addr, rows[out[i]].addr, 6) < 0);
}

static void test_bar_scale(void)
{
    const int cells = 12;
    TEST_ASSERT_EQUAL_INT(cells, gz_list_bar(GZ_RADAR_RSSI_STRONG, cells));   /* -35 full */
    TEST_ASSERT_EQUAL_INT(cells, gz_list_bar(-20, cells));                    /* clamped  */
    TEST_ASSERT_EQUAL_INT(0, gz_list_bar(GZ_RADAR_RSSI_WEAK, cells));         /* -95 empty */
    TEST_ASSERT_EQUAL_INT(0, gz_list_bar(-120, cells));                       /* clamped  */
    TEST_ASSERT_EQUAL_INT(6, gz_list_bar(-65, cells));                        /* midpoint */
}

static void test_formatting(void)
{
    char b[24];
    gz_radar_row_t ap  = mk(GZ_RADAR_WIFI, 1, -50, POSEI_DET_FAM_WIFI_AP, 1000);
    gz_radar_row_t unk = mk(GZ_RADAR_BLE,  7, -50, POSEI_DET_FAM_UNKNOWN, 1000);
    gz_list_title(&ap, b, sizeof b);  TEST_ASSERT_EQUAL_STRING("Wi-Fi AP", b);
    gz_list_title(&unk, b, sizeof b); TEST_ASSERT_EQUAL_STRING("47:57", b);   /* addr[4]=0x47, addr[5]=0x57 */
    gz_list_subtitle(&ap, b, sizeof b);  TEST_ASSERT_EQUAL_STRING("Wi-Fi  ch 6", b);
    unk.aux = 1; gz_list_subtitle(&unk, b, sizeof b); TEST_ASSERT_EQUAL_STRING("BLE  random", b);
    gz_list_age(0, b, sizeof b);     TEST_ASSERT_EQUAL_STRING("now", b);
    gz_list_age(5000, b, sizeof b);  TEST_ASSERT_EQUAL_STRING("5s", b);
    gz_list_age(125000, b, sizeof b);TEST_ASSERT_EQUAL_STRING("2m", b);
    TEST_ASSERT_EQUAL_UINT32(0xFF4D5Au, gz_list_accent(POSEI_DET_FAM_FLOCK));
    TEST_ASSERT_EQUAL_UINT32(0xFFB020u, gz_list_accent(POSEI_DET_FAM_AIRTAG));
    TEST_ASSERT_EQUAL_UINT32(0u, gz_list_accent(POSEI_DET_FAM_WIFI_AP));
}

/* Compact chip labels (the 240 px chip row): full names unchanged, Wi-Fi
 * shortened, Alerts replaced by the caller's glyph ("!" when none). */
static void test_filter_label_compact(void)
{
    for (int f = 0; f < GZ_LF_COUNT; ++f)
        TEST_ASSERT_EQUAL_STRING(gz_list_filter_name(f), gz_list_filter_label(f, false, "^"));
    TEST_ASSERT_EQUAL_STRING("All",  gz_list_filter_label(GZ_LF_ALL,    true, "^"));
    TEST_ASSERT_EQUAL_STRING("BLE",  gz_list_filter_label(GZ_LF_BLE,    true, "^"));
    TEST_ASSERT_EQUAL_STRING("WiFi", gz_list_filter_label(GZ_LF_WIFI,   true, "^"));
    TEST_ASSERT_EQUAL_STRING("AP",   gz_list_filter_label(GZ_LF_AP,     true, "^"));
    TEST_ASSERT_EQUAL_STRING("^",    gz_list_filter_label(GZ_LF_ALERTS, true, "^"));
    TEST_ASSERT_EQUAL_STRING("!",    gz_list_filter_label(GZ_LF_ALERTS, true, nullptr));
    for (int f = 0; f < GZ_LF_COUNT; ++f)   /* compact is never longer */
        TEST_ASSERT_TRUE(strlen(gz_list_filter_label(f, true, "!")) <=
                         strlen(gz_list_filter_name(f)));
}

int main(int argc, char **argv)
{
    (void)argc; (void)argv;
    UNITY_BEGIN();
    RUN_TEST(test_filter_pass_and_count);
    RUN_TEST(test_dead_rows_excluded);
    RUN_TEST(test_sort_strongest_first);
    RUN_TEST(test_alerts_severity_over_strength);
    RUN_TEST(test_pin_floats_to_top);
    RUN_TEST(test_equal_rssi_stable);
    RUN_TEST(test_bar_scale);
    RUN_TEST(test_formatting);
    RUN_TEST(test_filter_label_compact);
    return UNITY_END();
}
