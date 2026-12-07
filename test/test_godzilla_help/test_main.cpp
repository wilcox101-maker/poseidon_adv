/* Native Unity test for the first-run gesture help card core: gz_help.h.
 *
 *   1. factory-default settings show the card (ui_flags == 0);
 *   2. mark-seen sets HELP_SEEN, keeps every other bit, and is idempotent;
 *   3. a seen node does not show the card; the decision survives the v4 codec
 *      round-trip, and a migrated v3 blob (ui_flags = 0) shows it once;
 *   4. the line table: the watch line only where there is a watch face, every
 *      line non-empty, and short enough for the 240x320 box;
 *   5. layout on each board's safe box: fits, centred, inside the box, rows
 *      stacked between title and button, button centred and clamped;
 *   6. layout refuses content that can't fit, and bad arguments. */
#include <unity.h>
#include <string.h>
#include "../../godzilla_node/main/gz_help.h"

void setUp(void) {}
void tearDown(void) {}

/* ---- show / dismiss ------------------------------------------------------ */

static void test_defaults_show_card(void)
{
    gz_ui_settings_t s;
    gz_ui_settings_defaults(&s);
    TEST_ASSERT_EQUAL_UINT8(0, s.ui_flags);
    TEST_ASSERT_TRUE(gz_help_should_show(s.ui_flags));
}

static void test_mark_seen_keeps_other_bits(void)
{
    TEST_ASSERT_EQUAL_UINT8(GZ_UI_FLAG_HELP_SEEN, gz_help_mark_seen(0));
    uint8_t other = (uint8_t)0x80;   /* a bit some future card might own */
    uint8_t f = gz_help_mark_seen(other);
    TEST_ASSERT_EQUAL_UINT8((uint8_t)(other | GZ_UI_FLAG_HELP_SEEN), f);
    TEST_ASSERT_EQUAL_UINT8(f, gz_help_mark_seen(f));   /* idempotent */
    TEST_ASSERT_FALSE(gz_help_should_show(f));
}

static void test_seen_survives_codec_round_trip(void)
{
    gz_ui_settings_t a, b;
    gz_ui_settings_defaults(&a);
    a.ui_flags = gz_help_mark_seen(a.ui_flags);

    uint8_t blob[GZ_SETTINGS_WIRE_LEN];
    int n = gz_ui_settings_encode(&a, blob);
    TEST_ASSERT_TRUE(gz_ui_settings_decode(blob, n, &b));
    TEST_ASSERT_FALSE(gz_help_should_show(b.ui_flags));
}

static void test_migrated_v3_blob_shows_once(void)
{
    /* A v3 blob is a v4 blob minus the trailing ui_flags byte, version 3. */
    gz_ui_settings_t a, b;
    gz_ui_settings_defaults(&a);
    a.ui_flags = gz_help_mark_seen(0);     /* must not leak into a v3 read */
    uint8_t blob[GZ_SETTINGS_WIRE_LEN];
    gz_ui_settings_encode(&a, blob);
    blob[1] = 3u;
    TEST_ASSERT_TRUE(gz_ui_settings_decode(blob, GZ_SETTINGS_V3_WIRE_LEN, &b));
    TEST_ASSERT_TRUE(gz_help_should_show(b.ui_flags));
}

/* ---- lines --------------------------------------------------------------- */

static void test_line_count_per_board(void)
{
    TEST_ASSERT_EQUAL_INT(GZ_HELP_MAX_LINES, gz_help_line_count(true));
    TEST_ASSERT_EQUAL_INT(GZ_HELP_MAX_LINES - 1, gz_help_line_count(false));
    /* The line dropped without a watch face is the swipe-up one, last. */
    TEST_ASSERT_EQUAL_INT(GZ_HELP_SYM_UP, gz_help_line_table[GZ_HELP_MAX_LINES - 1].sym);
    for (int i = 0; i < GZ_HELP_MAX_LINES - 1; ++i)
        TEST_ASSERT_NOT_EQUAL(GZ_HELP_SYM_UP, gz_help_line_table[i].sym);
}

static void test_lines_are_short_and_present(void)
{
    /* ~8 px per char in Montserrat 14 + a 24 px glyph column must stay inside
     * the 240x320 safe box's inner width (224 - 2*10 pad = 204 px). */
    for (int i = 0; i < GZ_HELP_MAX_LINES; ++i) {
        const char *t = gz_help_line_table[i].text;
        TEST_ASSERT_NOT_NULL(t);
        size_t len = strlen(t);
        TEST_ASSERT_TRUE(len > 0);
        TEST_ASSERT_TRUE_MESSAGE(len <= 20, t);
    }
}

/* ---- layout -------------------------------------------------------------- */

/* The three boards' safe boxes, as gz_safe_box gives them with an 8 px margin. */
static gz_rect_t box_for(int w, int h, bool round)
{
    return gz_safe_box(w, h, round, 8);
}

