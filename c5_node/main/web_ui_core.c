/*
 * web_ui_core.c — see web_ui_core.h. Pure C, no ESP-IDF includes, so the
 * native Unity suite runs it on the host.
 */
#include "web_ui_core.h"
#include "proto.h"      /* POSEI_CAP_* only (pure header) */

#include <string.h>
#include <stdio.h>

/* ---- capability tags ---- */

size_t c5_webcore_caps_json(uint8_t caps, char *buf, size_t cap)
{
    static const struct { uint8_t bit; const char *tag; } MAP[] = {
        { POSEI_CAP_WIFI24, "wifi24" },
        { POSEI_CAP_WIFI5,  "wifi5"  },
        { POSEI_CAP_BLE,    "ble"    },
        { POSEI_CAP_154,    "154"    },
        { POSEI_CAP_SUBGHZ, "subghz" },
        { POSEI_CAP_NFC,    "nfc"    },
        { POSEI_CAP_TXARM,  "txarm"  },
        { POSEI_CAP_ETH,    "eth"    },
    };
    if (cap == 0) return 0;
    size_t n = 0;
    int wrote = snprintf(buf, cap, "[");
    if (wrote < 0 || (size_t)wrote >= cap) { buf[0] = '\0'; return 0; }
    n = (size_t)wrote;

    bool first = true;
    for (size_t i = 0; i < sizeof(MAP) / sizeof(MAP[0]); i++) {
        if (!(caps & MAP[i].bit)) continue;
        wrote = snprintf(buf + n, cap - n, "%s\"%s\"", first ? "" : ",", MAP[i].tag);
        if (wrote < 0 || (size_t)wrote >= cap - n) { buf[0] = '\0'; return 0; }
        n += (size_t)wrote;
        first = false;
    }
    wrote = snprintf(buf + n, cap - n, "]");
    if (wrote < 0 || (size_t)wrote >= cap - n) { buf[0] = '\0'; return 0; }
    n += (size_t)wrote;
    return n;
}

/* ---- status JSON ---- */

static const char *timesrc_tag(c5_timesrc_t s)
{
    switch (s) {
    case C5_TIMESRC_SNTP: return "sntp";
    case C5_TIMESRC_MESH: return "mesh";
    default:              return "none";
    }
}

size_t c5_webcore_status_json(const c5_status_t *st, char *buf, size_t cap)
{
    if (!st || cap == 0) { if (cap) buf[0] = '\0'; return 0; }

    char caps_arr[96];
    if (c5_webcore_caps_json(st->caps, caps_arr, sizeof(caps_arr)) == 0)
        strcpy(caps_arr, "[]");

    /* Deterministic key order (the native test pins the first keys). */
    int wrote = snprintf(buf, cap,
        "{"
        "\"name\":\"%s\","
        "\"fw\":\"%s\","
        "\"uptime_s\":%u,"
        "\"heap_free\":%u,"
        "\"heap_min\":%u,"
        "\"link\":%s,"
        "\"ip\":\"%s\","
        "\"time_valid\":%s,"
        "\"epoch\":%u,"
        "\"time_source\":\"%s\","
        "\"peers\":%u,"
        "\"auth_set\":%s,"
        "\"caps\":%s"
        "}",
        st->name ? st->name : "",
        st->fw_version ? st->fw_version : "",
        (unsigned)st->uptime_s,
        (unsigned)st->heap_free,
        (unsigned)st->heap_min,
        st->link_up ? "true" : "false",
        st->ip ? st->ip : "",
        st->time_valid ? "true" : "false",
        (unsigned)st->epoch,
        timesrc_tag(st->time_source),
        (unsigned)st->peer_count,
        st->auth_set ? "true" : "false",
        caps_arr);

    if (wrote < 0 || (size_t)wrote >= cap) { buf[0] = '\0'; return 0; }
    return (size_t)wrote;
}

/* ---- base64 ---- */

