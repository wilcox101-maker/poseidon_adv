/*
 * web_ui.c — onboard HTTP status/control UI for the C5 (TRIDENT) node.
 * See web_ui.h for the security posture. Compiled always; linked into the
 * image only when C5_WEB_UI is 1 (everything below is under that guard, and
 * the data it references is --gc-sections'd out otherwise).
 */
#include "web_ui.h"

#if C5_WEB_UI

#include <string.h>
#include <stdlib.h>
#include <time.h>

#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_app_desc.h"
#include "esp_system.h"
#include "esp_now.h"
#include "nvs.h"
#include "nvs_flash.h"

#include "lwip/sockets.h"

#include "proto.h"
#include "c5_dispatch.h"
#include "web_ui_core.h"
#include "node_host_eth.h"

static const char *TAG = "web_ui";

/* Clock is "real" once past this (matches node_host_eth's sanity epoch). */
#define WEB_MIN_VALID_EPOCH 1700000000

/* Embedded gzipped single page (see main/CMakeLists.txt + main/web/index.html). */
extern const uint8_t index_html_gz_start[] asm("_binary_index_html_gz_start");
extern const uint8_t index_html_gz_end[]   asm("_binary_index_html_gz_end");

static httpd_handle_t s_server = NULL;
static uint16_t s_web_seq = 0x8000;   /* web-issued seq space, distinct-ish from S3 */

/* ---- credentials (NVS namespace "webui", keys "user"/"pass") ---------------
 * No password stored → the UI is OPEN (and says so). This makes enabling auth a
 * pure config write, no reflash. */
#define WEB_NVS_NS   "webui"
#define WEB_CRED_MAX 64

static bool load_cred(char *user, size_t user_cap, char *pass, size_t pass_cap)
{
    user[0] = '\0';
    pass[0] = '\0';
    nvs_handle_t h;
    if (nvs_open(WEB_NVS_NS, NVS_READONLY, &h) != ESP_OK) return false;
    size_t ul = user_cap, pl = pass_cap;
    nvs_get_str(h, "user", user, &ul);   /* best-effort; stays "" if absent */
    esp_err_t pe = nvs_get_str(h, "pass", pass, &pl);
    nvs_close(h);
    /* Default the username when only a password is set. */
    if (pass[0] != '\0' && user[0] == '\0') {
        strncpy(user, "admin", user_cap - 1);
        user[user_cap - 1] = '\0';
    }
    return (pe == ESP_OK && pass[0] != '\0');
}

static bool auth_is_set(void)
{
    char u[WEB_CRED_MAX], p[WEB_CRED_MAX];
    return load_cred(u, sizeof(u), p, sizeof(p));
}

/* Returns true if the request may proceed. When a password is set and the
 * Authorization header is missing/wrong, emits a 401 and returns false. */
static bool auth_ok(httpd_req_t *req)
{
    char user[WEB_CRED_MAX], pass[WEB_CRED_MAX];
    if (!load_cred(user, sizeof(user), pass, sizeof(pass)))
        return true;   /* open node */

    char hdr[256];
    bool have = httpd_req_get_hdr_value_str(req, "Authorization", hdr, sizeof(hdr)) == ESP_OK;
    if (have && c5_webcore_check_basic(hdr, user, pass))
        return true;

    httpd_resp_set_status(req, "401 Unauthorized");
    httpd_resp_set_hdr(req, "WWW-Authenticate", "Basic realm=\"TRIDENT\"");
    httpd_resp_set_type(req, "application/json");
    httpd_resp_sendstr(req, "{\"error\":\"auth required\"}");
    return false;
}

/* ---- eth-only guard --------------------------------------------------------
 * The server listens on 0.0.0.0, so a client reaching it over the transient
 * offensive SoftAP (192.168.4.x) would otherwise hit this control plane. We
 * read the socket's LOCAL address (the interface IP the client connected to)
 * and require it to equal the wired Ethernet IP. */
