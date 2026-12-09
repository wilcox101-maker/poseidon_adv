/* Native Unity tests for the C5 node web-UI pure core (web_ui_core.c).
 *
 * The device side (web_ui.c) is all esp_http_server / NVS / esp_netif and only
 * runs on hardware. The testable logic — status JSON shape, capability-tag
 * rendering, base64 decode, and HTTP Basic validation — lives in web_ui_core.c
 * with no ESP dependency, exactly so it can be pinned here. These guard the
 * things a silent edit could break without the bench noticing: the status
 * contract the page's JS reads, and the auth check that is the ONLY thing
 * standing between the wired LAN and the node's command surface.
 *
 * web_ui_core.c is #included (not linked) so it compiles into this TU; it pulls
 * in proto.h only (pure), same pattern as test_proto. */
#include <unity.h>
#include <string.h>
#include "../../c5_node/main/web_ui_core.c"

void setUp(void) {}
void tearDown(void) {}

/* ---- capability tags ---- */

static void test_caps_json(void)
{
    char b[96];
    /* C5 base caps + ETH. */
    uint8_t caps = POSEI_CAP_WIFI24 | POSEI_CAP_WIFI5 | POSEI_CAP_BLE |
                   POSEI_CAP_154 | POSEI_CAP_ETH;
    c5_webcore_caps_json(caps, b, sizeof(b));
    TEST_ASSERT_EQUAL_STRING("[\"wifi24\",\"wifi5\",\"ble\",\"154\",\"eth\"]", b);

    c5_webcore_caps_json(0, b, sizeof(b));
    TEST_ASSERT_EQUAL_STRING("[]", b);
}

/* ---- status JSON ---- */

static void test_status_json_shape(void)
{
    c5_status_t st = {};
    st.name = "NODE-3F7A";
    st.fw_version = "v0.9.3";
    st.uptime_s = 3661;
    st.heap_free = 123456;
    st.heap_min = 65536;
    st.caps = POSEI_CAP_WIFI24 | POSEI_CAP_WIFI5 | POSEI_CAP_ETH;
    st.link_up = true;
    st.ip = "192.168.1.50";
    st.time_valid = true;
    st.epoch = 1765000000u;
    st.time_source = C5_TIMESRC_SNTP;
    st.peer_count = 2;
    st.auth_set = false;

    char b[640];
    size_t n = c5_webcore_status_json(&st, b, sizeof(b));
    TEST_ASSERT_TRUE(n > 0);
    TEST_ASSERT_EQUAL_UINT(n, strlen(b));

    /* Keys the page's JS depends on. */
    TEST_ASSERT_NOT_NULL(strstr(b, "\"name\":\"NODE-3F7A\""));
    TEST_ASSERT_NOT_NULL(strstr(b, "\"fw\":\"v0.9.3\""));
    TEST_ASSERT_NOT_NULL(strstr(b, "\"uptime_s\":3661"));
    TEST_ASSERT_NOT_NULL(strstr(b, "\"link\":true"));
    TEST_ASSERT_NOT_NULL(strstr(b, "\"ip\":\"192.168.1.50\""));
    TEST_ASSERT_NOT_NULL(strstr(b, "\"time_source\":\"sntp\""));
    TEST_ASSERT_NOT_NULL(strstr(b, "\"peers\":2"));
    TEST_ASSERT_NOT_NULL(strstr(b, "\"auth_set\":false"));
    TEST_ASSERT_NOT_NULL(strstr(b, "\"caps\":[\"wifi24\",\"wifi5\",\"eth\"]"));
    /* Well-formed object. */
    TEST_ASSERT_EQUAL_CHAR('{', b[0]);
    TEST_ASSERT_EQUAL_CHAR('}', b[n - 1]);
}

static void test_status_time_sources(void)
{
    c5_status_t st = {};
    st.name = "N"; st.fw_version = "f"; st.ip = "";
    st.time_valid = false; st.time_source = C5_TIMESRC_NONE;
    char b[640];
    c5_webcore_status_json(&st, b, sizeof(b));
    TEST_ASSERT_NOT_NULL(strstr(b, "\"time_source\":\"none\""));
    TEST_ASSERT_NOT_NULL(strstr(b, "\"time_valid\":false"));

    st.time_source = C5_TIMESRC_MESH;
    c5_webcore_status_json(&st, b, sizeof(b));
    TEST_ASSERT_NOT_NULL(strstr(b, "\"time_source\":\"mesh\""));
}

