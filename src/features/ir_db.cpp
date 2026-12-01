/*
 * ir_db — Flipper-Zero .ir file library support (roadmap A2). See ir_db.h.
 *
 * Transmit (ir_db_send) is ungated, consistent with the rest of the IR
 * subsystem (TV-B-Gone, Remote, Clone, pranks). The former TX-ARM master
 * switch was removed in #160; Authorized use only still binds every
 * transmission. Browsing (list_*) is passive and never touches the radio.
 */
#include "app.h"
#include "ir_db.h"
#include "ir_clone.h"          /* blast_raw() — shared IR LED bit-banger */
#include "../sd_helper.h"      /* SD_IR_DB_DIR, sd_mount()                */
#include <SD.h>
#include <string.h>
#include <strings.h>
#include <stdlib.h>

/* Max raw durations per signal. Flipper raw captures sit well under this;
 * longer signals are truncated (still a valid, if clipped, burst). 768 x 2B
 * = 1.5 KB static — negligible on the no-PSRAM FN8 host, and avoids a large
 * stack frame on loopTask. ir_db_send() is single-threaded (UI context). */
#define IR_DB_RAW_MAX 768
static uint16_t s_raw[IR_DB_RAW_MAX + 2];

/* ---- small SD text helpers ------------------------------------------- */

static inline int rd1(File &f) { return f.available() ? f.read() : -1; }

/* Read one line's key. Returns 1 if the line is "key:<value>" and leaves
 * the file at the first char of the value; 0 for a line with no colon
 * (e.g. the "#" separator), file left at the next line; -1 at EOF. */
static int read_key(File &f, char *key, size_t ksz)
{
    int c = rd1(f);
    while (c == '\r' || c == '\n') c = rd1(f);   /* skip blank lines */
    if (c < 0) return -1;
    size_t ki = 0;
    while (c >= 0 && c != '\n' && c != '\r') {
        if (c == ':') {
            key[ki < ksz ? ki : ksz - 1] = '\0';
            int n = rd1(f);                       /* eat one separator space */
            if (n >= 0 && n != ' ') f.seek(f.position() - 1);
            return 1;
        }
        if (ki < ksz - 1) key[ki++] = (char)c;
        c = rd1(f);
    }
    key[ki < ksz ? ki : ksz - 1] = '\0';
    return 0;
}

/* Read a value up to end-of-line into val[] (bounded). */
static void read_value(File &f, char *val, size_t vsz)
{
    size_t vi = 0; int c;
    while ((c = rd1(f)) >= 0 && c != '\n' && c != '\r') {
        if (vi < vsz - 1) val[vi++] = (char)c;
    }
    val[vi] = '\0';
}

/* Discard the rest of the current line. */
static void skip_to_eol(File &f) { int c; while ((c = rd1(f)) >= 0 && c != '\n') {} }

/* Parse a Flipper `data:` line (space-separated µs) directly into s_raw,
 * clamping to uint16_t. Returns the number of durations captured. */
static int parse_raw(File &f)
{
    int n = 0, c; long v = 0; bool in = false;
    while ((c = rd1(f)) >= 0 && c != '\n' && c != '\r') {
        if (c >= '0' && c <= '9') { v = v * 10 + (c - '0'); in = true; }
        else if (in) {
            if (n < IR_DB_RAW_MAX) s_raw[n++] = (v > 65535) ? 65535 : (uint16_t)v;
            v = 0; in = false;
        }
    }
    if (in && n < IR_DB_RAW_MAX) s_raw[n++] = (v > 65535) ? 65535 : (uint16_t)v;
    return n;
}