static bool on_eth(httpd_req_t *req)
{
    esp_netif_t *eth = node_host_eth_netif();
    if (!eth) return false;
    esp_netif_ip_info_t ipi;
    if (esp_netif_get_ip_info(eth, &ipi) != ESP_OK || ipi.ip.addr == 0)
        return false;

    int fd = httpd_req_to_sockfd(req);
    if (fd < 0) return false;
    struct sockaddr_in6 local;           /* big enough for v4-mapped too */
    socklen_t ll = sizeof(local);
    if (getsockname(fd, (struct sockaddr *)&local, &ll) != 0) return false;

    uint32_t local_v4 = 0;
    if (((struct sockaddr *)&local)->sa_family == AF_INET) {
        local_v4 = ((struct sockaddr_in *)&local)->sin_addr.s_addr;
    } else if (((struct sockaddr *)&local)->sa_family == AF_INET6) {
        /* IPv4-mapped ::ffff:a.b.c.d — last 4 bytes are the v4 address. */
        const uint8_t *a = local.sin6_addr.s6_addr;
        memcpy(&local_v4, a + 12, 4);
    }
    return local_v4 != 0 && local_v4 == ipi.ip.addr;
}

static bool guard(httpd_req_t *req)
{
    if (!on_eth(req)) {
        httpd_resp_set_status(req, "403 Forbidden");
        httpd_resp_set_type(req, "application/json");
        httpd_resp_sendstr(req, "{\"error\":\"wired interface only\"}");
        return false;
    }
    return auth_ok(req);
}

/* ---- handlers ---- */

static esp_err_t root_get(httpd_req_t *req)
{
    if (!guard(req)) return ESP_OK;
    httpd_resp_set_type(req, "text/html");
    httpd_resp_set_hdr(req, "Content-Encoding", "gzip");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    const size_t len = index_html_gz_end - index_html_gz_start;
    httpd_resp_send(req, (const char *)index_html_gz_start, len);
    return ESP_OK;
}

static c5_timesrc_t time_source_now(bool link_up, bool time_valid)
{
    if (!time_valid) return C5_TIMESRC_NONE;
    /* A node-host with a live wired link is its own SNTP authority; a valid
     * clock without a link came from the S3 (CMD_TIMESET). */
    return link_up ? C5_TIMESRC_SNTP : C5_TIMESRC_MESH;
}

static uint8_t peer_count(void)
{
    esp_now_peer_num_t n = { 0 };
    if (esp_now_get_peer_num(&n) != ESP_OK) return 0;
    /* total_num counts broadcast too; report real peers (clamp at 0). */
    int real = n.total_num - 1;
    return real < 0 ? 0 : (uint8_t)(real > 255 ? 255 : real);
}

static esp_err_t status_get(httpd_req_t *req)
{
    if (!guard(req)) return ESP_OK;

    char ipbuf[16] = "";
    esp_netif_t *eth = node_host_eth_netif();
    esp_netif_ip_info_t ipi = { 0 };
    bool link = node_host_eth_link_up();
    if (eth && esp_netif_get_ip_info(eth, &ipi) == ESP_OK && ipi.ip.addr) {
        esp_ip4addr_ntoa(&ipi.ip, ipbuf, sizeof(ipbuf));
    }

    time_t now = time(NULL);
    bool tvalid = now > WEB_MIN_VALID_EPOCH;

    const esp_app_desc_t *app = esp_app_get_description();

    c5_status_t st = {
        .name        = c5_node_name(),
        .fw_version  = app ? app->version : "?",
        .uptime_s    = (uint32_t)(esp_timer_get_time() / 1000000),
        .heap_free   = esp_get_free_heap_size(),
        .heap_min    = esp_get_minimum_free_heap_size(),
        .caps        = c5_caps(),
        .link_up     = link,
        .ip          = ipbuf,
        .time_valid  = tvalid,
        .epoch       = tvalid ? (uint32_t)now : 0,
        .time_source = time_source_now(link, tvalid),
        .peer_count  = peer_count(),
        .auth_set    = auth_is_set(),
    };

    char json[640];
    size_t n = c5_webcore_status_json(&st, json, sizeof(json));
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    httpd_resp_send(req, json, n);
    return ESP_OK;
}

/* Pull one unsigned int from the request's URL query (?key=NN). */
static uint32_t q_u32(const char *q, const char *key, uint32_t def)
{
    char v[24];
    if (q && httpd_query_key_value(q, key, v, sizeof(v)) == ESP_OK)
        return (uint32_t)strtoul(v, NULL, 10);
    return def;
}

/* Parse ?key=aa:bb:cc:dd:ee:ff into out[6]. Returns true on a full match. */
static bool q_mac(const char *q, const char *key, uint8_t out[6])
{
    char v[32];
    if (!q || httpd_query_key_value(q, key, v, sizeof(v)) != ESP_OK) return false;
    unsigned b[6];
    if (sscanf(v, "%x:%x:%x:%x:%x:%x", &b[0],&b[1],&b[2],&b[3],&b[4],&b[5]) != 6)
        return false;
    for (int i = 0; i < 6; i++) out[i] = (uint8_t)b[i];
    return true;
}