static void test_status_tiny_buffer(void)
{
    c5_status_t st = {};
    st.name = "N"; st.fw_version = "f"; st.ip = "";
    char b[8];
    TEST_ASSERT_EQUAL_UINT(0, c5_webcore_status_json(&st, b, sizeof(b)));
    TEST_ASSERT_EQUAL_CHAR('\0', b[0]);   /* never leaves a half-written buffer */
}

/* ---- base64 ---- */

static void test_b64_basic(void)
{
    uint8_t out[64];
    int n = c5_webcore_b64decode("YWRtaW46c2VjcmV0", 16, out, sizeof(out)); /* admin:secret */
    TEST_ASSERT_EQUAL_INT(12, n);
    TEST_ASSERT_EQUAL_INT(0, memcmp(out, "admin:secret", 12));

    n = c5_webcore_b64decode("Zg==", 4, out, sizeof(out));   /* "f" */
    TEST_ASSERT_EQUAL_INT(1, n);
    TEST_ASSERT_EQUAL_CHAR('f', out[0]);

    n = c5_webcore_b64decode("Zm8=", 4, out, sizeof(out));   /* "fo" */
    TEST_ASSERT_EQUAL_INT(2, n);
    TEST_ASSERT_EQUAL_INT(0, memcmp(out, "fo", 2));
}

static void test_b64_rejects_malformed(void)
{
    uint8_t out[64];
    TEST_ASSERT_EQUAL_INT(-1, c5_webcore_b64decode("abc", 3, out, sizeof(out)));   /* not %4 */
    TEST_ASSERT_EQUAL_INT(-1, c5_webcore_b64decode("ab*=", 4, out, sizeof(out)));  /* bad char */
    TEST_ASSERT_EQUAL_INT(-1, c5_webcore_b64decode("", 0, out, sizeof(out)));      /* empty */
    TEST_ASSERT_EQUAL_INT(-1, c5_webcore_b64decode("YWRtaW46c2VjcmV0", 16, out, 4)); /* no room */
}

/* ---- HTTP Basic ---- */

static void test_basic_accepts_match(void)
{
    /* base64("admin:secret") = YWRtaW46c2VjcmV0 */
    TEST_ASSERT_TRUE(c5_webcore_check_basic("Basic YWRtaW46c2VjcmV0", "admin", "secret"));
    /* leading space + case-correct scheme still fine */
    TEST_ASSERT_TRUE(c5_webcore_check_basic("  Basic YWRtaW46c2VjcmV0", "admin", "secret"));
}

static void test_basic_rejects(void)
{
    TEST_ASSERT_FALSE(c5_webcore_check_basic("Basic YWRtaW46c2VjcmV0", "admin", "wrong"));
    TEST_ASSERT_FALSE(c5_webcore_check_basic("Basic YWRtaW46c2VjcmV0", "root", "secret"));
    TEST_ASSERT_FALSE(c5_webcore_check_basic(NULL, "admin", "secret"));
    TEST_ASSERT_FALSE(c5_webcore_check_basic("Bearer xyz", "admin", "secret"));
    TEST_ASSERT_FALSE(c5_webcore_check_basic("Basic ", "admin", "secret"));
    TEST_ASSERT_FALSE(c5_webcore_check_basic("Basic bm9jb2xvbg==", "admin", "secret")); /* "nocolon" */
}

static void test_basic_password_with_colon(void)
{
    /* base64("admin:a:b:c") = YWRtaW46YTpiOmM= — split on FIRST colon. */
    TEST_ASSERT_TRUE(c5_webcore_check_basic("Basic YWRtaW46YTpiOmM=", "admin", "a:b:c"));
    TEST_ASSERT_FALSE(c5_webcore_check_basic("Basic YWRtaW46YTpiOmM=", "admin", "a:b"));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_caps_json);
    RUN_TEST(test_status_json_shape);
    RUN_TEST(test_status_time_sources);
    RUN_TEST(test_status_tiny_buffer);
    RUN_TEST(test_b64_basic);
    RUN_TEST(test_b64_rejects_malformed);
    RUN_TEST(test_basic_accepts_match);
    RUN_TEST(test_basic_rejects);
    RUN_TEST(test_basic_password_with_colon);
    return UNITY_END();
}
