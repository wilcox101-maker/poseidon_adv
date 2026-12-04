/* Native Unity test for src/sigdb_drone.h — the passive Wi-Fi drone-AP
 * fingerprint matcher (OUI tiers + cited SSID patterns + the corroboration
 * guard on T2 OUIs). Pure, no hardware. */
#include <unity.h>
#include "../../src/sigdb_drone.h"

void setUp(void) {}
void tearDown(void) {}

static void bssid(uint8_t out[6], uint8_t a, uint8_t b, uint8_t c)
{
    out[0] = a; out[1] = b; out[2] = c; out[3] = 0x11; out[4] = 0x22; out[5] = 0x33;
}

static void test_oui_tier1(void)
{
    uint8_t m[6];
    bssid(m, 0x60, 0x60, 0x1f);   /* DJI */
    TEST_ASSERT_EQUAL_INT(DRONE_OUI_T1, drone_classify_oui(m));
    bssid(m, 0x90, 0x3a, 0xe6);   /* Parrot */
    TEST_ASSERT_EQUAL_INT(DRONE_OUI_T1, drone_classify_oui(m));
    bssid(m, 0x00, 0x12, 0x1c);   /* Parrot */
    TEST_ASSERT_EQUAL_INT(DRONE_OUI_T1, drone_classify_oui(m));
}

static void test_oui_tier2_and_unknown(void)
{
    uint8_t m[6];
    bssid(m, 0x28, 0xf3, 0x66);   /* Shenzhen Bilian — generic module, T2 */
    TEST_ASSERT_EQUAL_INT(DRONE_OUI_T2, drone_classify_oui(m));
    bssid(m, 0x00, 0x11, 0x22);   /* random */
    TEST_ASSERT_EQUAL_INT(DRONE_UNKNOWN, drone_classify_oui(m));
}

static void test_ssid_patterns(void)
{
    TEST_ASSERT_EQUAL_INT(DRONE_SSID, drone_classify_ssid("DISCO-482913"));
    TEST_ASSERT_EQUAL_INT(DRONE_SSID, drone_classify_ssid("TELLO-9F2A1C"));
    TEST_ASSERT_EQUAL_INT(DRONE_SSID, drone_classify_ssid("Bebop2-047"));
    TEST_ASSERT_EQUAL_INT(DRONE_SSID, drone_classify_ssid("ardrone2_123456")); /* case-insensitive */
    TEST_ASSERT_EQUAL_INT(DRONE_SSID, drone_classify_ssid("my-disco-party")); /* substring, folded */
    TEST_ASSERT_EQUAL_INT(DRONE_UNKNOWN, drone_classify_ssid("HomeNetwork_5G"));
    TEST_ASSERT_EQUAL_INT(DRONE_UNKNOWN, drone_classify_ssid(""));
    TEST_ASSERT_EQUAL_INT(DRONE_UNKNOWN, drone_classify_ssid(NULL));
}

static void test_combined_verdict_and_t2_guard(void)
{
    uint8_t dji[6], bilian[6], rnd[6];
    bssid(dji, 0x60, 0x60, 0x1f);
    bssid(bilian, 0x28, 0xf3, 0x66);
    bssid(rnd, 0x00, 0x11, 0x22);

    /* T1 OUI alone is a drone. */
    TEST_ASSERT_EQUAL_INT(DRONE_OUI_T1, drone_classify_ap(dji, "whatever"));
    /* Cited SSID alone is a drone. */
    TEST_ASSERT_EQUAL_INT(DRONE_SSID, drone_classify_ap(rnd, "TELLO-123456"));
    /* T2 OUI with NO corroborating SSID must NOT fire (false-positive guard). */
    TEST_ASSERT_EQUAL_INT(DRONE_UNKNOWN, drone_classify_ap(bilian, "RandomIoT"));
    /* T2 OUI WITH a corroborating SSID does fire (as a SSID hit). */
    TEST_ASSERT_EQUAL_INT(DRONE_SSID, drone_classify_ap(bilian, "DISCO-001122"));
}

int main(int, char **)
{
    UNITY_BEGIN();
    RUN_TEST(test_oui_tier1);
    RUN_TEST(test_oui_tier2_and_unknown);
    RUN_TEST(test_ssid_patterns);
    RUN_TEST(test_combined_verdict_and_t2_guard);
    return UNITY_END();
}
