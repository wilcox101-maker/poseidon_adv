/*
 * web_ui.h — onboard HTTP status/control UI for the C5 (TRIDENT) node.
 *
 * Served over the NODE-HOST wired Ethernet (W5500) once the node has an IP.
 * A small embedded, gzipped single page shows node status (link, IP, time and
 * time source, capabilities, ESP-NOW peers, uptime, heap, firmware) and can
 * issue the same control commands the node already accepts over ESP-NOW — the
 * handlers are REUSED via c5_dispatch(), not re-implemented.
 *
 * Security posture:
 *   - DISABLED BY DEFAULT. Like node_host_eth.c, the source is always compiled
 *     (so CI exercises the esp_http_server usage) but --gc-sections drops it
 *     from the stock image while C5_WEB_UI is 0. Set -DC5_WEB_UI=1 (bench build)
 *     to include and start it.
 *   - PASSWORD-CAPABLE, NO PASSWORD BY DEFAULT. A credential may be stored in
 *     NVS (namespace "webui", keys "user"/"pass"); until one is set the UI is
 *     open and shows an "auth not set" banner. Setting a password is therefore
 *     a pure config change — no reflash.
 *   - ETHERNET-ONLY. Because it can start unauthenticated, every request is
 *     checked to have arrived on the wired netif's IP; requests reaching the
 *     server via the transient SoftAP (honeypot / AP-clone) are refused 403.
 *     So the offensive SoftAP surface never exposes this control plane.
 */
#ifndef WEB_UI_H
#define WEB_UI_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Compile/flash gate. 0 = not in the image (stock C5 unchanged). */
#ifndef C5_WEB_UI
#define C5_WEB_UI 0
#endif

/* Start the HTTP server. Call once, after esp_netif_init(), the default event
 * loop, and node_host_eth_start() exist. Safe to call when C5_WEB_UI is 0 (it
 * is a no-op stub then). Returns true if the server started. The server binds
 * on all netifs but answers only requests that arrived on the Ethernet IP. */
bool web_ui_start(void);

#ifdef __cplusplus
}
#endif

#endif /* WEB_UI_H */
