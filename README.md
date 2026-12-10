<div align="center">

  <img src="docs/assets/banner.svg" alt="Poseidon ADV" width="100%">

  <h1>POSEIDON: ADVANCED</h1>
  <p><b>Sharks swim but Poseidon rules the (RF)waves!</b></p>
  <p><i>Educational RF / embedded security lab for the M5Stack Cardputer-Advance — authorized use on owned hardware only</i></p>

  [![build](https://github.com/wilcox101-maker/poseidon_adv/actions/workflows/build.yml/badge.svg)](https://github.com/wilcox101-maker/poseidon_adv/actions/workflows/build.yml)
  [![target](https://img.shields.io/badge/target-Cardputer--Adv-blue)](https://m5stack.com)
  [![framework](https://img.shields.io/badge/framework-Arduino%2FPlatformIO-green)](https://platformio.org/)
  [![license](https://img.shields.io/badge/license-MIT-yellow.svg)](LICENSE)
  [![modules](https://img.shields.io/badge/research%20modules-170%2B-orange)](FEATURES.md)
  [![release](https://img.shields.io/badge/release-v0.9.3-blueviolet)](https://github.com/wilcox101-maker/poseidon_adv)
  [![version](https://img.shields.io/badge/version-Deepwater-success)](CHANGELOG.md)
  [![use](https://img.shields.io/badge/use-authorized%20%2F%20owned%20hardware-important)](#safety--authorized-use)
  [![nodes](https://img.shields.io/badge/nodes-TRIDENT%20C5%20%C2%B7%20GODZILLA-teal)](#godzilla--the-new-detection-node)

</div>

---

## Where this fits

POSEIDON is a keyboard-first RF / embedded-security lab for the M5Stack Cardputer-Advance. The other ESP32 field tools — Bruce, Evil-M5Project, GhostESP, ESP32-Marauder — are all excellent, and several are credited below. What this fork pushes forward is a **three-node architecture** that no comparable ESP32 project runs: an active attack node and a passive sensor node, both reporting to a keyboard-driven host over one wire protocol.

- a **main Cardputer** (ESP32-S3) — 2.4 GHz Wi-Fi, BLE, Sub-GHz, LoRa, IR and LAN;
- an active **TRIDENT ESP32-C5** companion — **5 GHz Wi-Fi and 802.15.4 (Zigbee / Thread)**, radios the host S3 physically cannot reach;
- a passive **GODZILLA detection head** — sniffs and classifies Wi-Fi / BLE on its own screen and publishes every contact back over ESP-NOW.

Active node + passive node + keyboard host, one protocol, is the genuinely new part. It's **passive by default wherever it can be, authorized-use-only always**, and runs on hardware with **no PSRAM**. Where the others still lead — NFC/RFID depth, on-device scripting — is tracked honestly in [the capability-gap notes](docs/proposals/2026-12-02-halehound-gap-rfid-nfc.md); this isn't a "better than" claim, it's a different shape.

## On the bench

Real photos of the hardware running this firmware. Nearby network names are blurred.

<p align="center"><img src="docs/assets/bench/bench-overview.jpg" width="820" alt="Cardputer ADV hub, GODZILLA node and TRIDENT C5 rig in a field case"></p>

The kit in its field case: the Cardputer ADV hub (left), a GODZILLA node on the 2.8″ ES3C28P (right) and the TRIDENT ESP32-C5 on a breadboard (top).

| Cardputer hub: dual-band scan | GODZILLA ES3C28P: SIGNALS | TRIDENT C5 + W5500 Ethernet rig |
| :---: | :---: | :---: |
| <img src="docs/assets/bench/cardputer-dualband-scan.jpg" width="300" alt="Cardputer ADV dual-band Wi-Fi scan list"> | <img src="docs/assets/bench/godzilla-es3c28p-signals.jpg" width="180" alt="GODZILLA ES3C28P SIGNALS page"> | <img src="docs/assets/bench/trident-c5-ethernet-rig.jpg" width="300" alt="ESP32-C5 board wired to a W5500 Ethernet module"> |
| 2.4 GHz and 5 GHz access points in one list, the 5 GHz side scanned by the TRIDENT C5 (bench pass POS-AUDIT-125). | Live BLE, Wi-Fi and Find My contacts ranked by signal strength (ES3C28P bench pass, see CHANGELOG). | Node-host bench rig for wired Ethernet. Bring-up is in progress and not yet bench-verified. |

## GODZILLA — the new detection node

**GODZILLA** is a second POSEIDON node: a passive, full-UI **detection head** with its own touch screen. It scans Wi-Fi and BLE on its own 2.4 GHz radio, classifies what it hears with Poseidon's shared classifiers (Flock-style surveillance cameras, Remote ID drones, AirTag / Find My / Tile / SmartTag trackers, iBeacons), shows it on its own screen, and **publishes every detection to the Cardputer over ESP-NOW v2**. The Cardputer merges detections from every GODZILLA in range — `Nodes (5) → x  GODZILLA dets`. It joins the fabric additively (detection types 60/61 on wire v5): no flag day, and the TRIDENT C5's on-air format is untouched.

One source tree builds for **three boards**, chosen at build time; parts a board doesn't have are compiled out, never faked:

| Board | Screen | Touch | Clock / motion / power | microSD | Env |
| --- | --- | --- | --- | --- | --- |
| Waveshare ESP32-S3-Touch-LCD-1.85B | ST77916 · 360×360 round · QSPI | CST816S | PCF85063 RTC · QMI8658 IMU | SDMMC | `godzilla` |
| Waveshare ESP32-S3-Touch-AMOLED-2.06 | CO5300 · 410×502 AMOLED · QSPI | FT3168 | PCF85063 RTC · QMI8658 IMU · AXP2101 battery | SPI | `godzilla-amoled206` |
| 2.8″ ESP32-S3 Display (ES3C28P) | ILI9341V · 240×320 · SPI | FT6336G | battery voltage (no RTC → no watch) | SDMMC | `godzilla-es3c28p` |

- **Signals** (home) — a strength-ranked list of every contact the node publishes: a filter-chip row (All / BLE / Wi-Fi / AP / Alerts), a severity accent (red for surveillance / Remote ID, amber for trackers) and a live RSSI bar per row. Tap a row to hunt that contact; long-press to pin it above the sort.
- **Hunt** — follow one contact (tap its row on Signals): live RSSI, a stronger / weaker trend and the last minute of readings. A signal-strength meter, not a direction finder.
- **Lab** — a BLE advertisement table: the raw advertising payload each nearby device announced, decoded on screen (name, address type, flags).
- **Pocket watch** — a working brass-and-ivory watch on the boards with an RTC; long-press to set the time.
- **Status** — publish counters, uptime, the board's touch / IMU / battery lines.
- **Recon** — logs a detection session to microSD as CSV (first sight, then at most every 30 s per device).
- Swipe between screens; idle dim with wake on touch or motion; auto-rotate on the IMU boards.

**Passive only** — the node transmits nothing but its ESP-NOW HELLO and detection frames. **Status:** all three boards build in CI with every pure-logic unit native-tested, and the **2.8″ ES3C28P is bench-verified** — BLE/Wi-Fi detection live and publishing to the Cardputer over ESP-NOW. It carries the **P1 navigation chrome** (persistent top bar with screen name, page dots, alert count and link state; a hub launcher; edge arrows; swipe-to-home). The 1.85B and AMOLED-2.06 build and are pending their own bench pass. Build/flash: [godzilla_node/README.md](godzilla_node/README.md) · wire contract: [docs/godzilla-detection-publish-contract.md](docs/godzilla-detection-publish-contract.md).

> Rendered from the node's own LVGL 9.2.2 UI code on a PC, at each board's real resolution, with sample data — not device photos.

| | Signals | Hunt | Lab | Watch | Status |
| :--- | :---: | :---: | :---: | :---: | :---: |
| **1.85B** | <img src="docs/screens/godzilla/185b-signals.png" width="170" alt="1.85B signals"> | <img src="docs/screens/godzilla/185b-hunt.png" width="170" alt="1.85B hunt"> | <img src="docs/screens/godzilla/185b-lab.png" width="170" alt="1.85B BLE lab"> | <img src="docs/screens/godzilla/185b-watch.png" width="170" alt="1.85B pocket watch"> | <img src="docs/screens/godzilla/185b-status.png" width="170" alt="1.85B status"> |
| **AMOLED-2.06** | <img src="docs/screens/godzilla/amoled206-signals.png" width="140" alt="AMOLED-2.06 signals"> | <img src="docs/screens/godzilla/amoled206-hunt.png" width="140" alt="AMOLED-2.06 hunt"> | <img src="docs/screens/godzilla/amoled206-lab.png" width="140" alt="AMOLED-2.06 BLE lab"> | <img src="docs/screens/godzilla/amoled206-watch.png" width="140" alt="AMOLED-2.06 pocket watch"> | <img src="docs/screens/godzilla/amoled206-status.png" width="140" alt="AMOLED-2.06 status"> |
| **2.8″ ES3C28P** | <img src="docs/screens/godzilla/es3c28p-signals.png" width="128" alt="ES3C28P signals"> | <img src="docs/screens/godzilla/es3c28p-hunt.png" width="128" alt="ES3C28P hunt"> | <img src="docs/screens/godzilla/es3c28p-lab.png" width="128" alt="ES3C28P BLE lab"> | — | <img src="docs/screens/godzilla/es3c28p-status.png" width="128" alt="ES3C28P status"> |


## Screenshots — TRIDENT C5

> Rendered from code at the real 240×135 resolution — [`tools/render_c5_screens.py`](tools/render_c5_screens.py) reproduces the exact draw calls in `src/features/c5_tier2.cpp` with the Deepwater RGB565 palette. Not device photos. Pixel-exact captures follow the hardware pass.

| Beacon spam | CIW SSID-injection | AP clone (dual-band) |
| :---: | :---: | :---: |
| ![C5 beacon spam, rendered from code](docs/screens/c5-beacon-spam.png) | ![C5 CIW, rendered from code](docs/screens/c5-ciw.png) | ![C5 AP clone, rendered from code](docs/screens/c5-ap-clone.png) |

Deepwater UI mockups: [node list](assets/screens/c5-nodes.svg) · [dual-band scan](assets/screens/c5-dualband-scan.svg) · [diagnostics](assets/screens/c5-diagnostics.svg) · [TRIDENT PC bridge](assets/screens/trident-bridge.svg)

## What's new — 0.9.3

- **GODZILLA detection node.** A passive Wi-Fi/BLE detection head on three ESP32-S3 touch boards (Waveshare 1.85B, AMOLED-2.06, 2.8″ ES3C28P) — radar, Hunt, pocket watch, status, microSD Recon and a bench self-test — publishing detections to the Cardputer over ESP-NOW v2 (types 60/61, wire v5 unchanged). Shared Flock / Raven / Remote-ID / tracker / skimmer / covert-camera / smart-glasses classifiers, a priority **ALERT overlay** with a persisted per-family mask, and **live settings-apply** (no reboot).
- **TX-arm interlock removed (the owner, 2026-12-01).** Transmitters are always available — no SAFE/ARMED step; the `tx_arm_*` calls remain as always-allow shims. The **authorized-use-only** hard rule is unchanged.
- **ESP-NOW v5 proven on silicon.** The first three-board bring-up cleared the v5 version / link / large-frame gate (checks A–C; POS-AUDIT-127). D (AP-clone coexist) and E (NVS-survives-reflash) remain for the full RC bar.

Full detail in [CHANGELOG.md](CHANGELOG.md).

## What's new — 0.9.2

- **TRIDENT ESP32-C5 command surface is complete.** Every remote action — scan, deauth, PMKID, Zigbee/802.15.4 sniff, probe/deauth/client/spectrum recon, beacon spam, CIW, AP clone, Karma — has a node handler **and** a Cardputer screen.
- **ESP-NOW v2 flag day (wire v5).** Variable-length frames with a **1024-byte** payload (was 230), so a 5 GHz AP scan returns ~23 records per frame instead of ~5 and full EAPOL handshakes fit. See [TRIDENT](#trident-esp32-c5--esp-now-v2).
- **Master TX-arm safety switch.** One SAFE/ARMED gate in front of every offensive transmitter (WiFi / BLE / Sub-GHz / nRF24 / C5), including the in-feature deauth hotkeys and Argus auto-deauth. Passive scan/sniff is never gated. [docs/tx-arm.md](docs/tx-arm.md).
- **PUIE UI.** Unmistakable ARMED status-bar indicator, a reusable C5 live-dashboard widget, and the lab-mode shell.
- **Hardening.** C5 ESP-IDF firmware + native protocol tests now build in CI; cppcheck-clean; release-metadata + partition-table CI guards; 2 MB C5 app partition.

Full detail in [CHANGELOG.md](CHANGELOG.md). One item owed: the on-device v5 validation pass — [docs/hardware-validation.md](docs/hardware-validation.md).

## What's coming

Depth and integration, roughly in order: first-class **pcap/pcapng export** to SD (opens straight in Wireshark), the **educational lab-mode** fleshed out over the shipped shell, **Thread / Matter** observation on the C5's 802.15.4 radio, **cross-radio + GPS** correlation, and the **C5 GPIO expander** ([design spec](docs/specs/2026-11-16-c5-gpio-expander-design.md)). Plus the remaining pre-1.0 items: un-clipped EAPOL and C5 diagnostics Phase B. A standing capability-gap note (RFID/NFC is the one domain Poseidon lacks vs HaleHound) is in [docs/proposals/2026-12-02-halehound-gap-rfid-nfc.md](docs/proposals/2026-12-02-halehound-gap-rfid-nfc.md). For **GODZILLA** (ES3C28P now bench-verified): the **1.85B / AMOLED-2.06 bench passes**, a one-click **web flasher** for the verified board, and optional alert tones.

## What this fork adds that upstream lacks

[wilcox101-maker/poseidon_adv](https://github.com/wilcox101-maker/poseidon_adv) tracks [Evil0ctopus/poseidon_adv](https://github.com/Evil0ctopus/poseidon_adv) — upstream is the base. The fork-exclusive work, kept as focused commits that replay whole across upstream syncs:

- **Deauth actually goes on air.** The ESP-IDF `ieee80211_raw_frame_sanity_check` filter is identified and defeated — a link-time override on the S3 and a reproducible `libnet80211` binary patch on the C5 — so raw management frames transmit instead of being silently dropped.
- **TRIDENT ESP32-C5 node over ESP-NOW v2.** The entire 5 GHz Wi-Fi + 802.15.4 capability and the v5 wire protocol ([below](#trident-esp32-c5--esp-now-v2)) — nothing like it upstream.
- **GODZILLA detection node** ([above](#godzilla--the-new-detection-node)) — a passive, full-UI node on three ESP32-S3 touch boards, with multi-node detection publishing to the Cardputer, shared Wi-Fi/BLE classifiers and Remote ID decoding from Wi-Fi beacons.
- **Hydra RF cap pin map** — correct PINGEQUA wiring plus shared-SPI arbitration ([below](#hydra-rf-cap-pingequa--works-with-the-bruce-wiring)).
- **Raw AP/STA bring-up hardened** — every `esp_netif` site destroys a stale netif before creating its own, fixing a duplicate-key crash.
- **TX-arm safety system**, the `cardputer-launcher` warning cleanup, CI for both firmwares + native tests, and the release-drift guards.

Counted inventory: [FEATURES.md](FEATURES.md). Live divergence ledger (fork-exclusive commit stack, replayed whole on each upstream sync): [docs/fork-status.md](docs/fork-status.md).

### Milestone timeline (newest first)

| When | Milestone |
| --- | --- |
| 0.9.3 (Dec 2026) | **GODZILLA detection node** — passive Wi-Fi/BLE detection head with radar, Hunt, pocket watch, status and microSD Recon, publishing to the Cardputer over ESP-NOW v2 (detection types 60/61, wire v5 unchanged); one tree for three boards (Waveshare 1.85B, Waveshare AMOLED-2.06, 2.8″ ES3C28P); Cardputer `GODZILLA dets` view; shared BLE / Flock classifiers; Remote ID from Wi-Fi beacons. |
| 0.9.2 (Nov 2026) | C5 **Tier 2** TX/SoftAP suite completes the command surface; **ESP-NOW v2 wire v5** flag day (variable-length, 1024-byte payload); **master TX-arm** switch + residual-hotkey gating; **PUIE UI** (ARMED indicator, C5 dashboard widget, lab-mode shell); C5 in CI + native tests; 2 MB C5 partition; release/partition CI guards; flash-tooling + BOOT-pin (GPIO28) fixes. |
| 0.9.1 (Nov 2026) | C5 **Tier 1** passive suite (probe sniff, deauth detect, client hunt, activity sweep) + read-only diagnostics screen; Zigbee-vs-Thread labelling. |
| 0.9.0 (Nov 2026) | **TRIDENT ESP32-C5 companion node** — the only ESP chip here with 5 GHz Wi-Fi + 802.15.4, driven from the Cardputer over ESP-NOW (5 GHz scan / deauth / PMKID, Zigbee sniff). |
| 0.8.0 (Oct 2026) | Raw-AP/STA bring-up hardened — stale-netif destroy before create (duplicate-key crash fix). |
| 0.6.x (May–Jul 2026) | Broad module growth across Wi-Fi / BLE / Sub-GHz / LoRa / IR / LAN; Argus autonomous handshake-hunting Gotchi. |
| 0.4.0 (Apr 2026) | Wi-Fi deauth goes on air — the `ieee80211_raw_frame_sanity_check` filter defeated (S3 link-time override; reproducible C5 `libnet80211` patch). |
| 0.1.0 (Apr 2026) | Initial focused checkout of [Evil0ctopus/poseidon_adv](https://github.com/Evil0ctopus/poseidon_adv). |

## TRIDENT ESP32-C5 — ESP-NOW v2

The Cardputer drives an external **ESP32-C5** over an ESP-NOW bus (root `5`) to reach the radios the host S3 can't: **5 GHz Wi-Fi and 802.15.4**. A 15-action remote surface (scan, 5 GHz deauth, PMKID, Nuke+handshake, Zigbee sniff, the Tier 1 passive recon, diagnostics, and the Tier 2 beacon spam / CIW / AP clone / Karma) streams results back to the handheld. SaltyJack never routes through the C5.

**ESP-NOW v2 (wire v5) is what makes it practical.** v5 moved the project off the old 230-byte frame cap to **variable-length frames with a 1024-byte payload ceiling** — so a 5 GHz AP scan carries ~23 records per frame instead of ~5, full EAPOL handshakes stop being clipped, and new command payloads have headroom. Both chips log `esp_now_get_version()` at boot. **Flash the C5 and the Cardputer together** — v5 and v4 don't interoperate.

## Hydra RF Cap (PINGEQUA) — works with the Bruce wiring

The Hydra RF cap uses the official **PINGEQUA** pin map for the Cardputer ADV — the **same physical wiring Bruce uses** for that hat, so a Hydra hat set up for Bruce works here unchanged. (Poseidon and Bruce are separate firmwares; Poseidon does not read `brucePins.conf`.)

| Signal | GPIO | Role |
| --- | --- | --- |
| SPI SCK / MISO / MOSI | 40 / 39 / 14 | Shared with the microSD |
| CC1101 CS / GDO0 | 13 / 5 | CS is also LoRa-GNSS GPS UART TX |
| nRF24 CS / CE | 6 / 4 | CE is high-Z when the radio is released |
| microSD CS | 12 | Held high while a Hydra radio owns the bus |

`cc1101_park_others()` holds microSD CS and nRF24 CS high before the CC1101 takes the shared bus, and `gps_resume_if_enabled()` restarts the UART/NMEA poller after release. Definitions: `src/cc1101_hw.h`, `src/nrf24_hw.h`, `src/gps.h`; wiring also in [docs/proposals/cc1101-nrf24-hat.md](docs/proposals/cc1101-nrf24-hat.md). Do not seat Hydra and LoRa together — they share SPI with the microSD.

## Hardware notes & cautions

- **The Stamp-S3A has no PSRAM.** The Cardputer-Adv's module is an **ESP32-S3FN8** — 8 MB flash, 512 KB SRAM, **no PSRAM**. If a PlatformIO board/`board_build` profile enables PSRAM, the build/boot will **flag it** (PSRAM init fails, `getPsramFound()` returns false) — that's expected on this hardware, not a fault. Poseidon requires **no PSRAM** by design: no full-screen animation buffers, fixed/pooled draw state throughout.
- **Software-overhead caution.** The Cardputer app already sits at **~85 % of flash** (~2.83 MB of 3.34 MB) and shares the single **512 KB SRAM** pool with the WiFi/BLE stacks and the display. New features must stay lean — prefer fixed buffers over heap/`String`, keep large assets on the SD card, and watch `System → Heap`. Headroom is small; budget it.

## Deepwater interface

Keyboard-first UI for the 240×135 display: a ~900 ms skippable boot reveal, terminal and carousel layouts, letter-mnemonic menus with `;`/`.` nav and `?` help, early-dismissable notices, and confirmation on destructive actions. `System → Display` toggles motion (`M`), large text (`B`) and ambient decoration (`A`); reduced motion pauses decoration, not live measurements. **Transmitters are always available** — Poseidon is operated as professional RF gear, with no arming step in front of a transmit; **authorized use only** still binds every transmission. No PSRAM required.

**Eleven themes:** POSEIDON (navy/ice/cyan, default), MATRIX, E-INK, SYNTHWAVE, PHANTOM, BLOOD, AMBER CRT, NIGHT CITY, SOLARIS, NORDIC FROST, GHOST PURPLE.

## SaltyJack & networking

Authorized use only — networks and hardware you own or have written permission to test. **STA path** (Cardputer joins an AP): DHCP Starve, Rogue DHCP (STA), Responder, WPAD — works now. **SoftAP path**: Rogue DHCP (AP) via the open `POSEIDON-SaltyJack` AP — works now. **W5500 RJ45**: hardware-ready, driver not wired in this tree — use STA until it lands. **C5**: radio work only, never SaltyJack. Full how-to (STA vs SoftAP, pins, hat conflicts, troubleshooting): [docs/saltyjack-networking.md](docs/saltyjack-networking.md).

## Quick start & install

- **Browser flasher:** [The Dock](https://wilcox101-maker.github.io/poseidon_adv/flash/) (desktop Chrome or Edge) flashes the newest green master build to the Cardputer ADV, TRIDENT C5 or any GODZILLA board, SHA-256 checked, no esptool needed.
- **Standalone (recommended):** web-flash the Deepwater factory image — [docs/flash/](docs/flash/index.html) or [M5Stack WebBurner](https://burner.m5stack.com/). `poseidon-factory.bin` goes at `0x0`; don't factory-flash a Launcher layout.
- **Launcher:** install `poseidon-launcher.bin` via Launcher's app installer. For raw flashing, read the **real** partition table and target the actual slot — don't assume a fixed offset.
- **TRIDENT C5:** web-flash [docs/flash/](docs/flash/index.html), target **TRIDENT — C5** (bins at `0x2000` bootloader, `0x8000` table, `0x10000` app). Flash it **with** the Cardputer so both run v5.
- Full target → use-case → install reference: [docs/firmware-targets.md](docs/firmware-targets.md).
- **Wiki:** setup, keys and screens, troubleshooting, bench status, building and the ESP-NOW protocol, in one place: [wilcox101-maker.github.io/poseidon_adv/wiki](https://wilcox101-maker.github.io/poseidon_adv/wiki/).

## Building & validation

```text
pio run -e cardputer -e cardputer-ota -e cardputer-launcher -e cardputer-launcher-dual
pio run -e godzilla -e godzilla-amoled206 -e godzilla-es3c28p   # GODZILLA: 1.85B, AMOLED-2.06, ES3C28P
pio test -e native-test
idf.py -C c5_node build          # TRIDENT C5 — ESP-IDF >= 5.5, target esp32c5
```

CI builds every Cardputer profile and all three GODZILLA boards, compiles `c5_node/`, and runs the native unit tests (protocol layout included) on each push/PR, so a C5 break surfaces in CI, not at flash time. Release packaging (after building the profiles): `scripts/prepare_deepwater_release.ps1 -Version <x.y.z>` refreshes `release_binaries/` + SHA256 sums. On-device UI smoke test: `scripts/test_deepwater_ui.ps1 -Port COM<n>`.

**Link monitor:** watch the hub, GODZILLA and TRIDENT serial consoles in one decoded, merged timeline in Chrome or Edge: [wilcox101-maker.github.io/poseidon_adv/monitor](https://wilcox101-maker.github.io/poseidon_adv/monitor/) ([guide](docs/link-monitor.md)).

> **C5 build note:** if a local C5 build reports a 1 MB app partition, delete the stale generated `c5_node/sdkconfig` and rebuild — it overrides `sdkconfig.defaults` (which selects the 2 MB custom table), and `idf.py fullclean` does not remove it. A fresh checkout / CI is always correct.

## Acknowledgments & Shoutouts

- **[@Evil0ctopus](https://github.com/Evil0ctopus)** — upstream POSEIDON (fork origin)
- **[@7h30th3r0n3](https://github.com/7h30th3r0n3)** — Evil-M5Project and RaspyJack (SaltyJack LAN toolkit inspiration)
- **[@justcallmekoko](https://github.com/justcallmekoko)** — ESP32Marauder wireless research / promiscuous-mode frameworks
- **[@bmorcelli](https://github.com/bmorcelli)** — M5Burner firmware browser and webflasher
- **[@pr3y](https://github.com/pr3y)** — Bruce hardware reference implementations
- **[@UberGuidoZ](https://github.com/UberGuidoZ)** — Flipper Sub-GHz signal libraries
- **[@M5Stack](https://github.com/M5Stack)** — hardware design and SDKs
- **[Valleytech Custom Solutions](https://github.com/valleytechsolutions)** (Your Pal Kal) — [Dragon Detector](https://github.com/valleytechsolutions/Dragon-Detector) (MIT), whose feature set the GODZILLA node reimplements natively; no Dragon Detector source, binaries or artwork are included

---

## Safety / Authorized Use

**POSEIDON is an educational wireless-auditing lab for security research on hardware and networks you own or have explicit permission to test.**

- Use only on **your own equipment** or systems where you have **written authorization**.
- Do **not** use this firmware for unauthorized access, interference, jamming, or disruption of third-party networks or devices.
- You are responsible for complying with local radio and computer-misuse laws (FCC / Ofcom / ETSI and equivalents).
- Captured data (handshakes, probes, logs) may include personal information — handle it lawfully.

If you are unsure whether a use is allowed, treat it as **not allowed**. See the upstream [Legal & Responsible Use](https://github.com/Evil0ctopus/poseidon_adv/blob/master/docs/legal.html) page for fuller guidance.
