/*
 * gz_yohoho.h — GODZILLA Yo-Ho-Ho payload builder.
 *
 * Fills the v5 posei_yohoho_t (c5_node/main/proto.h) for this node, exactly as
 * c5_node's send_yohoho() does for the C5, but with GODZILLA's identity:
 * the node name "NODE-XXXX" from its MAC (c5_node/main/node_name.h, the same
 * format as the C5), a sensor/detection role (deliberately != 1, the C5's
 * role), no 5 GHz and no 802.15.4 radio. The hub tells TRIDENT and GODZILLA
 * nodes apart by role, not by name. The S3 admits peers by capability, not role
 * (src/c5_cmd.cpp), and stores name/role/radios for its Diagnostics view.
 *
 * Pure: proto.h + node_name.h + string.h only, no radio or Arduino/ESP-IDF headers, so the
 * identity is pinned natively by test/test_godzilla_yohoho.
 */
#pragma once

#include <string.h>
#include "../../c5_node/main/proto.h"
#include "../../c5_node/main/node_name.h"

/* On-air name "NODE-XXXX" (last two MAC bytes), so two GODZILLAs on the same
 * board type are still told apart. Was "GODZILLA" / "GODZILLA28" /
 * "GODZILLA206"; the board is shown by GZ_BOARD_NAME, not the name. */
#if defined(__cplusplus) || (defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L)
#include <assert.h>
static_assert(NODE_NAME_LEN <= sizeof(((posei_yohoho_t *)0)->name),
              "NODE-XXXX does not fit posei_yohoho_t.name");
#endif

/* Role advertised in Yo-Ho-Ho. 1 is the C5; the S3 does not gate admission on
 * role, so this is a display/identity tag. 2 marks a passive detection node. */
#define GZ_ROLE 2

/* Build this node's Yo-Ho-Ho payload. heap_kb is the caller's free-heap reading
 * (ESP.getFreeHeap()/1024 on-target) and mac its Wi-Fi STA MAC (the ESP-NOW
 * sender address); both passed in so this stays pure. */
static inline void gz_build_yohoho(posei_yohoho_t *h, uint32_t heap_kb,
                                  const uint8_t mac[6])
{
    memset(h, 0, sizeof(*h));
    /* Fits with its NUL (static_assert above); memset left the tail zero. */
    node_name_from_mac(h->name, sizeof(h->name), mac);
    h->heap_kb        = heap_kb;
    h->role           = GZ_ROLE;
    h->has_5g         = 0;  /* ESP32-S3: 2.4 GHz only */
    h->has_ieee802154 = 0;  /* no Zigbee/Thread radio */
    h->caps           = POSEI_CAP_WIFI24 | POSEI_CAP_BLE;
}