static void q_str(const char *q, const char *key, char *out, size_t cap)
{
    out[0] = '\0';
    if (q) httpd_query_key_value(q, key, out, cap);   /* URL-decodes for us */
}

/* Build + dispatch. Fills the header, lets `fill` populate the payload, then
 * runs the SAME c5_dispatch the ESP-NOW path uses. Response is streamed by the
 * handler over ESP-NOW to the last controller (or broadcast). */
static esp_err_t issue(httpd_req_t *req, uint8_t type,
                       const void *payload, uint16_t plen)
{
    if (plen > POSEI_PAYLOAD_MAX) plen = POSEI_PAYLOAD_MAX;
    posei_msg_t m;
    proto_init_msg(&m, type);
    m.seq = s_web_seq++;
    if (plen && payload) memcpy(m.payload, payload, plen);
    m.payload_len = plen;

    uint8_t dst[6];
    if (!c5_last_controller(dst)) memset(dst, 0xFF, 6);   /* broadcast fallback */

    c5_dispatch(dst, &m);

    char out[96];
    int n = snprintf(out, sizeof(out),
                     "{\"ok\":true,\"type\":%u,\"seq\":%u}", type, m.seq);
    httpd_resp_set_type(req, "application/json");
    httpd_resp_send(req, out, n);
    return ESP_OK;
}

static esp_err_t bad(httpd_req_t *req, const char *why)
{
    httpd_resp_set_status(req, "400 Bad Request");
    httpd_resp_set_type(req, "application/json");
    char out[96];
    int n = snprintf(out, sizeof(out), "{\"ok\":false,\"error\":\"%s\"}", why);
    httpd_resp_send(req, out, n);
    return ESP_OK;
}

/* POST /api/cmd?type=NN&... — control surface. Parameters ride the URL query
 * so no JSON parser or body read is needed. The command set mirrors the
 * node's ESP-NOW handlers; it is reached only past the eth-only + auth guard. */
