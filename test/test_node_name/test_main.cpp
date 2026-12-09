/* Native Unity tests for the node on-air name, c5_node/main/node_name.h,
 * shared by the C5 TRIDENT (c5_node/main/main.c) and GODZILLA (gz_yohoho.h):
 *   - "NODE-" + last two MAC bytes, upper-case hex, 9 chars,
 *   - a wired W5500 C5 (Node:Buoy) is "BUOY-" + the same,
 *   - fits posei_yohoho_t.name (12 bytes) with its NUL,
 *   - a NULL MAC gives "NODE-?", a short buffer stays NUL-terminated. */
#include <unity.h>
#include <string.h>
#include "../../c5_node/main/proto.h"
#include "../../c5_node/main/node_name.h"

void setUp(void) {}
void tearDown(void) {}

static void test_format(void)
{
    static const uint8_t mac[6] = { 0x24, 0x6F, 0x28, 0xAA, 0x59, 0x80 };
    char out[16];
    node_name_from_mac(out, sizeof out, mac);
    TEST_ASSERT_EQUAL_STRING("NODE-5980", out);
    TEST_ASSERT_EQUAL_UINT(NODE_NAME_LEN - 1, strlen(out));
}

static void test_buoy_format(void)
{
    static const uint8_t mac[6] = { 0x24, 0x6F, 0x28, 0xAA, 0x59, 0x80 };
    char out[16];
    buoy_name_from_mac(out, sizeof out, mac);
    TEST_ASSERT_EQUAL_STRING("BUOY-5980", out);
    TEST_ASSERT_EQUAL_UINT(NODE_NAME_LEN - 1, strlen(out));
    buoy_name_from_mac(out, sizeof out, NULL);
    TEST_ASSERT_EQUAL_STRING(BUOY_NAME_UNKNOWN, out);
}

static void test_upper_hex_and_zero_pad(void)
{
    static const uint8_t mac[6] = { 0, 0, 0, 0, 0x0a, 0xbc };
    char out[16];
    node_name_from_mac(out, sizeof out, mac);
    TEST_ASSERT_EQUAL_STRING("NODE-0ABC", out);
}

static void test_fits_yohoho_name(void)
{
    posei_yohoho_t h;
    TEST_ASSERT_TRUE(NODE_NAME_LEN <= sizeof h.name);
    static const uint8_t mac[6] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
    memset(&h, 0xAA, sizeof h);
    node_name_from_mac(h.name, sizeof h.name, mac);
    TEST_ASSERT_EQUAL_STRING("NODE-FFFF", h.name);
    buoy_name_from_mac(h.name, sizeof h.name, mac);
    TEST_ASSERT_EQUAL_STRING("BUOY-FFFF", h.name);
}

static void test_null_mac_and_short_buffer(void)
{
    char out[16];
    node_name_from_mac(out, sizeof out, NULL);
    TEST_ASSERT_EQUAL_STRING(NODE_NAME_UNKNOWN, out);

    static const uint8_t mac[6] = { 0, 0, 0, 0, 0x12, 0x34 };
    char tiny[5];
    node_name_from_mac(tiny, sizeof tiny, mac);
    TEST_ASSERT_EQUAL_STRING("NODE", tiny);
    node_name_from_mac(NULL, 8, mac);       /* no crash */
    node_name_from_mac(tiny, 0, mac);       /* no write */
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_format);
    RUN_TEST(test_buoy_format);
    RUN_TEST(test_upper_hex_and_zero_pad);
    RUN_TEST(test_fits_yohoho_name);
    RUN_TEST(test_null_mac_and_short_buffer);
    return UNITY_END();
}
