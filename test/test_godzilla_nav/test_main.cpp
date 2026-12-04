/* Native Unity test for godzilla_node/main/gz_nav.h — the nav redesign's state
 * rules (docs/godzilla-ui-redesign-design.md, P1): ring stepping, home jump,
 * hub open / pick / dismiss, swipe mapping, and the dot-strip and hub-grid
 * arithmetic on the three boards' screen counts. */
#include <unity.h>
#include "../../godzilla_node/main/gz_nav.h"

void setUp(void) {}
void tearDown(void) {}

static void test_init_and_clamps(void)
{
    gz_nav_t n;
    gz_nav_init(&n, 5, 0);
    TEST_ASSERT_EQUAL_UINT8(5, n.count);
    TEST_ASSERT_EQUAL_UINT8(0, n.cur);
    TEST_ASSERT_FALSE(n.hub_open);
    gz_nav_init(&n, 0, 3);                 /* degenerate: one screen, home 0 */
    TEST_ASSERT_EQUAL_UINT8(1, n.count);
    TEST_ASSERT_EQUAL_UINT8(0, n.home);
    gz_nav_init(&n, 40, 2);
    TEST_ASSERT_EQUAL_UINT8(GZ_NAV_MAX_SCREENS, n.count);
}

static void test_ring_wraps_both_ways(void)
{
    gz_nav_t n;
    gz_nav_init(&n, 4, 0);                 /* ES3C28P: no watch */
    TEST_ASSERT_TRUE(gz_nav_step(&n, false));
    TEST_ASSERT_EQUAL_UINT8(3, n.cur);     /* back from 0 wraps to the end */
    TEST_ASSERT_TRUE(gz_nav_step(&n, true));
    TEST_ASSERT_EQUAL_UINT8(0, n.cur);
    for (int i = 0; i < 4; ++i) gz_nav_step(&n, true);
    TEST_ASSERT_EQUAL_UINT8(0, n.cur);     /* full lap */
    gz_nav_init(&n, 1, 0);
    TEST_ASSERT_FALSE(gz_nav_step(&n, true));
}

static void test_home_jump(void)
{
    gz_nav_t n;
    gz_nav_init(&n, 5, 0);
    gz_nav_goto(&n, 3);
    TEST_ASSERT_TRUE(gz_nav_go_home(&n));
    TEST_ASSERT_EQUAL_UINT8(0, n.cur);
    TEST_ASSERT_FALSE(gz_nav_go_home(&n)); /* already home: no reload */
}

static void test_goto_rejects_out_of_range(void)
{
    gz_nav_t n;
    gz_nav_init(&n, 4, 0);
    TEST_ASSERT_FALSE(gz_nav_goto(&n, 4));
    TEST_ASSERT_FALSE(gz_nav_goto(&n, -1)); /* GZ_SCR_WATCH on a no-RTC board */
    TEST_ASSERT_EQUAL_UINT8(0, n.cur);
}

static void test_hub_pick_and_dismiss(void)
{
    gz_nav_t n;
    gz_nav_init(&n, 5, 0);
    TEST_ASSERT_FALSE(gz_nav_hub_pick(&n, 2));   /* hub closed: ignored */
    gz_nav_hub_toggle(&n);
    TEST_ASSERT_TRUE(n.hub_open);
    TEST_ASSERT_FALSE(gz_nav_hub_pick(&n, 7));   /* miss keeps it open */
    TEST_ASSERT_TRUE(n.hub_open);
    TEST_ASSERT_TRUE(gz_nav_hub_pick(&n, 2));
    TEST_ASSERT_EQUAL_UINT8(2, n.cur);
    TEST_ASSERT_FALSE(n.hub_open);
    gz_nav_hub_toggle(&n);
    TEST_ASSERT_FALSE(gz_nav_hub_pick(&n, 2));   /* current tile: close, no reload */
    TEST_ASSERT_FALSE(n.hub_open);
}

static void test_actions_close_the_hub(void)
{
    gz_nav_t n;
    gz_nav_init(&n, 5, 0);
    gz_nav_hub_toggle(&n);
    gz_nav_step(&n, true);                 /* edge arrow under an open hub */
    TEST_ASSERT_FALSE(n.hub_open);
    gz_nav_hub_toggle(&n);
    gz_nav_go_home(&n);
    TEST_ASSERT_FALSE(n.hub_open);
}

