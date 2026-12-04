/*
 * sigdb_drone — fingerprint database for passive Wi-Fi drone-AP detection
 * (the AP a Wi-Fi-controlled drone exposes for its phone app). This is the
 * control/companion-AP surface, distinct from Remote ID (odid_decode.h,
 * drone_remoteid.cpp), which stays the primary drone-detection path.
 *
 * Authority (OUI lists): hugsy/dji-joe (WiFi drone scanner, misc/oui.csv) —
 * the actively-maintained MAC-prefix source as of pull date 2026-12-04.
 * Cross-reference: tesorrells/RF-Drone-Detection (OUI-match detector),
 * Rohde & Schwarz ARDRONIS (MAC + protocol), WiGLE for field corroboration.
 *
 * SSID patterns: swalters "Your drone's Wi-Fi is telling everyone" (Parrot
 * Disco <DISCO-nnnnnn>); AirMagnet / Fluke AR-Drone detector and multiple
 * theses (Parrot AR Drone); Ryze/DJI Tello (TELLO-xxxxxx, widely documented).
 *
 * Tier definitions (mirrors sigdb_surveillance.h):
 *   T1 = definitive drone-maker OUI (DJI, Parrot) — high confidence.
 *   T2 = contract manufacturer / generic Wi-Fi module — REQUIRES a
 *        corroborating SSID match before trusting (high false-positive risk).
 *
 * NOTE: 28:f3:66 (Shenzhen Bilian) is a generic Wi-Fi-module OUI used by many
 * non-drone IoT devices as well as some drones/clones — T2, corroborate only.
 * No speculative patterns: entries without a cited source are left out rather
 * than risk false positives (same policy as the surveillance DB).
 *
 * Pure: stdint/stddef/ctype only. Compiles as C and C++. Native-tested in
 * test/test_drone_ap. This file only classifies; the Wi-Fi scan/display path
 * (src/features/wifi_scan.cpp) wires the tag in — see the PSPE brief,
 * docs/proposals/2026-12-04-drone-rf-unused-capabilities.md.
 */
#pragma once

#include <stdint.h>
#include <stddef.h>
#include <ctype.h>

typedef enum {
    DRONE_UNKNOWN  = 0,
    DRONE_OUI_T1   = 1,   /* definitive drone-maker OUI (DJI / Parrot)      */
    DRONE_OUI_T2   = 2,   /* contract / generic module — corroborate first */
    DRONE_SSID     = 3,   /* SSID pattern matched (DISCO-/TELLO-/ardrone)   */
} drone_class_t;

/* ---- OUI lists (3 octets, lowercase, encoded as uint32) ----
 * Source: hugsy/dji-joe misc/oui.csv. */
static const uint32_t DRONE_OUI_T1[] = {
    0x60601f,  /* SZ DJI Technology Co.,Ltd        */
    0x903ae6,  /* Parrot SA                        */
    0x9003b7,  /* Parrot SA                        */
    0xa0143d,  /* Parrot SA                        */
    0x00267c,  /* Parrot SA                        */
    0x00121c,  /* Parrot SA                        */
};
static const int DRONE_OUI_T1_N = sizeof(DRONE_OUI_T1) / sizeof(DRONE_OUI_T1[0]);

static const uint32_t DRONE_OUI_T2[] = {
    0x28f366,  /* Shenzhen Bilian — generic Wi-Fi module, corroborate */
};
static const int DRONE_OUI_T2_N = sizeof(DRONE_OUI_T2) / sizeof(DRONE_OUI_T2[0]);

/* ---- SSID patterns (case-insensitive substring) ----
 * Only cited patterns; extend from WiGLE / dji-joe as corroborated. */
static const char *DRONE_SSID_PATTERNS[] = {
    "DISCO-",     /* Parrot Disco                 */
    "Bebop",      /* Parrot Bebop                 */
    "ardrone",    /* Parrot AR Drone              */
    "TELLO-",     /* Ryze / DJI Tello             */
};
static const int DRONE_SSID_PATTERNS_N =
    sizeof(DRONE_SSID_PATTERNS) / sizeof(DRONE_SSID_PATTERNS[0]);

/* ---- helpers (locally named so this header is standalone and never
 * clashes with sigdb_surveillance.h's oui24 / istrstr_local) ---- */

static inline uint32_t drone_oui24(const uint8_t bssid[6])
{
    return ((uint32_t)bssid[0] << 16) | ((uint32_t)bssid[1] << 8) | bssid[2];
}

static inline const char *drone_istrstr(const char *hay, const char *needle)
{
    if (!hay || !needle || !*needle) return NULL;
    for (; *hay; hay++) {
        const char *h = hay;
        const char *n = needle;
        while (*h && *n &&
               tolower((unsigned char)*h) == tolower((unsigned char)*n)) {
            h++; n++;
        }
        if (!*n) return hay;
    }
    return NULL;
}

/* OUI classification only. T2 is advisory — the caller should require a
 * corroborating SSID hit before surfacing it as a drone. */
static inline drone_class_t drone_classify_oui(const uint8_t bssid[6])
{
    uint32_t v = drone_oui24(bssid);
    for (int i = 0; i < DRONE_OUI_T1_N; i++)
        if (v == DRONE_OUI_T1[i]) return DRONE_OUI_T1;
    for (int i = 0; i < DRONE_OUI_T2_N; i++)
        if (v == DRONE_OUI_T2[i]) return DRONE_OUI_T2;
    return DRONE_UNKNOWN;
}

/* SSID classification: DRONE_SSID if any cited pattern matches, else UNKNOWN. */
static inline drone_class_t drone_classify_ssid(const char *ssid)
{
    if (!ssid || !*ssid) return DRONE_UNKNOWN;
    for (int i = 0; i < DRONE_SSID_PATTERNS_N; i++)
        if (drone_istrstr(ssid, DRONE_SSID_PATTERNS[i])) return DRONE_SSID;
    return DRONE_UNKNOWN;
}

/* Combined verdict for a scanned AP. T1 OUI or a cited SSID is a drone; a T2
 * OUI counts only when an SSID pattern corroborates it (false-positive guard). */
static inline drone_class_t drone_classify_ap(const uint8_t bssid[6],
                                              const char *ssid)
{
    drone_class_t o = drone_classify_oui(bssid);
    drone_class_t s = drone_classify_ssid(ssid);
    if (o == DRONE_OUI_T1) return DRONE_OUI_T1;
    if (s == DRONE_SSID)   return DRONE_SSID;
    if (o == DRONE_OUI_T2) return DRONE_UNKNOWN;  /* needs SSID corroboration */
    return DRONE_UNKNOWN;
}