static esp_err_t cmd_post(httpd_req_t *req)
{
    if (!guard(req)) return ESP_OK;

    char q[256];
    q[0] = '\0';
    size_t qlen = httpd_req_get_url_query_len(req) + 1;
    if (qlen > 1 && qlen <= sizeof(q))
        httpd_req_get_url_query_str(req, q, qlen);

    uint32_t type = q_u32(q, "type", 0);
    uint32_t dur  = q_u32(q, "dur", 0);
    uint32_t ch   = q_u32(q, "ch", 0);

    switch (type) {
    case POSEI_TYPE_CMD_PING:
    case POSEI_TYPE_CMD_STOP:
    case POSEI_TYPE_CMD_TIMESET: {
        if (type == POSEI_TYPE_CMD_TIMESET) {
            time_t now = time(NULL);
            if (now <= WEB_MIN_VALID_EPOCH) return bad(req, "clock not set");
            posei_timeset_t ts = { .epoch = (uint32_t)now, .tz_offset_min = 0 };
            return issue(req, type, &ts, sizeof(ts));
        }
        return issue(req, (uint8_t)type, NULL, 0);
    }
    case POSEI_TYPE_CMD_SCAN_2G:
    case POSEI_TYPE_CMD_SCAN_5G: {
        posei_scan_req_t r = { .duration_ms = (uint16_t)(dur ? dur : 150) };
        return issue(req, (uint8_t)type, &r, sizeof(r));
    }
    case POSEI_TYPE_CMD_SCAN_ZB: {
        uint8_t c = (uint8_t)q_u32(q, "ch", 0xFF);   /* 0xFF = hop all channels */
        return issue(req, (uint8_t)type, &c, 1);
    }
    case POSEI_TYPE_CMD_SPECTRUM: {
        posei_spectrum_req_t r = { .duration_ms = (uint16_t)dur };
        return issue(req, (uint8_t)type, &r, sizeof(r));
    }
    case POSEI_TYPE_CMD_PROBE_SNIFF: {
        posei_probe_sniff_req_t r = { .channel = (uint8_t)ch, .duration_ms = (uint16_t)dur };
        return issue(req, (uint8_t)type, &r, sizeof(r));
    }
    case POSEI_TYPE_CMD_DEAUTH_DETECT: {
        posei_deauth_detect_req_t r = { .channel = (uint8_t)ch, .duration_ms = (uint16_t)dur };
        return issue(req, (uint8_t)type, &r, sizeof(r));
    }
    case POSEI_TYPE_CMD_CLIENTS_HUNT:
    case POSEI_TYPE_CMD_CLIENTS_AP: {
        posei_clients_req_t r = { 0 };
        q_mac(q, "bssid", r.target_bssid);
        r.channel     = (uint8_t)ch;
        r.duration_ms = (uint16_t)dur;
        r.hop_all     = (uint8_t)q_u32(q, "hop", type == POSEI_TYPE_CMD_CLIENTS_HUNT ? 1 : 0);
        return issue(req, (uint8_t)type, &r, sizeof(r));
    }
    case POSEI_TYPE_CMD_DEAUTH: {
        posei_deauth_req_t r = { 0 };
        bool have = q_mac(q, "bssid", r.bssid);
        r.channel    = (uint8_t)ch;
        r.bcast_all  = (uint8_t)q_u32(q, "bcast", have ? 0 : 1);
        r.duration_ms = (uint16_t)(dur ? dur : 5000);
        return issue(req, (uint8_t)type, &r, sizeof(r));
    }
    case POSEI_TYPE_CMD_BEACON_SPAM: {
        posei_beacon_spam_req_t r = { 0 };
        r.channel     = (uint8_t)(ch ? ch : 36);
        r.duration_ms = (uint16_t)dur;
        r.mode        = (uint8_t)q_u32(q, "mode", 0);   /* 0=memes 1=rickroll */
        r.ssid_n      = 0;                              /* caller SSIDs: see note */
        return issue(req, (uint8_t)type, &r, sizeof(r));
    }
    case POSEI_TYPE_CMD_CIW: {
        posei_ciw_req_t r = { 0 };
        r.channel     = (uint8_t)(ch ? ch : 36);
        r.duration_ms = (uint16_t)dur;
        r.category    = (uint8_t)q_u32(q, "cat", 0);
        r.interval_ms = (uint16_t)q_u32(q, "iv", 500);
        return issue(req, (uint8_t)type, &r, sizeof(r));
    }
    case POSEI_TYPE_CMD_KARMA: {
        posei_karma_req_t r = { .channel = (uint8_t)(ch ? ch : 1), .duration_ms = (uint16_t)dur };
        return issue(req, (uint8_t)type, &r, sizeof(r));
    }
    case POSEI_TYPE_CMD_APCLONE: {
        posei_apclone_req_t r = { 0 };
        r.channel = (uint8_t)(ch ? ch : 1);
        q_str(q, "ssid", r.ssid, sizeof(r.ssid));
        if (r.ssid[0] == '\0') return bad(req, "ssid required");
        r.open = (uint8_t)q_u32(q, "open", 1);
        q_str(q, "pass", r.pass, sizeof(r.pass));
        return issue(req, (uint8_t)type, &r, sizeof(r));
    }
    default:
        return bad(req, "unknown type");
    }
}

bool web_ui_start(void)
{
    if (s_server) return true;
    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.server_port   = 80;
    cfg.max_uri_handlers = 8;
    cfg.lru_purge_enable = true;
    /* issue() puts a ~1 KB posei_msg_t on the handler stack; give headroom
     * over the 4 KB default. */
    cfg.stack_size = 6144;
    /* The eth-only guard runs per-request; listening on 0.0.0.0 is fine. */
    if (httpd_start(&s_server, &cfg) != ESP_OK) {
        ESP_LOGE(TAG, "httpd_start failed");
        s_server = NULL;
        return false;
    }
    httpd_uri_t root   = { .uri = "/",          .method = HTTP_GET,  .handler = root_get   };
    httpd_uri_t status = { .uri = "/api/status",.method = HTTP_GET,  .handler = status_get };
    httpd_uri_t cmd    = { .uri = "/api/cmd",   .method = HTTP_POST, .handler = cmd_post   };
    httpd_register_uri_handler(s_server, &root);
    httpd_register_uri_handler(s_server, &status);
    httpd_register_uri_handler(s_server, &cmd);
    ESP_LOGI(TAG, "web UI up on :80 (wired-only; auth %s)",
             auth_is_set() ? "set" : "NOT set");
    return true;
}

#else  /* !C5_WEB_UI */

bool web_ui_start(void) { return false; }

#endif /* C5_WEB_UI */
