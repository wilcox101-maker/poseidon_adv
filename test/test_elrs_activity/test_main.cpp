/* Native Unity test for src/elrs_activity.h — the pure ExpressLRS/Crossfire
 * control-link cadence classifier. Pure, no hardware. */
#include <unity.h>
#include "../../src/elrs_activity.h"

void setUp(void) {}
void tearDown(void) {}

/* Build n timestamps spaced `iv_ms` apart starting at t0. */
static int ramp(uint32_t *out, int n, uint32_t t0, uint32_t iv_ms)
{
    for (int i = 0; i < n; i++) out[i] = t0 + (uint32_t)i * iv_ms;
    return n;
}

static void test_known_rates(void)
{
    uint32_t ts[16]; elrs_result_t r;

    ramp(ts, 8, 1000, 40);   /* 25 Hz */
    r = elrs_classify(ts, 8);
    TEST_ASSERT_TRUE(r.link_active); TEST_ASSERT_EQUAL_INT(25, r.mapped_hz);

    ramp(ts, 8, 0, 20);      /* 50 Hz */
    r = elrs_classify(ts, 8);
    TEST_ASSERT_TRUE(r.link_active); TEST_ASSERT_EQUAL_INT(50, r.mapped_hz);

    ramp(ts, 10, 0, 10);     /* 100 Hz */
    r = elrs_classify(ts, 10);
    TEST_ASSERT_TRUE(r.link_active); TEST_ASSERT_EQUAL_INT(100, r.mapped_hz);

    ramp(ts, 12, 0, 5);      /* 200 Hz (900 MHz max) */
    r = elrs_classify(ts, 12);
    TEST_ASSERT_TRUE(r.link_active); TEST_ASSERT_EQUAL_INT(200, r.mapped_hz);
}

static void test_150hz_coarse_resolution(void)
{
    /* 150 Hz is 6.67 ms; at 1 ms timestamp resolution ~7 ms maps to 150. */
    uint32_t ts[12]; elrs_result_t r;
    ramp(ts, 12, 0, 7);
    r = elrs_classify(ts, 12);
    TEST_ASSERT_TRUE(r.link_active);
    TEST_ASSERT_EQUAL_INT(150, r.mapped_hz);
}

static void test_irregular_rejected(void)
{
    /* jittery intervals (not a steady control link) */
    uint32_t ts[9] = { 0, 18, 55, 61, 120, 128, 210, 215, 300 };
    elrs_result_t r = elrs_classify(ts, 9);
    TEST_ASSERT_FALSE(r.regular);
    TEST_ASSERT_FALSE(r.link_active);
}

static void test_too_slow_rejected(void)
{
    /* 2 Hz (500 ms) — regular but far below any control-link rate */
    uint32_t ts[8]; elrs_result_t r;
    ramp(ts, 8, 0, 500);
    r = elrs_classify(ts, 8);
    TEST_ASSERT_FALSE(r.link_active);
    TEST_ASSERT_EQUAL_INT(0, r.mapped_hz);
}

static void test_off_rate_regular_rejected(void)
{
    /* ~77 Hz (13 ms): regular, but not within tolerance of any known rate. */
    uint32_t ts[10]; elrs_result_t r;
    ramp(ts, 10, 0, 13);
    r = elrs_classify(ts, 10);
    TEST_ASSERT_TRUE(r.regular);
    TEST_ASSERT_EQUAL_INT(0, r.mapped_hz);
    TEST_ASSERT_FALSE(r.link_active);
}

static void test_degenerate_inputs(void)
{
    uint32_t ts[8]; elrs_result_t r;

    r = elrs_classify(NULL, 8);
    TEST_ASSERT_FALSE(r.link_active);

    ramp(ts, 3, 0, 20);                 /* too few events */
    r = elrs_classify(ts, 3);
    TEST_ASSERT_FALSE(r.link_active);

    /* dupes / out-of-order are skipped, steady 50 Hz underneath survives */
    uint32_t ts2[10] = { 0, 20, 20, 40, 60, 55, 80, 100, 120, 140 };
    r = elrs_classify(ts2, 10);
    TEST_ASSERT_TRUE(r.link_active);
    TEST_ASSERT_EQUAL_INT(50, r.mapped_hz);
}

int main(int, char **)
{
    UNITY_BEGIN();
    RUN_TEST(test_known_rates);
    RUN_TEST(test_150hz_coarse_resolution);
    RUN_TEST(test_irregular_rejected);
    RUN_TEST(test_too_slow_rejected);
    RUN_TEST(test_off_rate_regular_rejected);
    RUN_TEST(test_degenerate_inputs);
    return UNITY_END();
}