static void test_swipes(void)
{
    gz_nav_t n;
    gz_nav_init(&n, 5, 0);
    TEST_ASSERT_TRUE(gz_nav_swipe(&n, GZ_NAV_SWIPE_LEFT));
    TEST_ASSERT_EQUAL_UINT8(1, n.cur);
    TEST_ASSERT_TRUE(gz_nav_swipe(&n, GZ_NAV_SWIPE_RIGHT));
    TEST_ASSERT_EQUAL_UINT8(0, n.cur);
    TEST_ASSERT_FALSE(gz_nav_swipe(&n, GZ_NAV_SWIPE_DOWN));   /* already home */
    gz_nav_goto(&n, 4);
    TEST_ASSERT_TRUE(gz_nav_swipe(&n, GZ_NAV_SWIPE_DOWN));
    TEST_ASSERT_EQUAL_UINT8(0, n.cur);
    TEST_ASSERT_FALSE(gz_nav_swipe(&n, GZ_NAV_SWIPE_UP));
}

static void test_swipe_with_hub_open(void)
{
    gz_nav_t n;
    gz_nav_init(&n, 5, 0);
    gz_nav_goto(&n, 2);
    gz_nav_hub_toggle(&n);
    TEST_ASSERT_FALSE(gz_nav_swipe(&n, GZ_NAV_SWIPE_LEFT));   /* dismiss only */
    TEST_ASSERT_EQUAL_UINT8(2, n.cur);
    TEST_ASSERT_FALSE(n.hub_open);
    gz_nav_hub_toggle(&n);
    TEST_ASSERT_TRUE(gz_nav_swipe(&n, GZ_NAV_SWIPE_DOWN));    /* dismiss + home */
    TEST_ASSERT_EQUAL_UINT8(0, n.cur);
    TEST_ASSERT_FALSE(n.hub_open);
}

static void test_dot_strip(void)
{
    int x0 = -1;
    /* 5 dots of 6 px on a 6 px gap = 54 px, centred in 100. */
    TEST_ASSERT_EQUAL_INT(12, gz_nav_dots_pitch(5, 100, 6, 6, &x0));
    TEST_ASSERT_EQUAL_INT(23, x0);
    /* Tight: the gap shrinks to fit (5*6 + 4*2 = 38 <= 40). */
    TEST_ASSERT_EQUAL_INT(8, gz_nav_dots_pitch(5, 40, 6, 6, &x0));
    TEST_ASSERT_EQUAL_INT(1, x0);
    /* Cannot fit even at a 1 px gap. */
    TEST_ASSERT_EQUAL_INT(0, gz_nav_dots_pitch(5, 30, 6, 6, &x0));
    TEST_ASSERT_EQUAL_INT(0, gz_nav_dots_pitch(0, 100, 6, 6, &x0));
}

static void test_hub_grid_shape(void)
{
    TEST_ASSERT_EQUAL_INT(2, gz_nav_hub_cols(4));   /* ES3C28P: 2 x 2 */
    TEST_ASSERT_EQUAL_INT(2, gz_nav_hub_rows(4));
    TEST_ASSERT_EQUAL_INT(3, gz_nav_hub_cols(5));   /* RTC boards: 3 x 2 */
    TEST_ASSERT_EQUAL_INT(2, gz_nav_hub_rows(5));
    TEST_ASSERT_EQUAL_INT(0, gz_nav_hub_rows(0));
}

static void test_hub_hit(void)
{
    /* 4 tiles, box 200x200 at (20,60), 8 px gap: cells 96x96. */
    TEST_ASSERT_EQUAL_INT(0, gz_nav_hub_hit(4, 20, 60, 200, 200, 8, 21, 61));
    TEST_ASSERT_EQUAL_INT(1, gz_nav_hub_hit(4, 20, 60, 200, 200, 8, 219, 61));
    TEST_ASSERT_EQUAL_INT(2, gz_nav_hub_hit(4, 20, 60, 200, 200, 8, 21, 259));
    TEST_ASSERT_EQUAL_INT(3, gz_nav_hub_hit(4, 20, 60, 200, 200, 8, 219, 259));
    TEST_ASSERT_EQUAL_INT(-1, gz_nav_hub_hit(4, 20, 60, 200, 200, 8, 118, 100)); /* column gap */
    TEST_ASSERT_EQUAL_INT(-1, gz_nav_hub_hit(4, 20, 60, 200, 200, 8, 50, 158));  /* row gap */
    TEST_ASSERT_EQUAL_INT(-1, gz_nav_hub_hit(4, 20, 60, 200, 200, 8, 19, 61));   /* outside */
    TEST_ASSERT_EQUAL_INT(-1, gz_nav_hub_hit(4, 20, 60, 200, 200, 8, 220, 61));
    /* 5 tiles in 3 x 2: the sixth cell is empty. */
    TEST_ASSERT_EQUAL_INT(4, gz_nav_hub_hit(5, 0, 0, 300, 200, 6, 150, 150));
    TEST_ASSERT_EQUAL_INT(-1, gz_nav_hub_hit(5, 0, 0, 300, 200, 6, 250, 150));
}

