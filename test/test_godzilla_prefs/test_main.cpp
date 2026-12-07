/* Native Unity test for godzilla_node/main/gz_prefs_core.h — the persisted
 * "seen" flags behind gz_prefs.h, run against a fake key/value backend. */
#include <unity.h>
#include <string.h>
#include "../../godzilla_node/main/gz_prefs_core.h"

/* Fake NVS: a few slots, write counter, and a switchable failure. */
typedef struct { char key[16]; uint8_t v; bool used; } slot_t;
static slot_t s_slots[4];
static int    s_writes;
static bool   s_fail;

static slot_t *find(const char *k)
{
    for (auto &s : s_slots) if (s.used && strcmp(s.key, k) == 0) return &s;
    return nullptr;
}
static int f_get(void *, const char *k, uint8_t *out)
{
    if (s_fail) return -1;
    slot_t *s = find(k);
    if (!s) return 0;
    *out = s->v; return 1;
}
static bool f_put(void *, const char *k, uint8_t v)
{
    if (s_fail) return false;
    slot_t *s = find(k);
    for (auto &e : s_slots) if (!s && !e.used) { s = &e; break; }
    if (!s) return false;
    strncpy(s->key, k, sizeof s->key - 1); s->v = v; s->used = true; s_writes++;
    return true;
}
static bool f_erase(void *, const char *k)
{
    if (s_fail) return false;
    slot_t *s = find(k);
    if (s) s->used = false;
    return true;
}
static bool f_erase_all(void *)
{
    if (s_fail) return false;
    memset(s_slots, 0, sizeof s_slots);
    return true;
}
static const gz_prefs_backend_t B = { f_get, f_put, f_erase, f_erase_all, nullptr };

void setUp(void) { memset(s_slots, 0, sizeof s_slots); s_writes = 0; s_fail = false; }
void tearDown(void) {}

static void test_unset_reads_not_seen(void)
{
    TEST_ASSERT_FALSE(gz_prefs_core_get_seen(&B, GZ_SEEN_GESTURE_HELP));
}

static void test_set_then_get(void)
{
    TEST_ASSERT_TRUE(gz_prefs_core_set_seen(&B, GZ_SEEN_GESTURE_HELP));
    TEST_ASSERT_TRUE(gz_prefs_core_get_seen(&B, GZ_SEEN_GESTURE_HELP));
    TEST_ASSERT_FALSE(gz_prefs_core_get_seen(&B, "other_tip"));   /* keys independent */
}

static void test_set_twice_writes_once(void)
{
    gz_prefs_core_set_seen(&B, "tip");
    gz_prefs_core_set_seen(&B, "tip");
    TEST_ASSERT_EQUAL_INT(1, s_writes);
}

static void test_clear_and_clear_all(void)
{
    gz_prefs_core_set_seen(&B, "a");
    gz_prefs_core_set_seen(&B, "b");
    TEST_ASSERT_TRUE(gz_prefs_core_clear_seen(&B, "a"));
    TEST_ASSERT_FALSE(gz_prefs_core_get_seen(&B, "a"));
    TEST_ASSERT_TRUE(gz_prefs_core_get_seen(&B, "b"));
    TEST_ASSERT_TRUE(gz_prefs_core_clear_seen(&B, "never_set"));  /* absent is fine */
    TEST_ASSERT_TRUE(gz_prefs_core_clear_all(&B));
    TEST_ASSERT_FALSE(gz_prefs_core_get_seen(&B, "b"));
}

static void test_zero_value_reads_not_seen(void)
{
    f_put(nullptr, "z", 0);
    TEST_ASSERT_FALSE(gz_prefs_core_get_seen(&B, "z"));
}

static void test_key_rules(void)
{
    TEST_ASSERT_TRUE(gz_prefs_key_valid("gesture_help"));
    TEST_ASSERT_TRUE(gz_prefs_key_valid("123456789012345"));      /* 15 = max */
    TEST_ASSERT_FALSE(gz_prefs_key_valid("1234567890123456"));    /* 16 */
    TEST_ASSERT_FALSE(gz_prefs_key_valid(""));
    TEST_ASSERT_FALSE(gz_prefs_key_valid(nullptr));
    TEST_ASSERT_FALSE(gz_prefs_key_valid("has space"));
    TEST_ASSERT_FALSE(gz_prefs_key_valid("tab\tkey"));
    TEST_ASSERT_TRUE(strlen(GZ_SEEN_GESTURE_HELP) <= GZ_PREFS_KEY_MAX);
}

static void test_invalid_key_never_written(void)
{
    TEST_ASSERT_FALSE(gz_prefs_core_set_seen(&B, "1234567890123456"));
    TEST_ASSERT_FALSE(gz_prefs_core_set_seen(&B, nullptr));
    TEST_ASSERT_FALSE(gz_prefs_core_get_seen(&B, nullptr));
    TEST_ASSERT_FALSE(gz_prefs_core_clear_seen(&B, ""));
    TEST_ASSERT_EQUAL_INT(0, s_writes);
}

static void test_storage_error(void)
{
    gz_prefs_core_set_seen(&B, "tip");
    s_fail = true;
    TEST_ASSERT_FALSE(gz_prefs_core_get_seen(&B, "tip"));   /* error reads as not seen */
    TEST_ASSERT_FALSE(gz_prefs_core_set_seen(&B, "new"));
    TEST_ASSERT_FALSE(gz_prefs_core_clear_seen(&B, "tip"));
    TEST_ASSERT_FALSE(gz_prefs_core_clear_all(&B));
    TEST_ASSERT_FALSE(gz_prefs_core_get_seen(nullptr, "tip"));
}

int main(int, char **)
{
    UNITY_BEGIN();
    RUN_TEST(test_unset_reads_not_seen);
    RUN_TEST(test_set_then_get);
    RUN_TEST(test_set_twice_writes_once);
    RUN_TEST(test_clear_and_clear_all);
    RUN_TEST(test_zero_value_reads_not_seen);
    RUN_TEST(test_key_rules);
    RUN_TEST(test_invalid_key_never_written);
    RUN_TEST(test_storage_error);
    return UNITY_END();
}