static void check_layout(gz_rect_t box, int n)
{
    gz_help_layout_t L;
    TEST_ASSERT_TRUE(gz_help_layout(box, 10, 8, 20, 22, n, 120, 30, &L));

    /* Panel inside the box, full width, vertically centred. */
    TEST_ASSERT_EQUAL_INT(box.x, L.panel.x);
    TEST_ASSERT_EQUAL_INT(box.w, L.panel.w);
    TEST_ASSERT_TRUE(L.panel.y >= box.y);
    TEST_ASSERT_TRUE(L.panel.y + L.panel.h <= box.y + box.h);
    int top_gap = L.panel.y - box.y;
    int bot_gap = (box.y + box.h) - (L.panel.y + L.panel.h);
    TEST_ASSERT_TRUE(top_gap - bot_gap <= 1 && bot_gap - top_gap <= 1);

    /* Title, rows, button stacked in order, each inside the panel. */
    TEST_ASSERT_TRUE(L.title.y >= L.panel.y);
    TEST_ASSERT_TRUE(L.rows_y >= L.title.y + L.title.h);
    TEST_ASSERT_EQUAL_INT(n, L.n_rows);
    TEST_ASSERT_TRUE(L.button.y >= gz_help_row_y(&L, n));
    TEST_ASSERT_TRUE(L.button.y + L.button.h <= L.panel.y + L.panel.h);

    /* Button centred horizontally and hit-testable. */
    int left  = L.button.x - L.panel.x;
    int right = (L.panel.x + L.panel.w) - (L.button.x + L.button.w);
    TEST_ASSERT_TRUE(left - right <= 1 && right - left <= 1);
    TEST_ASSERT_TRUE(gz_help_hit_button(&L, L.button.x, L.button.y));
    TEST_ASSERT_TRUE(gz_help_hit_button(&L, L.button.x + L.button.w - 1,
                                        L.button.y + L.button.h - 1));
    TEST_ASSERT_FALSE(gz_help_hit_button(&L, L.button.x - 1, L.button.y));
    TEST_ASSERT_FALSE(gz_help_hit_button(&L, L.button.x, L.button.y + L.button.h));
}

static void test_layout_es3c28p(void)  { check_layout(box_for(240, 320, false), 4); }
static void test_layout_185b(void)     { check_layout(box_for(360, 360, true),  5); }
static void test_layout_amoled(void)   { check_layout(box_for(410, 502, false), 5); }

static void test_button_clamped_to_panel(void)
{
    gz_rect_t box = { 0, 0, 100, 400 };
    gz_help_layout_t L;
    TEST_ASSERT_TRUE(gz_help_layout(box, 10, 4, 20, 20, 3, 500, 30, &L));
    TEST_ASSERT_EQUAL_INT(80, L.button.w);          /* 100 - 2 * 10 */
    TEST_ASSERT_EQUAL_INT(10, L.button.x);
}

static void test_layout_refuses_overflow(void)
{
    gz_rect_t box = { 0, 0, 200, 100 };             /* far too short for 5 rows */
    gz_help_layout_t L;
    L.n_rows = 99;
    TEST_ASSERT_FALSE(gz_help_layout(box, 10, 8, 20, 22, 5, 120, 30, &L));
    TEST_ASSERT_EQUAL_INT(0, L.n_rows);             /* zeroed on failure */
}

static void test_layout_rejects_bad_args(void)
{
    gz_rect_t box = { 0, 0, 240, 320 };
    gz_help_layout_t L;
    TEST_ASSERT_FALSE(gz_help_layout(box, 10, 8, 20, 22, 5, 120, 30, nullptr));
    TEST_ASSERT_FALSE(gz_help_layout(box, 10, 8, 20, 22, GZ_HELP_MAX_LINES + 1, 120, 30, &L));
    TEST_ASSERT_FALSE(gz_help_layout(box, 10, 8, 0, 22, 5, 120, 30, &L));
    TEST_ASSERT_FALSE(gz_help_layout(box, 130, 8, 20, 22, 5, 120, 30, &L)); /* no inner width */
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_defaults_show_card);
    RUN_TEST(test_mark_seen_keeps_other_bits);
    RUN_TEST(test_seen_survives_codec_round_trip);
    RUN_TEST(test_migrated_v3_blob_shows_once);
    RUN_TEST(test_line_count_per_board);
    RUN_TEST(test_lines_are_short_and_present);
    RUN_TEST(test_layout_es3c28p);
    RUN_TEST(test_layout_185b);
    RUN_TEST(test_layout_amoled);
    RUN_TEST(test_button_clamped_to_panel);
    RUN_TEST(test_layout_refuses_overflow);
    RUN_TEST(test_layout_rejects_bad_args);
    return UNITY_END();
}
