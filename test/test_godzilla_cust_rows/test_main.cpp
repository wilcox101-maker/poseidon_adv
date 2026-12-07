/* Native Unity test for the Settings page row selection: gz_cust_rows.h.
 *
 *   1. default (no face rows): Alerts + Finish + Done on a watch board,
 *      Alerts + Done without one — nothing without a live consumer;
 *   2. Done is always last and always present, every row id is unique;
 *   3. face_rows restores the full set (Finish only with a watch);
 *   4. row_index finds shown rows and reports -1 for hidden ones;
 *   5. the row-height cap only ever shrinks. */
#include <unity.h>
#include "../../godzilla_node/main/gz_cust_rows.h"

void setUp(void) {}
void tearDown(void) {}

static void test_default_watch_board(void)
{
    uint8_t r[GZ_CUST_ROW_COUNT];
    int n = gz_cust_main_rows(true, false, r);
    TEST_ASSERT_EQUAL_INT(3, n);
    TEST_ASSERT_EQUAL_UINT8(GZ_CUST_ROW_ALERTS, r[0]);
    TEST_ASSERT_EQUAL_UINT8(GZ_CUST_ROW_FINISH, r[1]);
    TEST_ASSERT_EQUAL_UINT8(GZ_CUST_ROW_DONE,   r[2]);
}

static void test_default_no_watch(void)
{
    uint8_t r[GZ_CUST_ROW_COUNT];
    int n = gz_cust_main_rows(false, false, r);
    TEST_ASSERT_EQUAL_INT(2, n);
    TEST_ASSERT_EQUAL_UINT8(GZ_CUST_ROW_ALERTS, r[0]);
    TEST_ASSERT_EQUAL_UINT8(GZ_CUST_ROW_DONE,   r[1]);
    TEST_ASSERT_EQUAL_INT(-1, gz_cust_row_index(r, n, GZ_CUST_ROW_FINISH));
}

static void check_done_last_unique(bool watch, bool face)
{
    uint8_t r[GZ_CUST_ROW_COUNT];
    int n = gz_cust_main_rows(watch, face, r);
    TEST_ASSERT_TRUE(n >= 2 && n <= GZ_CUST_ROW_COUNT);
    TEST_ASSERT_EQUAL_UINT8(GZ_CUST_ROW_DONE, r[n - 1]);
    for (int i = 0; i < n; ++i) {
        TEST_ASSERT_TRUE(r[i] < GZ_CUST_ROW_COUNT);
        for (int j = i + 1; j < n; ++j) TEST_ASSERT_NOT_EQUAL(r[i], r[j]);
    }
}

static void test_done_last_and_unique(void)
{
    check_done_last_unique(false, false);
    check_done_last_unique(true,  false);
    check_done_last_unique(false, true);
    check_done_last_unique(true,  true);
}

static void test_face_rows_full_set(void)
{
    uint8_t r[GZ_CUST_ROW_COUNT];
    int n = gz_cust_main_rows(true, true, r);
    TEST_ASSERT_EQUAL_INT(GZ_CUST_ROW_COUNT, n);          /* every row, once */
    n = gz_cust_main_rows(false, true, r);
    TEST_ASSERT_EQUAL_INT(GZ_CUST_ROW_COUNT - 1, n);      /* no Finish */
    TEST_ASSERT_EQUAL_INT(-1, gz_cust_row_index(r, n, GZ_CUST_ROW_FINISH));
    TEST_ASSERT_TRUE(gz_cust_row_index(r, n, GZ_CUST_ROW_ALERTS) >= 0);
}

static void test_row_index(void)
{
    uint8_t r[GZ_CUST_ROW_COUNT];
    int n = gz_cust_main_rows(true, false, r);
    TEST_ASSERT_EQUAL_INT(0, gz_cust_row_index(r, n, GZ_CUST_ROW_ALERTS));
    TEST_ASSERT_EQUAL_INT(2, gz_cust_row_index(r, n, GZ_CUST_ROW_DONE));
    TEST_ASSERT_EQUAL_INT(-1, gz_cust_row_index(r, n, GZ_CUST_ROW_FACE));
    TEST_ASSERT_EQUAL_INT(0, gz_cust_main_rows(true, false, nullptr));
}

static void test_cap_row_h(void)
{
    TEST_ASSERT_EQUAL_INT(40, gz_cust_cap_row_h(90, 40));
    TEST_ASSERT_EQUAL_INT(24, gz_cust_cap_row_h(24, 40));
    TEST_ASSERT_EQUAL_INT(90, gz_cust_cap_row_h(90, 0));  /* 0 = no cap */
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_default_watch_board);
    RUN_TEST(test_default_no_watch);
    RUN_TEST(test_done_last_and_unique);
    RUN_TEST(test_face_rows_full_set);
    RUN_TEST(test_row_index);
    RUN_TEST(test_cap_row_h);
    return UNITY_END();
}