static int hexv(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    c |= 0x20;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

/* Parse "04 00 00 00" little-endian hex bytes. Returns count written. */
static int parse_hex_bytes(const char *s, uint8_t *out, int max)
{
    int n = 0;
    while (*s && n < max) {
        while (*s == ' ') s++;
        int hi = hexv(*s); if (hi < 0) break; s++;
        int lo = hexv(*s); if (lo >= 0) s++; else lo = 0;
        out[n++] = (uint8_t)((hi << 4) | lo);
    }
    return n;
}

/* ---- parsed-protocol encoders → raw pairs in s_raw -------------------- */

/* NEC-family: 4 bytes LSB-first, 560µs bit cells, given header. */
static void build_nec(uint16_t hm, uint16_t hs,
                      uint8_t b0, uint8_t b1, uint8_t b2, uint8_t b3)
{
    int n = 0; uint8_t by[4] = { b0, b1, b2, b3 };
    s_raw[n++] = hm; s_raw[n++] = hs;
    for (int b = 0; b < 4; b++)
        for (int i = 0; i < 8; i++) {
            s_raw[n++] = 560;
            s_raw[n++] = (by[b] & (1 << i)) ? 1690 : 560;
        }
    s_raw[n++] = 560; s_raw[n++] = 0;   /* stop bit */
    s_raw[n] = 0;                        /* terminator */
}

/* Sony SIRC 12-bit: 7 command bits + 5 address bits, LSB-first, 40 kHz. */
static void build_sirc(uint8_t cmd7, uint8_t addr5)
{
    int n = 0;
    s_raw[n++] = 2400; s_raw[n++] = 600;
    for (int i = 0; i < 7; i++) { s_raw[n++] = (cmd7  >> i & 1) ? 1200 : 600; s_raw[n++] = 600; }
    for (int i = 0; i < 5; i++) { s_raw[n++] = (addr5 >> i & 1) ? 1200 : 600; s_raw[n++] = 600; }
    s_raw[n] = 0;                        /* terminator */
}

/* ---- path helper ----------------------------------------------------- */

static bool safe_rel(const char *rel) { return rel && !strstr(rel, ".."); }

/* ---- public API ------------------------------------------------------ */

int ir_db_list_dir(const char *rel, ir_db_entry_t *out, int max, int offset)
{
    if (!out || max <= 0) return 0;
    if (rel && !safe_rel(rel)) return 0;
    if (!sd_mount()) return 0;
    SD.mkdir(SD_IR_DB_DIR);                           /* idempotent */

    char path[128];
    if (rel && rel[0]) snprintf(path, sizeof(path), "%s/%s", SD_IR_DB_DIR, rel);
    else               snprintf(path, sizeof(path), "%s", SD_IR_DB_DIR);

    File dir = SD.open(path);
    if (!dir || !dir.isDirectory()) { if (dir) dir.close(); return 0; }

    int seen = 0, n = 0;
    for (File e = dir.openNextFile(); e; e = dir.openNextFile()) {
        const char *nm = e.name();
        const char *base = strrchr(nm, '/'); base = base ? base + 1 : nm;
        bool is_dir = e.isDirectory();
        bool keep = is_dir;
        if (!is_dir) {
            size_t len = strlen(base);
            keep = (len >= 3 && strcasecmp(base + len - 3, ".ir") == 0);
        }
        if (keep) {
            if (seen >= offset && n < max) {
                strncpy(out[n].name, base, sizeof(out[n].name) - 1);
                out[n].name[sizeof(out[n].name) - 1] = '\0';
                out[n].is_dir = is_dir;
                n++;
            }
            seen++;
        }
        e.close();
        if (n >= max) break;
    }
    dir.close();
    return n;
}

int ir_db_list_keys(const char *rel_path, ir_db_key_t *out, int max, int offset)
{
    if (!out || max <= 0 || !safe_rel(rel_path)) return 0;
    if (!sd_mount()) return 0;

    char full[128];
    snprintf(full, sizeof(full), "%s/%s", SD_IR_DB_DIR, rel_path);
    File f = SD.open(full, FILE_READ);
    if (!f) return 0;

    char kbuf[20], vbuf[sizeof(out[0].name)];
    int seen = 0, n = 0, kr;
    while ((kr = read_key(f, kbuf, sizeof(kbuf))) != -1) {
        if (kr == 1 && strcasecmp(kbuf, "name") == 0) {
            read_value(f, vbuf, sizeof(vbuf));
            if (seen >= offset && n < max) {
                strncpy(out[n].name, vbuf, sizeof(out[n].name) - 1);
                out[n].name[sizeof(out[n].name) - 1] = '\0';
                n++;
            }
            seen++;
            if (n >= max) break;
        } else if (kr == 1) {
            skip_to_eol(f);                           /* value we don't need */
        }
    }
    f.close();
    return n;
}

int ir_db_send(const char *rel_path, const char *key)
{
    if (!safe_rel(rel_path) || !key) return IR_DB_SEND_NOFILE;
    if (!sd_mount()) return IR_DB_SEND_NOFILE;

    char full[128];
    snprintf(full, sizeof(full), "%s/%s", SD_IR_DB_DIR, rel_path);
    File f = SD.open(full, FILE_READ);
    if (!f) return IR_DB_SEND_NOFILE;

    bool in_sig = false, done = false;
    char type[12] = {0}, proto[16] = {0};
    uint8_t addr[4] = {0}, cmd[4] = {0};
    int rawn = 0, freq = 38000;
    char kbuf[20], vbuf[80];
    int kr;

    while (!done && (kr = read_key(f, kbuf, sizeof(kbuf))) != -1) {
        if (kr == 0) continue;                        /* "#" / no-colon line */

        if (strcasecmp(kbuf, "name") == 0) {
            read_value(f, vbuf, sizeof(vbuf));
            if (in_sig) { done = true; break; }       /* next signal → block ended */
            if (strcmp(vbuf, key) == 0) {
                in_sig = true;
                type[0] = proto[0] = '\0';
                memset(addr, 0, sizeof(addr));
                memset(cmd, 0, sizeof(cmd));
                rawn = 0; freq = 38000;
            }
        } else if (!in_sig) {
            skip_to_eol(f);
        } else if (strcasecmp(kbuf, "type") == 0) {
            read_value(f, type, sizeof(type));
        } else if (strcasecmp(kbuf, "protocol") == 0) {
            read_value(f, proto, sizeof(proto));
        } else if (strcasecmp(kbuf, "address") == 0) {
            read_value(f, vbuf, sizeof(vbuf)); parse_hex_bytes(vbuf, addr, 4);
        } else if (strcasecmp(kbuf, "command") == 0) {
            read_value(f, vbuf, sizeof(vbuf)); parse_hex_bytes(vbuf, cmd, 4);
        } else if (strcasecmp(kbuf, "frequency") == 0) {
            read_value(f, vbuf, sizeof(vbuf)); freq = atoi(vbuf);
        } else if (strcasecmp(kbuf, "data") == 0) {
            rawn = parse_raw(f);
        } else {
            skip_to_eol(f);
        }
    }
    f.close();

    if (!in_sig) return IR_DB_SEND_NOKEY;

    if (strcasecmp(type, "raw") == 0) {
        if (rawn < 2) return IR_DB_SEND_BADSIG;
        s_raw[rawn] = 0; s_raw[rawn + 1] = 0;         /* terminate */
        uint16_t khz = (uint16_t)((freq > 0 ? freq : 38000) / 1000);
        if (khz == 0) khz = 38;
        blast_raw(khz, s_raw);
        return IR_DB_SEND_OK;
    }

    if (strcasecmp(type, "parsed") == 0) {
        if (strcasecmp(proto, "NEC") == 0 || strcasecmp(proto, "NEC42") == 0) {
            build_nec(9000, 4500, addr[0], (uint8_t)~addr[0],
                      cmd[0], (uint8_t)~cmd[0]);
            blast_raw(38, s_raw); return IR_DB_SEND_OK;
        }
        if (strcasecmp(proto, "NECext") == 0) {
            build_nec(9000, 4500, addr[0], addr[1], cmd[0], cmd[1]);
            blast_raw(38, s_raw); return IR_DB_SEND_OK;
        }
        if (strcasecmp(proto, "Samsung32") == 0) {
            build_nec(4500, 4500, addr[0], addr[0], cmd[0], (uint8_t)~cmd[0]);
            blast_raw(38, s_raw); return IR_DB_SEND_OK;
        }
        if (strcasecmp(proto, "SIRC") == 0) {
            build_sirc(cmd[0] & 0x7F, addr[0] & 0x1F);
            blast_raw(40, s_raw); return IR_DB_SEND_OK;
        }
        return IR_DB_SEND_UNSUPPORTED;
    }

    return IR_DB_SEND_BADSIG;
}
