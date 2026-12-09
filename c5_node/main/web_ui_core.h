/*
 * web_ui_core.h — pure, host-testable helpers for the C5 node web UI.
 *
 * This file carries ONLY logic that has no ESP-IDF dependency: building the
 * status JSON, rendering the capability bitfield, and parsing/validating an
 * HTTP Basic auth header against a stored credential. Keeping it ESP-free lets
 * the native Unity suite (test/test_c5_web) exercise it on the host — the same
 * split that keeps proto.h host-testable while proto.c stays on-target.
 *
 * The device side (web_ui.c) owns everything that touches esp_http_server,
 * NVS, esp_netif and the ESP-NOW dispatch; it calls into here for the parts
 * that are just string/byte work.
 */
#ifndef WEB_UI_CORE_H
#define WEB_UI_CORE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Where the node's wall clock came from, for the status page. Heuristic (see
 * web_ui.c): a node-host with a live wired link is its own SNTP authority; a
 * link-less node with a valid clock was set by the mesh (CMD_TIMESET from the
 * S3); otherwise the clock is unset. */
typedef enum {
    C5_TIMESRC_NONE = 0,   /* clock not yet set                    */
    C5_TIMESRC_SNTP = 1,   /* set locally over Ethernet (SNTP)     */
    C5_TIMESRC_MESH = 2,   /* set by the S3 over ESP-NOW (TIMESET) */
} c5_timesrc_t;

/* A snapshot of node state the status endpoint serializes. Strings are
 * caller-owned, NUL-terminated; the core copies out, never retains. */
typedef struct {
    const char *name;         /* e.g. "NODE-3F7A"                       */
    const char *fw_version;   /* esp_app_desc version string           */
    uint32_t    uptime_s;
    uint32_t    heap_free;    /* bytes                                 */
    uint32_t    heap_min;     /* low-water bytes (0 if unknown)        */
    uint8_t     caps;         /* POSEI_CAP_* bitfield                  */
    bool        link_up;      /* wired Ethernet link                   */
    const char *ip;           /* dotted-quad, or "" when no IP         */
    bool        time_valid;   /* wall clock past the sanity epoch      */
    uint32_t    epoch;        /* UTC seconds (0 when !time_valid)      */
    c5_timesrc_t time_source;
    uint8_t      peer_count;  /* ESP-NOW peers (excludes broadcast)    */
    bool         auth_set;    /* a web password is configured          */
} c5_status_t;

/* Render st as a JSON object into buf (always NUL-terminated when cap>0).
 * Returns the number of bytes written (excluding the NUL), or 0 if buf is too
 * small / cap is 0. Deterministic key order so the native test can pin it. */
size_t c5_webcore_status_json(const c5_status_t *st, char *buf, size_t cap);

/* Render a POSEI_CAP_* bitfield as a JSON array of short tags, e.g.
 * ["wifi24","wifi5","ble","154","eth"]. Writes into buf (NUL-terminated).
 * Returns bytes written (excluding NUL), or 0 on overflow. Shared by the
 * status serializer; exposed for direct testing. */
size_t c5_webcore_caps_json(uint8_t caps, char *buf, size_t cap);

/* Decode a standard base64 string (no newlines) into out. Returns the number
 * of decoded bytes, or -1 on a malformed input or if out_cap is too small.
 * Does NOT NUL-terminate. Rejects embedded '=' except as valid tail padding. */
int c5_webcore_b64decode(const char *in, size_t in_len,
                         uint8_t *out, size_t out_cap);

/* Validate an HTTP "Authorization" header value against a stored user/pass.
 *
 *   auth_header : the raw header value, e.g. "Basic dXNlcjpwYXNz" (may be NULL)
 *   want_user   : the configured username (NUL-terminated)
 *   want_pass   : the configured password (NUL-terminated)
 *
 * Returns true only when the header is a well-formed Basic credential whose
 * decoded "user:pass" matches want_user/want_pass exactly. The user:pass split
 * is on the FIRST ':' so a password may itself contain ':'. Comparison is a
 * constant-time-ish full scan (no early-out on the first mismatching byte) to
 * avoid leaking the password length/prefix via timing. */
bool c5_webcore_check_basic(const char *auth_header,
                            const char *want_user,
                            const char *want_pass);

#ifdef __cplusplus
}
#endif

#endif /* WEB_UI_CORE_H */
