# POSEIDON C5 Node

Companion firmware for the ESP32-C5. The C5 is the only Espressif chip with:

- **5 GHz WiFi** (2.4 + 5, 802.11ax)
- **802.15.4** (Zigbee / Thread)

This firmware turns a C5 into a remote radio for POSEIDON (running on the Cardputer's S3). Communication happens over ESP-NOW — the C5 listens for command frames from POSEIDON, executes the requested scan or attack on its native radio, and streams results back.

## Protocol (over PigSync ESP-NOW)

Wire **v5** (ESP-NOW v2 flag day). The header is a fixed 10 bytes and the frame
is **variable length** — `payload_len` sits in the header, ahead of `payload`,
and a sender transmits only `POSEI_HEADER_SZ + payload_len` bytes
(`posei_wire_len()`), so a PONG is ~10 bytes on air while a large RESP batch uses
the headroom up to `POSEI_PAYLOAD_MAX` (1024). The authoritative definition is
`c5_node/main/proto.h`, kept byte-identical with the S3 side `src/c5_cmd.h`.

```c
struct posei_msg_t {
    uint32_t magic;        // 0x504F5345 "POSE"
    uint8_t  version;      // 5
    uint8_t  type;         // see POSEI_TYPE_*
    uint16_t seq;
    uint16_t payload_len;  // bytes used in payload (ahead of payload → var length)
    uint8_t  payload[POSEI_PAYLOAD_MAX];  // 1024
} __packed;                // header = 10 bytes
```

Types (see `proto.h` for the full set and payload structs):

| Type | Name | Direction | Payload |
|------|------|-----------|---------|
| 1    | Yo-Ho-Ho            | both  | name, heap, role, caps |
| 10   | CMD_PING         | S3→C5 | — |
| 11   | CMD_SCAN_5G      | S3→C5 | duration_ms |
| 12   | CMD_SCAN_ZB      | S3→C5 | channel or 0xFF for hop |
| 13   | CMD_SCAN_2G      | S3→C5 | duration_ms |
| 14   | CMD_DEAUTH       | S3→C5 | bssid + channel + bcast_all |
| 15   | CMD_STOP         | S3→C5 | — |
| 16–26 | CMD_PMKID … CMD_CIW | S3→C5 | PMKID, handshake, clients hunt, probe sniff, deauth detect, karma, apclone, spectrum, CIW |
| 40   | RESP_PONG        | C5→S3 | — |
| 41   | RESP_AP          | C5→S3 | AP record(s) |
| 42   | RESP_ZB          | C5→S3 | pan id + src + dst |
| 43   | RESP_STATUS      | C5→S3 | last_cmd + ok flag |
| 44–49 | RESP_PMKID … RESP_SPECTRUM | C5→S3 | PMKID, handshake, STA, probe, deauth hit, spectrum |
| 60   | RESP_WIFI_DET    | node→S3 | GODZILLA Wi-Fi detection batch (node_id + entries) |
| 61   | RESP_BLE_DET     | node→S3 | GODZILLA BLE detection batch (node_id + entries) |

Types 60–61 are published by the full-UI GODZILLA node, not the C5; the C5's
on-air format is unchanged by their addition.

## Building

Requires ESP-IDF v5.2 or newer (first version with C5 support). This firmware builds against v5.5.4.

**Required one-time patch — do this before the first build, and again after any ESP-IDF
reinstall/upgrade.** Stock `libnet80211.a` filters raw-TX management frames (deauth/disassoc,
subtypes 0xA/0xC) the same way it does on the Cardputer side — `esp_wifi_80211_tx()` returns
`ESP_OK` even when the blob drops the frame internally, so an unpatched build *looks* like deauth
is working (status counter climbs, no error anywhere) while nothing actually reaches the air. See
`tools/patch_libnet80211.sh` for the technical detail; it's a direct binary patch, not a config
flag, because the caller and the filter function live in the same object file inside the blob —
neither a linker `--wrap` nor `--allow-multiple-definition` can intercept it on this target.

```bash
. $IDF_PATH/export.sh
../tools/patch_libnet80211.sh        # patches $IDF_PATH's esp32c5 libnet80211.a in place; safe to re-run
cd c5_node
idf.py set-target esp32c5
idf.py build
idf.py -p /dev/ttyUSB0 flash monitor
```

## Status

Protocol **v5** (ESP-NOW v2 flag day — variable-length frames up to a
1024-byte payload; requires ESP-IDF >= 5.4 on both chips, which they run).
Implements Yo-Ho-Ho/PING, 5 GHz scan, **5 GHz deauth**, **PMKID capture**, and
**Zigbee / 802.15.4 sniff**, all driven from POSEIDON over ESP-NOW, plus
2.4 GHz scan and GPS passthrough. Full Tier 1 (probe sniff, deauth detect,
client hunt, spectrum) and Tier 2 (beacon spam, CIW, AP clone, Karma) command
handlers are implemented; Tier 1 is hardware-verified, Tier 2 awaits its
bench pass.

Known limitation: full 4-way handshake capture over ESP-NOW is constrained by
the 230-byte payload (large EAPOL frames must be fragmented) — 5 GHz scan,
PMKID, and deauth are unaffected.

## NODE-HOST web UI (bench)

A NODE-HOST (C5 + W5500 wired Ethernet) can serve an onboard status/control
page over the wire. It is **off in the stock image** and lives behind the
`C5_BENCH=1` build knob, which turns on Ethernet autostart (`NODE_HOST_ETH_AUTOSTART`)
and the web UI (`C5_WEB_UI`) together:

```bash
C5_BENCH=1 idf.py build          # bench image (Ethernet + web UI)
idf.py build                     # stock image — byte-identical to before
```

Once the node logs `got IP`, open `http://<node-ip>/` on the wired LAN. The page
shows link/IP, time and its source, capabilities, ESP-NOW peers, uptime, heap and
firmware, and issues the node's existing commands (`POST /api/cmd?type=…`) through
the same dispatch the ESP-NOW path uses.

**Finding the IP without the boot log:** on a NODE-HOST build the periodic `yo-ho-ho`
line carries the wired state, e.g. `yo-ho-ho #N ch=1 eth=up ip=192.168.137.50 (static)`
or `eth=no-link`, so you can read it at any time.

**No router?** Bench builds (`C5_BENCH=1`) fall back to a static address if DHCP
gets no lease within ~12 s: `192.168.137.50/24`, gateway `192.168.137.1` (the
Windows ICS subnet). So you can wire the W5500 straight into a laptop's RJ45: set
the laptop's adapter to `192.168.137.1/24` (or enable Internet Connection
Sharing) and open `http://192.168.137.50/`.

Security: it is **password-capable but open by default** — store a credential in
NVS (namespace `webui`, keys `user`/`pass`, e.g. `nvs_set` from a provisioning
step) to require HTTP Basic sign-in; no reflash needed. Until then an "auth not
set" banner is shown. The server answers **only on the wired Ethernet IP**; a
request arriving via the transient offensive SoftAP (honeypot / AP-clone) is
refused, so that surface never exposes the control plane. **Authorized use only**,
on your own equipment — the TX controls are the node's real transmitters.

mDNS (`trident.local`) is not wired yet: the `espressif/mdns` managed component
pulls in the same IDF≥6.0 dependency friction the W5500 bring-up hit, so for now
use the IP. (Deferred, not dropped.)
