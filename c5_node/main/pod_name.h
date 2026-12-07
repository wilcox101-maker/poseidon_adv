/*
 * pod_name.h — on-air name of a remote node ("pod").
 *
 * Every remote node the Cardputer hub talks to over ESP-NOW (the C5 TRIDENT
 * and the GODZILLA detection node) announces itself in Yo-Ho-Ho as
 * "POD-XXXX": the last two bytes of its Wi-Fi STA MAC, upper-case hex — the
 * same MAC the hub sees as the ESP-NOW sender. The hub itself stays
 * "POSEIDON" (src/mesh.cpp). TRIDENT / GODZILLA remain the product names; the
 * hub shows them from the Yo-Ho-Ho role, not from the name.
 *
 * Naming: the owner, 2026-12-07 ("Node:Pod"), via BRAND letter
 * FROM-BRAND-TO-CLAUDIUS-2026-12-07-a. Was "C5-XXXX" (C5) and
 * "GODZILLA" / "GODZILLA28" / "GODZILLA206" (GODZILLA).
 *
 * Pure (stdio.h + stdint.h), shared by c5_node (C) and godzilla_node (C++),
 * and pinned natively by test/test_pod_name.
 */
#pragma once

#include <stdint.h>
#include <stdio.h>
#include <stddef.h>

#define POD_NAME_PREFIX   "POD-"
/* "POD-" + 4 hex digits + NUL. posei_yohoho_t.name is 12 bytes. */
#define POD_NAME_LEN      9
#define POD_NAME_UNKNOWN  "POD-?"

/* Write "POD-XXXX" for mac into out (out_len >= POD_NAME_LEN for the full
 * name; shorter buffers get a truncated, still NUL-terminated string). A NULL
 * mac gives POD_NAME_UNKNOWN. */
static inline void pod_name_from_mac(char *out, size_t out_len, const uint8_t *mac)
{
    if (!out || out_len == 0) return;
    if (!mac) {
        snprintf(out, out_len, "%s", POD_NAME_UNKNOWN);
        return;
    }
    snprintf(out, out_len, POD_NAME_PREFIX "%02X%02X",
             (unsigned)mac[4], (unsigned)mac[5]);
}