static int b64val(char c)
{
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return -1;
}

int c5_webcore_b64decode(const char *in, size_t in_len,
                         uint8_t *out, size_t out_cap)
{
    if (!in) return -1;
    /* Standard base64 comes in groups of 4. Reject anything else. */
    if (in_len == 0 || (in_len % 4) != 0) return -1;

    size_t pad = 0;
    if (in[in_len - 1] == '=') pad++;
    if (in_len >= 2 && in[in_len - 2] == '=') pad++;
    if (pad > 2) return -1;

    size_t out_len = (in_len / 4) * 3 - pad;
    if (out_len > out_cap) return -1;

    size_t oi = 0;
    for (size_t i = 0; i < in_len; i += 4) {
        int a = b64val(in[i]);
        int b = b64val(in[i + 1]);
        /* Padding is only legal in the final quartet's last two slots. */
        bool last = (i + 4 == in_len);
        int c = (in[i + 2] == '=' && last) ? -2 : b64val(in[i + 2]);
        int d = (in[i + 3] == '=' && last) ? -2 : b64val(in[i + 3]);
        if (a < 0 || b < 0) return -1;
        if (c == -1 || d == -1) return -1;          /* stray non-b64 char */
        if (c == -2 && d != -2) return -1;           /* "xy=z" malformed   */

        uint32_t v = ((uint32_t)a << 18) | ((uint32_t)b << 12);
        if (c >= 0) v |= (uint32_t)c << 6;
        if (d >= 0) v |= (uint32_t)d;

        if (oi < out_len) out[oi++] = (v >> 16) & 0xFF;
        if (c >= 0 && oi < out_len) out[oi++] = (v >> 8) & 0xFF;
        if (d >= 0 && oi < out_len) out[oi++] = v & 0xFF;
    }
    return (int)oi;
}

/* ---- HTTP Basic ---- */

/* Length-independent equality: scans the full max(a,b) span so the time taken
 * does not reveal where the first mismatch is or how long the secret is. */
static bool ct_streq(const char *a, const char *b)
{
    size_t la = strlen(a), lb = strlen(b);
    size_t n = la > lb ? la : lb;
    unsigned diff = (unsigned)(la ^ lb);
    for (size_t i = 0; i < n; i++) {
        unsigned char ca = (i < la) ? (unsigned char)a[i] : 0;
        unsigned char cb = (i < lb) ? (unsigned char)b[i] : 0;
        diff |= (unsigned)(ca ^ cb);
    }
    return diff == 0;
}

bool c5_webcore_check_basic(const char *auth_header,
                            const char *want_user,
                            const char *want_pass)
{
    if (!auth_header || !want_user || !want_pass) return false;

    /* Skip optional leading spaces, then require the "Basic " scheme. */
    const char *p = auth_header;
    while (*p == ' ') p++;
    const char *scheme = "Basic ";
    size_t slen = strlen(scheme);
    if (strncmp(p, scheme, slen) != 0) return false;
    p += slen;
    while (*p == ' ') p++;

    size_t b64len = strlen(p);
    /* Trim trailing CR/LF/space the header value may carry. */
    while (b64len > 0 && (p[b64len - 1] == '\r' || p[b64len - 1] == '\n' ||
                          p[b64len - 1] == ' '))
        b64len--;
    if (b64len == 0) return false;

    uint8_t dec[256];
    int n = c5_webcore_b64decode(p, b64len, dec, sizeof(dec) - 1);
    if (n < 0) return false;
    dec[n] = '\0';

    /* Split on the FIRST ':' so a password may contain ':'. */
    char *decs = (char *)dec;
    char *colon = strchr(decs, ':');
    if (!colon) return false;
    *colon = '\0';
    const char *got_user = decs;
    const char *got_pass = colon + 1;

    bool ok_user = ct_streq(got_user, want_user);
    bool ok_pass = ct_streq(got_pass, want_pass);
    return ok_user && ok_pass;
}