static void test_hub_cell_matches_hit(void)
{
    /* Every pixel of every cell hit-tests back to its own tile. */
    for (int count = 4; count <= 5; ++count)
        for (int t = 0; t < count; ++t) {
            int x, y, w, h;
            TEST_ASSERT_TRUE(gz_nav_hub_cell(count, 8, 30, 224, 262, 8, t, &x, &y, &w, &h));
            TEST_ASSERT_EQUAL_INT(t, gz_nav_hub_hit(count, 8, 30, 224, 262, 8, x, y));
            TEST_ASSERT_EQUAL_INT(t, gz_nav_hub_hit(count, 8, 30, 224, 262, 8,
                                                    x + w - 1, y + h - 1));
        }
    int x, y, w, h;
    TEST_ASSERT_FALSE(gz_nav_hub_cell(4, 0, 0, 200, 200, 8, 4, &x, &y, &w, &h));
    TEST_ASSERT_FALSE(gz_nav_hub_cell(4, 0, 0, 200, 200, 8, -1, &x, &y, &w, &h));
}

static void test_chrome_rect_boards(void)
{
    gz_nav_chrome_t c = gz_nav_chrome_layout(240, 320, false, 21, 170);   /* ES3C28P */
    TEST_ASSERT_EQUAL_INT(0, c.top.y);
    TEST_ASSERT_EQUAL_INT(240, c.top.w);
    TEST_ASSERT_EQUAL_INT(299, c.bottom.y);
    TEST_ASSERT_EQUAL_INT(21, c.inset_top);
    TEST_ASSERT_EQUAL_INT(21, c.inset_bottom);
    /* Anti-goal: the strips must leave the radar its area on the small panel. */
    TEST_ASSERT_TRUE(320 - c.inset_top - c.inset_bottom >= 270);
    c = gz_nav_chrome_layout(410, 502, false, 25, 170);                   /* AMOLED-2.06 */
    TEST_ASSERT_EQUAL_INT(477, c.bottom.y);
}

static void test_chrome_round_inside_glass(void)
{
    gz_nav_chrome_t c = gz_nav_chrome_layout(360, 360, true, 21, 170);    /* 1.85B */
    const gz_nav_rect_t *bars[2] = { &c.top, &c.bottom };
    for (int b = 0; b < 2; ++b) {
        const gz_nav_rect_t *r = bars[b];
        long xs[2] = { r->x - 180, r->x + r->w - 180 };
        long ys[2] = { r->y - 180, r->y + r->h - 180 };
        for (int i = 0; i < 2; ++i)
            for (int j = 0; j < 2; ++j)
                TEST_ASSERT_TRUE(xs[i] * xs[i] + ys[j] * ys[j] <= 180L * 180L);
    }
    TEST_ASSERT_EQUAL_INT(170, c.top.w);
    TEST_ASSERT_EQUAL_INT(c.inset_top, c.inset_bottom);
    TEST_ASSERT_EQUAL_INT(360 - c.top.y - c.top.h, c.bottom.y);            /* mirrored */
    /* An over-wide request is clamped, never pushed outside the glass. */
    c = gz_nav_chrome_layout(360, 360, true, 21, 400);
    TEST_ASSERT_TRUE(c.top.w <= 252);
    TEST_ASSERT_TRUE(c.top.y >= 0);
}

