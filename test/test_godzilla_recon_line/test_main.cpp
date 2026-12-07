/* Native Unity test for godzilla_node/main/gz_recon_line.h — the one-line
 * Recon status text shown on the Status screen (Recon's on-screen home since
 * the radar dial left the ring) and on the legacy radar. */
#include <unity.h>
#include <string.h>
#include "../../godzilla_node/main/gz_recon_line.h"

void setUp(void) {}
void tearDown(void) {}

static gz_recon_status_t st(gz_recon_state_t s, uint32_t at, uint32_t rows, uint32_t dropped)
{
    gz_recon_status_t r;
    memset(&r, 0, sizeof r);
    r.state = s; r.state_ms = at; r.rows = rows; r.dropped = dropped;
    return r;
}

static const char *line(const gz_recon_status_t *r, uint32_t now, const char *idle)
{
    static char b[40];
    gz_recon_line(b, sizeof b, r, now, idle);
    return b;
}

static void test_recording(void)
{
    gz_recon_status_t r = st(GZ_RECON_REC, 1000, 12, 0);
    TEST_ASSERT_EQUAL_STRING("REC 12", line(&r, 999999, "off"));   /* never fades */
    r.dropped = 3;
    TEST_ASSERT_EQUAL_STRING("REC 12 (3 lost)", line(&r, 1000, "off"));
}

static void test_failure_notes_fade(void)
{
    gz_recon_status_t r = st(GZ_RECON_NO_CARD, 1000, 0, 0);
    TEST_ASSERT_EQUAL_STRING("no SD card", line(&r, 1000 + GZ_RECON_NOTE_MS - 1, "off"));
    TEST_ASSERT_EQUAL_STRING("off",        line(&r, 1000 + GZ_RECON_NOTE_MS, "off"));
    r = st(GZ_RECON_ERROR, 1000, 5, 0);
    TEST_ASSERT_EQUAL_STRING("SD error", line(&r, 2000, ""));
    TEST_ASSERT_EQUAL_STRING("",         line(&r, 1000 + GZ_RECON_NOTE_MS, ""));
}

static void test_saved_note(void)
{
    gz_recon_status_t r = st(GZ_RECON_IDLE, 1000, 1, 0);
    TEST_ASSERT_EQUAL_STRING("saved 1 row", line(&r, 1500, "off"));
    r.rows = 42;
    TEST_ASSERT_EQUAL_STRING("saved 42 rows", line(&r, 1500, "off"));
    TEST_ASSERT_EQUAL_STRING("off", line(&r, 1000 + GZ_RECON_NOTE_MS, "off"));
    r.rows = 0;                                         /* nothing saved: no note */
    TEST_ASSERT_EQUAL_STRING("off", line(&r, 1500, "off"));
}

static void test_idle_and_wrap(void)
{
    gz_recon_status_t r = st(GZ_RECON_IDLE, 0xFFFFFF00u, 0, 0);
    TEST_ASSERT_EQUAL_STRING("off", line(&r, 0x10u, "off"));      /* millis() wrap */
    r = st(GZ_RECON_NO_CARD, 0xFFFFFF00u, 0, 0);
    TEST_ASSERT_EQUAL_STRING("no SD card", line(&r, 0x10u, "off"));
    TEST_ASSERT_EQUAL_STRING("", line(&r, 0x10u + GZ_RECON_NOTE_MS, nullptr));
}

static void test_small_buffer(void)
{
    gz_recon_status_t r = st(GZ_RECON_REC, 0, 123456, 0);
    char b[6];
    gz_recon_line(b, sizeof b, &r, 0, "");
    TEST_ASSERT_EQUAL_STRING("REC 1", b);               /* truncated, still terminated */
}

int main(int, char **)
{
    UNITY_BEGIN();
    RUN_TEST(test_recording);
    RUN_TEST(test_failure_notes_fade);
    RUN_TEST(test_saved_note);
    RUN_TEST(test_idle_and_wrap);
    RUN_TEST(test_small_buffer);
    return UNITY_END();
}
