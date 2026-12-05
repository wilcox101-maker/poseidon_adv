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

/* Bring up the W5500: SPI bus, esp_eth driver, Ethernet netif, DHCP client,
 * and SNTP. Safe to call once, after esp_netif_init() and the default event
 * loop exist (app_main already creates both). Returns ESP_OK on a successful
 * driver start; logs and returns an error otherwise. Non-fatal to the node —
 * the radios keep running regardless. */
int node_host_eth_start(void);

/* True once the Ethernet link is up. Used by the HELLO builder to advertise
 * POSEI_CAP_ETH. Returns false when Ethernet was never started (autostart off)
 * or the cable is down. */
bool node_host_eth_link_up(void);

/* The Ethernet esp_netif, or NULL if bring-up never ran. The web UI uses it to
 * read the wired IP and to confirm a request arrived on the wired interface
 * (not the transient offensive SoftAP). */
esp_netif_t *node_host_eth_netif(void);

#ifdef __cplusplus
}
#endif

#endif /* NODE_HOST_ETH_H */