static void test_radar_radius_and_footer(void)
{
    /* Rectangular boards are width-limited: the dial does not shrink. */
    TEST_ASSERT_EQUAL_INT(98,  gz_nav_radar_r(98, 320, 21, 21));           /* ES3C28P */
    TEST_ASSERT_EQUAL_INT(183, gz_nav_radar_r(183, 502, 25, 25));          /* AMOLED  */
    /* The round board gives up radius to the two chords. */
    gz_nav_chrome_t c = gz_nav_chrome_layout(360, 360, true, 21, 170);
    int r = gz_nav_radar_r(158, 360, c.inset_top, c.inset_bottom);
    TEST_ASSERT_TRUE(r < 158);
    TEST_ASSERT_TRUE(180 - r >= c.inset_top);                              /* dial clears the bar */
    /* No chrome: exactly the old radius. */
    TEST_ASSERT_EQUAL_INT(158, gz_nav_radar_r(158, 360, 0, 0));
    /* Footer keeps its design offset until the strip reaches it. */
    TEST_ASSERT_EQUAL_INT(34, gz_nav_foot_off(34, 21, 6));
    TEST_ASSERT_EQUAL_INT(50, gz_nav_foot_off(34, 44, 6));
}

static void test_fit_dy(void)
{
    TEST_ASSERT_EQUAL_INT(0,  gz_nav_fit_dy(32, 294, 22, 298));    /* Hunt on the ES3C28P: fits */
    TEST_ASSERT_EQUAL_INT(-4, gz_nav_fit_dy(52, 314, 40, 310));    /* pokes out the bottom */
    TEST_ASSERT_EQUAL_INT(-3, gz_nav_fit_dy(52, 314, 50, 310));    /* Hunt on the 1.85B: 2 px too tall, centred */
    TEST_ASSERT_EQUAL_INT(6,  gz_nav_fit_dy(16, 100, 22, 298));    /* pokes out the top */
    /* Taller than the space: centred, both ends over by the same. */
    int dy = gz_nav_fit_dy(0, 300, 20, 300);
    TEST_ASSERT_EQUAL_INT(10, dy);
}

static void test_chrome_visibility(void)
{
    TEST_ASSERT_TRUE(gz_nav_chrome_visible(false, false, false, 0));   /* ordinary screen */
    TEST_ASSERT_FALSE(gz_nav_chrome_visible(true, false, false, 0));   /* self-test / alert */
    TEST_ASSERT_FALSE(gz_nav_chrome_visible(true, true, false, 0));    /* ...even with the hub */
    TEST_ASSERT_FALSE(gz_nav_chrome_visible(false, false, true, 0));   /* watch face, no peek */
    TEST_ASSERT_TRUE(gz_nav_chrome_visible(false, false, true, 1200)); /* watch face, peeking */
    TEST_ASSERT_TRUE(gz_nav_chrome_visible(false, true, true, 0));     /* hub open on the watch */
}

static void test_peek_window(void)
{
    uint32_t until = 5000u + GZ_NAV_PEEK_MS;
    TEST_ASSERT_EQUAL_UINT32(GZ_NAV_PEEK_MS, gz_nav_peek_left(5000u, until));
    TEST_ASSERT_EQUAL_UINT32(1u, gz_nav_peek_left(until - 1u, until));
    TEST_ASSERT_EQUAL_UINT32(0u, gz_nav_peek_left(until, until));
    TEST_ASSERT_EQUAL_UINT32(0u, gz_nav_peek_left(until + 60000u, until));  /* long over */
    TEST_ASSERT_EQUAL_UINT32(0u, gz_nav_peek_left(1000u, 0u));              /* never set */
    /* Across the millis() wrap. */
    uint32_t start = 0xFFFFFF00u;
    TEST_ASSERT_EQUAL_UINT32(GZ_NAV_PEEK_MS - 0x200u,
                             gz_nav_peek_left(start + 0x200u, start + GZ_NAV_PEEK_MS));
}

int main(int argc, char **argv)
{
    (void)argc; (void)argv;
    UNITY_BEGIN();
    RUN_TEST(test_init_and_clamps);
    RUN_TEST(test_ring_wraps_both_ways);
    RUN_TEST(test_home_jump);
    RUN_TEST(test_goto_rejects_out_of_range);
    RUN_TEST(test_hub_pick_and_dismiss);
    RUN_TEST(test_actions_close_the_hub);
    RUN_TEST(test_swipes);
    RUN_TEST(test_swipe_with_hub_open);
    RUN_TEST(test_dot_strip);
    RUN_TEST(test_hub_grid_shape);
    RUN_TEST(test_hub_hit);
    RUN_TEST(test_hub_cell_matches_hit);
    RUN_TEST(test_chrome_rect_boards);
    RUN_TEST(test_chrome_round_inside_glass);
    RUN_TEST(test_radar_radius_and_footer);
    RUN_TEST(test_fit_dy);
    RUN_TEST(test_chrome_visibility);
    RUN_TEST(test_peek_window);
    return UNITY_END();
}
