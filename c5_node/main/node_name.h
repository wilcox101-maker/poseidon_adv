/*
 * node_name.h — on-air name of a remote node.
 *
 * Every remote node the Cardputer hub talks to over ESP-NOW (the C5 TRIDENT
 * and the GODZILLA detection node) announces itself in Yo-Ho-Ho as
 * "NODE-XXXX": the last two bytes of its Wi-Fi STA MAC, upper-case hex — the
 * same MAC the hub sees as the ESP-NOW sender. A C5 built as a wired W5500
 * node (NODE-HOST, NODE_HOST_ETH_AUTOSTART) is a "Node:Buoy" and announces
 * "BUOY-XXXX" instead. Buoy is in development: today it rides the IDF
 * W5500 driver; the goal (the owner, 2026-12-09) is an SPI Ethernet netif on
 * our own driver. The hub itself stays "POSEIDON" (src/mesh.cpp).
 * TRIDENT / GODZILLA remain the product names; the hub shows them from the
 * Yo-Ho-Ho role, not from the name.
 *
 * Naming: the owner, 2026-12-09 ("Trident and Godzilla are Nodes and W5500 is
 * a Node:Buoy"), reversing the 2026-12-07 "POD-XXXX" naming. Earlier names:
 * "C5-XXXX" (C5) and "GODZILLA" / "GODZILLA28" / "GODZILLA206" (GODZILLA).
 * The name is display only: the hub admits peers by MAC and capability, so a
 * renamed node pairs exactly as before.
 *
 * Pure (stdio.h + stdint.h), shared by c5_node (C) and godzilla_node (C++),
 * and pinned natively by test/test_node_name.
 */
#pragma once

#include <stdint.h>
#include <stdio.h>
#include <stddef.h>

#define NODE_NAME_PREFIX   "NODE-"
#define BUOY_NAME_PREFIX   "BUOY-"
/* 5-char prefix + 4 hex digits + NUL. posei_yohoho_t.name is 12 bytes. */
#define NODE_NAME_LEN      10
#define NODE_NAME_UNKNOWN  "NODE-?"
#define BUOY_NAME_UNKNOWN  "BUOY-?"

/* Write prefix + "XXXX" for mac into out (out_len >= NODE_NAME_LEN for the
 * full name; shorter buffers get a truncated, still NUL-terminated string).
 * A NULL mac gives prefix + "?". */
static inline void node_name_fmt(char *out, size_t out_len,
                                 const char *prefix, const uint8_t *mac)
{
    if (!out || out_len == 0) return;
    if (!mac) {
        snprintf(out, out_len, "%s?", prefix);
        return;
    }
    snprintf(out, out_len, "%s%02X%02X", prefix,
             (unsigned)mac[4], (unsigned)mac[5]);
}

/* "NODE-XXXX": TRIDENT C5 and GODZILLA. */
static inline void node_name_from_mac(char *out, size_t out_len, const uint8_t *mac)
{
    node_name_fmt(out, out_len, NODE_NAME_PREFIX, mac);
}

/* "BUOY-XXXX": a C5 built as a wired W5500 node (Node:Buoy). */
static inline void buoy_name_from_mac(char *out, size_t out_len, const uint8_t *mac)
{
    node_name_fmt(out, out_len, BUOY_NAME_PREFIX, mac);
}
