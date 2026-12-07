/*
 * node_host_eth.h — NODE-HOST wired Ethernet (W5500) bring-up for the C5 node.
 *
 * A NODE-HOST is a TRIDENT C5 fitted with a USR-ES1-style W5500 SPI Ethernet
 * module. This gives the node a wired LAN presence: DHCP, and SNTP so it holds
 * real UTC independent of the Cardputer. See
 * claude/node-host-w5500-role-2026-12-04.md.
 *
 * Passive w.r.t. the RF rules: this adds a wired netif only; it does not change
 * any radio behaviour. ESP-NOW stays the mesh control link.
 *
 * DISABLED BY DEFAULT. A plain C5 node without the hat must behave exactly as
 * before, so app_main only starts this when NODE_HOST_ETH_AUTOSTART is set.
 * The source is always compiled (CI exercises the esp_eth API usage) but gets
 * dropped from the image by --gc-sections while the autostart flag is 0.
 */
#ifndef NODE_HOST_ETH_H
#define NODE_HOST_ETH_H

#include <stdbool.h>
#include <stddef.h>   /* size_t */

#ifdef __cplusplus
extern "C" {
#endif

/* Opaque forward-decl so this header needs no esp_netif.h. */
typedef struct esp_netif_obj esp_netif_t;

/* Set to 1 (here or via -DNODE_HOST_ETH_AUTOSTART=1) to bring Ethernet up at
 * boot on a NODE-HOST build. Left 0 so the stock C5 image is unchanged. */
#ifndef NODE_HOST_ETH_AUTOSTART
#define NODE_HOST_ETH_AUTOSTART 0
#endif

/* Static-IP fallback (bench builds only — the C5_BENCH knob sets this). When
 * DHCP gets no lease within NODE_HOST_ETH_DHCP_TIMEOUT_MS of link-up, the node
 * switches to a fixed address so a W5500 plugged straight into a laptop's RJ45
 * (or Windows Internet Connection Sharing) still works without a router. Left 0
 * so a plain build stays pure-DHCP. */
#ifndef C5_ETH_STATIC_FALLBACK
#define C5_ETH_STATIC_FALLBACK 0
#endif
#ifndef NODE_HOST_ETH_DHCP_TIMEOUT_MS
#define NODE_HOST_ETH_DHCP_TIMEOUT_MS 12000
#endif
/* Fallback address — matches the Windows ICS default subnet (gw .1). */
#define NODE_HOST_ETH_STATIC_IP   "192.168.137.50"
#define NODE_HOST_ETH_STATIC_GW   "192.168.137.1"
#define NODE_HOST_ETH_STATIC_MASK "255.255.255.0"

/* Bring up the W5500: SPI bus, esp_eth driver, Ethernet netif, DHCP client,
 * and SNTP. Safe to call once, after esp_netif_init() and the default event
 * loop exist (app_main already creates both). Returns ESP_OK on a successful
 * driver start; logs and returns an error otherwise. Non-fatal to the node —
 * the radios keep running regardless. */
int node_host_eth_start(void);

/* True once the Ethernet link is up. Used by the Yo-Ho-Ho builder to advertise
 * POSEI_CAP_ETH. Returns false when Ethernet was never started (autostart off)
 * or the cable is down. */
bool node_host_eth_link_up(void);

/* The Ethernet esp_netif, or NULL if bring-up never ran. The web UI uses it to
 * read the wired IP and to confirm a request arrived on the wired interface
 * (not the transient offensive SoftAP). */
esp_netif_t *node_host_eth_netif(void);

/* Format a short Ethernet status token into out, for the periodic yo-ho-ho line so
 * the state is visible without catching the boot log. One of:
 *   "eth=off"                      bring-up never ran (not a NODE-HOST build)
 *   "eth=down (<err>)"             bring-up failed; <err> is the last error
 *   "eth=no-link"                  started, cable/link down
 *   "eth=up ip=0.0.0.0 (pending)"  link up, no address yet
 *   "eth=up ip=<ip> (dhcp)"        address from DHCP
 *   "eth=up ip=<ip> (static)"      static-IP fallback in use (bench) */
void node_host_eth_status_str(char *out, size_t cap);

#ifdef __cplusplus
}
#endif

#endif /* NODE_HOST_ETH_H */
