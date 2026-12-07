/*
 * c5_dispatch.h — the C5 command dispatch surface, shared by the ESP-NOW recv
 * path and the web UI so both drive the SAME handlers (no duplicated logic).
 *
 * main.c owns the implementation (the handlers and their shared state live
 * there). on_recv() validates an ESP-NOW frame and calls c5_dispatch(); the
 * web UI builds an equivalent posei_msg_t and calls the same function, so a
 * web "start scan" and an over-the-air "start scan" take the identical path.
 */
#ifndef C5_DISPATCH_H
#define C5_DISPATCH_H

#include <stdbool.h>
#include <stdint.h>
#include "proto.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Execute one already-validated command. `src` is the MAC any streamed
 * response is directed to (the S3 / controller for over-the-air commands; for
 * a web-issued command, the last controller seen, or broadcast). `m` must have
 * passed the header/version/payload_len bounds checks (on_recv and the web UI
 * both do this before calling). Safe to call from the ESP-NOW recv callback
 * and from an HTTP handler task. */
void c5_dispatch(const uint8_t *src, const posei_msg_t *m);

/* Node name, e.g. "C5-3F7A" (set from the MAC at boot). */
const char *c5_node_name(void);

/* Current capability bitfield (POSEI_CAP_*), including POSEI_CAP_ETH when the
 * wired link is up — identical to what the Yo-Ho-Ho advertises. */
uint8_t c5_caps(void);

/* Copy the MAC of the last controller (S3) that sent a command into out[6].
 * Returns false if no command has been received since boot (out untouched). */
bool c5_last_controller(uint8_t out[6]);

#ifdef __cplusplus
}
#endif

#endif /* C5_DISPATCH_H */
