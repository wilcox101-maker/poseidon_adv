# Changelog

All notable changes to POSEIDON are documented here.
Format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
versioning follows [SemVer](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Added
- **Wiki on the Pages site** (`docs/wiki/`) — a 15-page handbook for users and developers: getting started, hub and nodes, the full Cardputer menu reference (generated from `src/menu.cpp`), the GODZILLA guide (with rendered screens), nodes and the link, troubleshooting and FAQ, glossary, safety and legal use, bench status (read live from `docs/progress.json`), build from source, architecture, the ESP-NOW v5 protocol (field tables from `proto.h`), adding a board, and contributing/releasing. Chart Room style (`assets/style.css` + `wiki/wiki.css`); a Wiki link joins the site nav. Docs only.
- **Demo page in the fork's Tide look** — `docs/demo/` now matches the Cardputer ADV running this fork: BRAND's Tide page (navy/teal, sonar scope), the emulated screen in the firmware's Deepwater palette, and a boot that is a JS port of `src/splash_art.h` (the Sonar-sweep splash). Synthwave scene, neon-trident logo and fictional S3 module removed; About credits Evil0ctopus/poseidon_adv as upstream. Page only.
- **The Dock serves current CI builds** — a new `Pages` workflow publishes `docs/` to GitHub Pages after each green master Build, filling The Dock (`/flash/`) with that build's merged 0x0 images for the Cardputer ADV, TRIDENT C5 and all three GODZILLA boards (1.85B and AMOLED 2.06 flagged not bench-verified), plus the Cardputer Launcher app as a download. `tools/build_flash_site.py` writes `firmware.json`, per-board ESP Web Tools manifests and `SHA256SUMS.txt`; the page checks each image's SHA-256 in the browser before writing. No binaries are committed. Needs Pages source = GitHub Actions. Desk only.
- **C5 NODE-HOST Ethernet observability + static-IP fallback (bench)** — the periodic `hello` line on a NODE-HOST build now carries the wired state, e.g. `hello #N ch=1 eth=up ip=192.168.137.50 (static)` / `eth=no-link` / `eth=down (<err>)`, so Ethernet state is visible without catching the boot log (`node_host_eth_status_str`). Bench builds (`C5_BENCH=1`) also get a static-IP fallback: if DHCP gets no lease within ~12 s of link-up, the node takes `192.168.137.50/24` gw `192.168.137.1` (the Windows ICS subnet) so a W5500 wired straight to a laptop works with no router. Stock image unchanged (both gated off by default). Desk only.
- **C5 (TRIDENT) onboard web UI** — an HTTP status/control page served over the NODE-HOST wired Ethernet (`c5_node/main/web_ui.c`, page in `web/index.html`, gzip-embedded). Status: link/IP, time + source, capabilities, ESP-NOW peers, uptime, heap, firmware. Controls `POST /api/cmd?type=…`, which build a `posei_msg_t` and run the **same `c5_dispatch()`** the ESP-NOW recv path uses (no duplicated handlers — `main.c` refactored to share it). Password-capable but **open by default** (NVS `webui`/`pass`; setting one needs no reflash) with an "auth not set" banner; bound to the **wired interface only** (per-request local-IP check) so the offensive SoftAP never exposes it. Off in the stock image (`--gc-sections`); the `C5_BENCH=1` build knob turns on Ethernet autostart + the web UI together, and CI's `c5-node-bench` job builds the merged bench BIN. Pure logic (status JSON, caps, base64, HTTP Basic) is host-tested in `test/test_c5_web`. Desk only — not yet bench-verified.
- **Link monitor** (`docs/monitor/`, on GitHub Pages) — a Web Serial page that opens the hub, GODZILLA and TRIDENT ports at once, labels each from its boot banner, decodes link lines against the v5 protocol table, matches hub TX to node RX, flags HELLO gaps, NO_MEM and unknown commands, and exports masked logs. The table is generated from both protocol headers (`tools/gen_monitor_protocol.py`); CI job `monitor` checks it and runs the parser tests. Desk only.
- **Data-driven README banner** — BRAND's Tide art rendered by `tools/banner.py` from `docs/progress.json` (each item sourced; only recorded bench results count as bench); CI `banner` job runs `--check`.
- **GODZILLA alert log + "with you" time** — a **Log** tile in the hub opens the Alert log: the last 20 priority alerts, newest first (family + address tail, then time raised, how long it had been with you, peak dBm), from PSPE's RAM ring (#220; empty after a boot). Tap an entry to hunt that device if it is still in range; tap the header or swipe down to go back. On Signals, a tracker that has stayed with you a minute or more shows "with you 8m" in amber in place of its radio detail (a 60 s absence starts the count again). Text is pure and native-tested (`test_godzilla_history_view`); Log page and hub host-rendered on all three boards. Not yet bench-verified.
- **GODZILLA Settings screen (hub gear tile)** — the customiser, with the per-family **Alerts** toggles, was built 2026-11-20 but never reachable on a node (so every node alerted on every family). It now opens from a gear tile in the hub, as a full page outside the swipe ring; Done or a swipe down/right goes back (the Alerts subpage first). Only settings with a live effect are shown: Alerts on every board, Case finish on watch boards. The face/accent/background/always-on/pod rows have no consumer until a face dispatcher exists, so they are off behind `GZ_CUST_FACE_ROWS` (default 0). Row choice is pure and native-tested (`test/test_godzilla_cust_rows`); hub and Settings host-rendered on all three boards. Not yet bench-verified.
- **GODZILLA alert → Hunt** — the priority alert overlay now has a **HUNT** button: one tap dismisses the alert, makes that device the hunt target and opens the Hunt screen (from any screen, including the self-test page). A tap elsewhere still only dismisses. The overlay's mini-radar, whose dot sat at a hashed "bearing" a single omni antenna can't measure, is replaced by a strength bar on the Signals list's scale. Alert overlay added to the host render harness. Not yet bench-verified.
- **GODZILLA Hunt for walking** — the backlight stays up while the hunted target is being heard (heard within 10 s; it dims as usual once the target goes quiet or you leave Hunt), which matters on the ES3C28P where nothing else wakes the panel as you walk. The big dBm figure is heat-coloured (cold → hot, quarters of the radar's RSSI range) and the trace carries a dashed peak-hold line at the best reading in the window. The empty state now says to tap a row on Signals (it still described the retired radar dial). `gz_hunt_keep_awake` / `gz_hunt_heat` native-tested. Not yet bench-verified.
- **GODZILLA first-run gesture help card** — shown once per node at boot (and once after upgrading from a v3 settings blob), above the nav chrome, naming the gesture set; only its GOT IT button dismisses it and persists `GZ_UI_FLAG_HELP_SEEN` (PSPE #215, settings v4). Off-button taps keep it up (a priority alert still takes the first tap); swipes are swallowed. Pure core `gz_help.h` native-tested (`test/test_godzilla_help`); host-rendered on all three boards. Not yet bench-verified.
- **GODZILLA P1 navigation chrome** — persistent top bar (screen name, page dots, alert count, link state), a hub launcher, edge arrows and swipe-to-home, across all three boards.
- **`sigdb_drone`** — passive Wi-Fi drone-AP fingerprint matcher (DJI/Parrot OUIs, cited SSID patterns), native-tested. Scan-display wiring pending.
- **RP2040-Zero bench sniffer guide** (`docs/hardware/rp2040-zero-sniffer.md`) — passive W5500 SPI / C1 UART taps for Trident node-host bring-up using gusmanb/logicanalyzer and pico-uart-bridge unmodified, plus `tools/rp2040_sniffer/build_uart_bridge.sh`. Bench tooling only; desk only.
- **ELRS/Crossfire sniffer — first increment** — a pure, native-tested control-link cadence classifier (`elrs_activity.h`) plus the design doc; SX1262 radio glue is a later on-hardware step.

### Verified
- **GODZILLA ES3C28P STATUS no longer reboots** (PR #198, master eb3c5ee) — the owner, 2026-12-05: "Yes STATUS works".
- **GODZILLA ES3C28P stays on the hub through Priority Alerts** (PR #205 at b4c7482) — the C5 log showed HELLO every 5 s and alert publishes about every second with no gaps, and the owner confirmed 2026-12-05 that the node stays in the Cardputer Nodes list through an alert.
- **GODZILLA bench pass on the 2.8″ ES3C28P** — BLE/Wi-Fi detection live, publishing to the Cardputer, UI rendering on device.
- **GODZILLA ES3C28P installs from bmorcelli Launcher** (bench, the owner, 2026-12-05) — the app-only `godzilla-es3c28p-launcher` BIN (slot layout of `support_files/launcher_8Mb.csv`) installed from SD on a Launcher-equipped unit with no size error. Boot after install and the Waveshare 1.85B Launcher BIN are not covered by this result.

### Changed
- **New boot splash — "Sonar sweep"** (BRAND art, style 5B; the owner's pick 2026-12-04). The Cardputer's Deepwater reveal is replaced by an animated sonar scope — trident at the heart, a clockwise sweep with a fading wake, four decorative contacts — painting in the **POSEIDON / ADV / RF TEST LAB** wordmark, a boot strip, the version and an `AUTHORIZED USE ONLY` line. Drawn from `src/splash_art.h` (BRAND's own 5x7 cell font, no third-party fonts) into an off-screen PSRAM `M5Canvas`; two 1.2 s turns (2.4 s), skippable on any key and gated on reduced-motion, with a direct-draw fallback. Contacts are fixed/decorative (no live readings) and carry no node/pod names. Host preview: `tools/render_splash`.
- **Remote nodes are "nodes" again: on air as `NODE-XXXX`, wired W5500 C5 as `BUOY-XXXX`** (the owner, 2026-12-09: "Trident and Godzilla are Nodes and W5500 is a Node:Buoy") — reverses the 2026-12-07 pod naming below. TRIDENT and GODZILLA announce `NODE-` + the last two MAC bytes; a C5 built as a NODE-HOST (W5500 wired, `NODE_HOST_ETH_AUTOSTART`) announces `BUOY-`; Buoy is **in development** (goal: an SPI Ethernet netif on our own W5500 driver). One shared helper, `c5_node/main/node_name.h` (was `pod_name.h`), native-tested in `test/test_node_name`. The hub's Nodes → Status list is headed **NODES** again. The link monitor masks `NODE-` / `BUOY-` names as well as the older `POD-` / `C5-`. Name field only: the hub admits peers by MAC and capability, so pairing and the v5 wire protocol are unchanged; nodes still on a `POD-` build keep working and show their old name until reflashed. Desk only.
- **Remote nodes are "pods": on air as `POD-XXXX`** (the owner, 2026-12-07) — the C5 TRIDENT (was `C5-XXXX`) and GODZILLA (was `GODZILLA` / `GODZILLA28` / `GODZILLA206`) both announce `POD-` + the last two bytes of their Wi-Fi STA MAC, from one shared helper (`c5_node/main/pod_name.h`, native-tested). The hub stays `POSEIDON`. The hub's Nodes → Status list is headed **PODS** and shows each pod's product name (TRIDENT / GODZILLA) from its HELLO role; Diagnostics shows it too. The link monitor masks `POD-XXXX` as well as old `C5-XXXX` names. Wire protocol unchanged (name field only). Needs the C5 and GODZILLA reflashed; desk only.
- **ESP-NOW HELLO renamed "Yo-Ho-Ho"** (the owner, 2026-12-07) — names only, in all ESP-NOW code: `POSEI_TYPE_YOHOHO` / `C5_TYPE_YOHOHO` / `MESH_TYPE_YOHOHO`, `posei_yohoho_t` / `c5_yohoho_t`, `gz_yohoho.h`, log lines (`yo-ho-ho #N ch=C`, `[link] ... yo-ho-ho ok`, `Yo-Ho-Ho 'POD-XXXX' role=`) and on-screen text. Type value 1, struct layout and `POSEI_VERSION` 5 are unchanged, so it is wire-compatible with every flashed v5 hub and node. The link monitor's table is regenerated and its parser reads both the new and the old log wording.
- **Main menu `5` renamed "C5 nodes" → "Nodes"** — label only; hotkey, description and behaviour unchanged.

### Fixed
- **Under-reporting menu blurbs corrected to counted values** — on-device menu strings in `src/menu.cpp` (and the `wifi_ciw.cpp` header) lagged the data tables. WiFi Portal now reports **19** templates (was 16; `s_templates[]`), CIW **108** payloads (was ~120 in the blurb and ~157 in the header; `PAYLOADS[]`), BadUSB **166** total (was 165+), BadUSB Windows **47** (was 44; `BADUSB_WIN_PAYLOADS[]`), Pranks **52** (was 59; the seven `PRANK_*[]` arrays), and KERBEROS now says **U2F + CTAP2** (was "Phase 1 U2F only", though CTAP2 has shipped). Counts recounted from source; `FEATURES.md` notes updated. No behaviour change. Desk only.
- **GODZILLA layout faults** — the top bar's title zone is now as wide as the widest screen name (it was a fixed 56 px, so "SIGNALS" ran into the page dots on the round 1.85B); the Signals filter chips switch to compact labels ("WiFi", ▲ for Alerts) when the full ones would overrun their pills ("Alerts 5" ran off the 240 px ES3C28P). Compact labels native-tested in `test_godzilla_list`; gallery re-rendered. Host only.
- **C5 log spam from peer-node frames** — a live GODZILLA broadcasts its HELLO (type 1) and detection publishes (types 60/61) several times a second; the C5 receives them over broadcast ESP-NOW and printed a paired INFO + `unknown CMD` warning for each. `on_recv` now drops any non-command frame (HELLO, or the C5→S3 response/publish range ≥40) quietly at debug level, before peering the sender or logging — so it no longer needlessly unicast-peers every broadcaster either. Genuine S3→C5 commands are unchanged, and an unrecognized value in the command range still warns. Desk only.
- **GODZILLA ES3C28P dropped off the hub (seen around priority alerts).** Bench serial log (diag build, 2026-12-05): every ESP-NOW send failed with `ESP_ERR_ESPNOW_NO_MEM` and internal RAM sat at ~2 KB at runtime, because ordinary `malloc` (LVGL objects, NimBLE scan results) fills internal RAM before it spills to PSRAM. The node now sends heap allocations of 32 B or more to PSRAM first (`heap_caps_malloc_extmem_enable`), and the ES3C28P's LVGL draw buffers drop from 36 to 20 rows (bench boot: internal free 9 KB -> 23 KB). Serial diagnostics: `[link] send FAIL` with the error name (once per failure streak); build with `-DGZ_LINK_DIAG=1` for a `[link]` line per HELLO (send tally, channel, internal heap) and `[alert] raise/hide`. Verified on device (see Verified).
- **GODZILLA ES3C28P: opening STATUS rebooted the node** (back to Signals, briefly off the link). The first battery read started the ADC driver from the UI task, and its mutex allocation found internal RAM exhausted: `abort()` in `adc_oneshot_new_unit` (bench backtrace, 2026-12-05). The ADC now starts once at boot, before the radios (`gz_power_begin`), and the status line only reads it when that start succeeded. Boot log adds an internal-heap line. Native-tested gate; not yet re-verified on device.
- **Cardputer-Adv display rotation** — board-aware `setRotation` (the Adv panel sits 90° from the original K126); fixes a rotated, width-clipped UI. ABOUT screen rewritten to fit and reflect the 3-node framing.

## [0.9.3] - 2026-12-04

The **GODZILLA detection node** (passive Wi-Fi/BLE head on three ESP32-S3 touch
boards, publishing to the Cardputer over ESP-NOW v2), the **TX-arm interlock
removal**, and the first **ESP-NOW v5-on-silicon** bench pass (A-C, POS-AUDIT-127).


### Changed

- **TX-arm interlock removed (the owner, 2026-12-01).** Poseidon is operated as
  professional RF gear: the transmitting features (WiFi/BLE/Sub-GHz/nRF24/C5
  deauth, jammers, beacon spam, spam/flood, etc.) are now always available,
  with no SAFE/ARMED arming step. Gone: the Settings `[T]` toggle, the red
  `ARMED` status-bar badge, and the persisted NVS arm state. `tx_arm_require()`
  / `tx_armed()` / `tx_arm_set()` are retained as always-allow shims so the
  transmit call sites compile unchanged (a later pass may remove them). The
  **authorized-use-only** hard rule is unchanged. `docs/tx-arm.md` marked
  superseded.

### Added

- **GODZILLA node — bench self-test page (item J) (#155).** A read-only
  SELF-TEST screen, reached by a tap on the Status screen and dismissed by a
  tap, that shows per board capability flag whether each on-board part answered
  and one live reading where fitted: display, touch (last tap), RTC (read +
  oscillator-stopped), IMU (present + motion), fuel gauge / mic (I2C presence,
  voltage where driven), SD (mounted), Wi-Fi frames/s, BLE adverts/s, and the
  ESP-NOW link (HELLO seen / publish age). Pure pass/fail/skip verdict, per-line
  value and serial-line text live in `gz_selftest.h`, native-tested
  (`test/test_godzilla_selftest`); the page is built on the existing
  safe-box / line-height layout. An optional one-line serial summary prints at
  boot behind `GZ_SELFTEST_SERIAL` (default off). Read-only: nothing writes a
  device, NVS, RTC or SD, and nothing new transmits. `docs/godzilla-bench-runbook.md`
  gained a matching first-power-on checklist.
- **GODZILLA node — RX fuzz round 2 (item N) (#157).** The native RX fuzz
  harness (`test/test_godzilla_rx_fuzz`) now also fuzzes the smart-glasses
  classifier (random payloads stay within the three defined levels, a malformed
  advert never flags, and LOW-table company IDs never promote to HIGH),
  `gz_alerts_page.h` (random masks keep the on-count in range, a family toggle
  is an involution, Back / out-of-range rows are no-ops), and `gz_ui_apply.h`
  (the diff of identical settings touches nothing; each field change reports
  exactly its live consumer). Test-only; ID tables read-only, no entry changed.
- **GODZILLA node — live settings apply (#153).** A customiser change to the
  Classic case finish or the alert settings takes effect immediately, without a
  reboot: a pure settings diff (`gz_ui_apply.h`, native-tested) re-applies only
  the consumers that changed, rebuilding the watch dial in place on a finish
  change. Accent, background and face selection still apply at the next boot.
- **GODZILLA node — Alerts settings page (#152).** An "Alerts n/7 on" row in the
  face customiser opens a page of per-family On/Off toggles (Flock, Raven,
  Remote ID, skimmer, camera, glasses, trackers) persisted in the settings mask;
  LE equipment and ALPR are radar-only and have no toggle. Row model
  native-tested (`test/test_godzilla_alerts_page`); render-verified on the three
  boards, with the customiser and Alerts titles moved inside the safe area.
- **GODZILLA node — priority ALERT overlay (detection §4 item 6) (#147; render
  fixes #150).** A full-screen priority alert raised from the node-local radar
  table: HIGH surveillance / recording families (Flock, Raven, Remote ID, card
  skimmer, covert camera, recording smart glasses) raise on first sighting;
  trackers raise only when seen repeatedly; LOW-confidence families never raise
  on their own. Per-device rate-limit and a 60 s auto-clear; a persisted
  per-family enable mask (`gz_alert.h`) silences families. Pure gate
  native-tested (`test/test_godzilla_alert`); overlay UI render-verified on the
  three boards. #150 fixed the overlay glyph, wording and ES3C28P line stacking.
  Passive: reads the radar table only, transmits nothing.
- **GODZILLA node — §4 surveillance / recording classifiers (#141, #142, #144,
  #145, #149; ID corrections #145, #151).** Passive classifiers, each keyed to
  an ID table whose registrants were verified in review against the IEEE OUI
  registry or a Bluetooth SIG-mirrored company-ID list (three look-alike
  entries were removed: 00:0A:B1 GENETEC Corporation, Tokyo; 0x00B6 Meso
  international; and an unrelated Axon), each with a HIGH/LOW confidence (LOW
  never alerts alone): card skimmer by Bluetooth signature (#141), covert / IP camera
  by Wi-Fi OUI (#142), law-enforcement equipment by Wi-Fi OUI (#144, radar-only),
  non-Flock ALPR by Wi-Fi OUI (#145, radar-only), and recording smart glasses by
  Bluetooth SIG company identifier (#149; Luxottica 0x0D53 added LOW in #151). Each is a pure header with a native
  test. Passive: classification only, nothing transmitted or connected.
- **GODZILLA node — customiser-selectable case finish (#146).** The Classic
  watch's case metal (gold or silver) is a persisted, customiser-selectable
  setting (`gz_ui_settings_t.finish`, NVS settings v2), read into the dial
  colours at build. Board-agnostic; geometry unchanged.
- **GODZILLA node — Classic watch face redesign (#143; watch-face text-overlap
  fixes #140).** The Classic face was redrawn dial-only (gold/silver case,
  trident second hand, clipped moon aperture); #140 corrected watch-face text
  overlaps (order B3).
- **GODZILLA node — CMD_TIMESET consumer (#139).** The node applies a time-sync
  pushed by the Cardputer: it sets the hardware PCF85063 RTC and restarts the
  software clock from it, drained on the RTC-owning UI task so a sync lands even
  when the watch face is not visible (RTC boards only). Receive-only: a downlink
  is consumed, nothing new is sent.
- **GODZILLA node — RX fuzz coverage extended (#148).** The native RX fuzz
  harness now also feeds malformed input to the §4 classifiers and the
  CMD_TIMESET decode path, pinning their bounds-safety on the host alongside the
  existing decoders. Test-only.
- **GODZILLA node — three-board bench runbook (#98 §3.6).**
  `docs/godzilla-bench-runbook.md`: per board, the flash and monitor commands,
  the expected boot I2C scan and boot lines, display, touch and SD bring-up
  checks, and what the status screen should read. The ES3C28P is marked
  bench-ready; the 1.85B and AMOLED-2.06 are desk-only until in hand. Also a
  table of standing confirmations: FocalTech 0x38 (the owner-confirmed on the
  ES3C28P), the ES8311 address, the PMIC address, and RTC backup per board.
- **GODZILLA node — BLE Lab screen (#98 §2.4, part b).** A new screen in the
  swipe ring after Hunt (`godzilla_node/main/gz_ui_lab.cpp`): recently heard BLE
  devices, strongest first (re-sorted once a second so rows hold still), one
  decoded line each; devices that announce HID show in teal. Tap a row for its
  last advert decoded field by field; tap again to go back. Rows that fit are
  sized per panel (9 on the round 1.85B, all inside the glass; 10 on the
  ES3C28P; 12 on the AMOLED-2.06). Layout and text are the pure
  `gz_ble_lab_view.h`, native-tested (`test/test_godzilla_ble_lab_view`).
  Passive only: nothing connects, pairs or sends.
- **GODZILLA node — BLE Lab decoder and store (#98 §2.4, part a).** A pure,
  bounds-checked advertisement decoder (`godzilla_node/main/gz_ble_adv.h`:
  flags, names, TX power, appearance, 16/32/128-bit UUID lists, service and
  manufacturer data, HID detection, one-line summary) and a 24-row table of
  recently heard adverts (`gz_ble_lab.h`, least-recently-heard eviction, >31-byte
  payloads kept truncated and flagged), fed from the existing passive scan
  callback through a spinlocked store. Native-tested (`test/test_godzilla_ble_adv`,
  also clean under ASan/UBSan). Passive only: HID reports and GATT need a
  connection, which stays owner-gated, so `src/hid_decode` is not copied. The
  screen follows in part b.
- **GODZILLA node — PCF85063 RTC driver (P2a).** Real-time clock on the node's
  shared touch+RTC I2C bus (`godzilla_node/main/gz_rtc.h`): pure, native-tested
  BCD/time logic (decode/encode with OS-flag + reserved-bit masking, strict
  leap-year validation, Sakamoto weekday, `__DATE__`/`__TIME__` build parse,
  oscillator-stopped seed policy — `test/test_godzilla_rtc`) with the Wire I2C
  read/write on-target only. Boot bring-up seeds the clock from firmware build
  time when the oscillator stopped (cold boot / no backup cell). Passive.
- **GODZILLA node — boot I2C scan labels.** The scan now names the other parts
  on the 1.85B's bus (QMI8658 IMU 0x6B, BQ27220 gauge 0x55, and the audio parts
  at 0x18 / 0x40, the last two inferred) instead of "unknown". Labels only;
  nothing new is driven.
- **GODZILLA node — CST816S touch (P2a).** Capacitive touch on the shared I2C
  bus (`godzilla_node/main/gz_touch.h`) as an LVGL 9 pointer input. Pure,
  native-tested report parse / orientation / name tables
  (`test/test_godzilla_touch`); on-target reads are gated on the INT edge (or a
  finger already down), so the auto-sleeping controller is never polled into
  NACKs. The status screen gains a bench line: chip, last gesture, last point.
  Passive.
- **GODZILLA node — radar screen (P2b).** New home screen: a round radar of
  the node's own published detections (`gz_radar.h` table + geometry,
  `gz_radar_store.*` spinlocked copy, `gz_ui_radar.*` LVGL). Radius from RSSI,
  a stable hashed bearing per address (layout slot, not direction), family
  colours matching the Cardputer GODZILLA view (red surveillance / Remote ID,
  amber trackers), 60 s TTL with a 30 s fade. Tap a dot for a detail card
  (family, RSSI, address, age, hits); swipe left/right for the status screen.
  Original trident glyph. Native-tested (`test/test_godzilla_radar`). Passive.
- **GODZILLA node — pocket-watch face (P2c).** A functional old-fashioned
  watch drawn from LVGL primitives (`gz_watch.h` model, `gz_ui_watch.*` face):
  brass case, crown and bow, ivory dial, Roman numerals (IIII), hour / minute
  hands and a second hand that ticks at 1 Hz. Time runs on a software clock
  resynced from the PCF85063 about once a minute, so it is right across power
  cycles without per-frame I2C. Long-press sets the time (tap upper half =
  hour +1, lower half = minute +1, long-press again writes the RTC, 15 s idle
  cancels); "hold to set" shows until a build-time-seeded clock has been set.
  Screens are now a swipe ring: radar, watch, status; the status screen shows
  the clock. Native-tested (`test/test_godzilla_watch`). Passive.
- **GODZILLA node — microSD + Recon session log (P3).** The TF card comes up
  in SDMMC 4-bit mode (`gz_board.h` pins from the Waveshare wiki) and a
  long-press on the radar starts or stops a Recon session: the node's own
  detections are appended to `/recon/<year>/<MMDDHHMM>.CSV` — a row when a
  device is first seen, then at most one every 30 s while it stays in view —
  with RTC wall time, radio, address, channel / address type, RSSI, family and
  hit count. A writer task owns the card; nothing is written outside a
  session and the card is never formatted. The radar shows `REC n` while
  recording. Model native-tested (`test/test_godzilla_recon`). Passive.
- **GODZILLA node — Hunt view (P3).** A signal meter for one contact: tap a
  dot on the radar, then hold its card, and the new Hunt screen shows that
  device's family, address and radio, its latest RSSI in large type, a
  stronger / weaker / steady trend (newest 5 readings against the 5 before,
  3 dB threshold), and a trace of the last 60 published readings (about a
  minute). It turns "lost" after the radar's 60 s TTL; hold the Hunt screen to
  stop. Fed from the same published batches as the radar, in the same critical
  section. Swipe ring is now radar, hunt, watch, status. Model native-tested
  (`test/test_godzilla_hunt`). Passive; one omni antenna, so it is a strength
  meter, not a direction finder.
- **GODZILLA node — second board: Waveshare ESP32-S3-Touch-AMOLED-2.06 (port
  unit 1).** `godzilla_node/main/gz_board.h` now selects the board at build
  time: the 1.85B map moved unchanged to `gz_board_185b.h`, and the new
  `gz_board_amoled206.h` carries the 2.06 map (CO5300 AMOLED, FT3168 touch,
  PCF85063 RTC, QMI8658 IMU, AXP2101 PMIC, SPI TF slot, keys) with collision
  guards. New `[env:godzilla-amoled206]` and CI row build it **headless** for
  now — radios, ESP-NOW link, publish path and RTC run; display, touch and TF
  arrive in units 2-5 (design: `docs/proposals/2026-11-19-godzilla-amoled206-port.md`).
  The boot I2C scan labels each board's parts, and the 2.06 announces itself as
  `GODZILLA206`. Board map native-tested (`test/test_godzilla_board_amoled206`).
  Passive; 1.85B behaviour unchanged.
- **GODZILLA node — third board: 2.8" ESP32-S3 Display, ES3C28P (map + env).**
  `gz_board_es3c28p.h` (ILI9341V SPI LCD, FT6336G touch, SDMMC TF, ES8311 +
  amp, battery ADC, RGB LED) selected by `-DGZ_BOARD_ES3C28P`;
  `[env:godzilla-es3c28p]` + CI row. The TF slot and Recon writer run from
  day one (same SDMMC driver as the 1.85B, other pins); the UI is headless
  until the display / touch units. Boards now declare each I2C part with
  `GZ_BOARD_HAS_RTC / _IMU / _GAUGE / _MIC_ADC`; an absent part has no address
  macro, so code can't reach it (no RTC here: the clock starts unset and the
  RTC's I2C half is compiled out). The speaker amp is driven off first thing
  at boot. HELLO `GODZILLA28`. Map native-tested
  (`test/test_godzilla_board_es3c28p`). Passive.
- **GODZILLA node — FocalTech touch driver (FT3168 + FT6336G).** One parser
  and driver (`godzilla_node/main/gz_touch_ft.h`) for both new boards' touch
  controllers: the 0x02..0x06 report in one read, the event flag mapped onto
  the shared point type, idle / over-count / lift-up treated as released, 12-bit
  coordinates clamped to each board's panel. `gz_touch.h` stays the entry point
  for every board and picks the driver by `GZ_BOARD_TOUCH_FT`; the CST816S
  path on the 1.85B is unchanged. Read-only (no controller register written);
  a controller that does not answer is logged and skipped, never fatal. The
  status screen uses the new board-neutral `gz_touch_found()` /
  `gz_touch_name()`. Native-tested (`test/test_godzilla_touch_ft`, plus a 410x502
  clamp case in `test_godzilla_board_amoled206`).
- **GODZILLA node — one geometry source for the UI.** `godzilla_node/main/gz_geom.h`
  derives every screen size from the board's `GZ_LCD_WIDTH / HEIGHT / ROUND`:
  radial parts (radar dial, watch face) scale with the safe radius
  `min(W, H) / 2`; top-anchored layouts (Hunt) keep their design y positions,
  centred on the panel, with widths clamped (the radar card is 232 px on the
  240 px ES3C28P). Radar, Hunt, watch and the status column now read it in
  place of fixed 360 / 180 numbers. On the 1.85B every value is identical
  (pinned by `test/test_godzilla_geom`, which also checks the layouts fit all
  three panels). Fonts are not scaled.
- **GODZILLA node — QMI8658 IMU, read-only and board-aware.** `godzilla_node/main/gz_imu.h`
  brings up the 6-axis IMU on the 1.85B and the AMOLED-2.06 (WHO_AM_I `0x05`
  is the boot proof) and shows `IMU still|moving | rot N` on the status screen.
  The Wire half exists only where `GZ_BOARD_HAS_IMU` is 1, so the IMU-less
  ES3C28P has no IMU code at all, and nothing fabricates motion. Rebuilt from
  the closed #85 with its register map and tested math, plus three fixes: the
  driver state is one C++17 inline object across files (the status screen
  previously read a per-file copy that stayed 0), orientation has real
  hysteresis (a 0.2 g switching margin), and a held orientation is folded to
  0..3. Native-tested (`test/test_godzilla_imu`, 7 tests; #85's gyro
  full-scale test was one LSB out and is corrected). The scan now labels 0x6B
  `QMI8658 IMU`.
- **GODZILLA node — display back ends for the AMOLED-2.06 (CO5300) and the
  ES3C28P (ILI9341V).** One back end per board behind the unchanged
  `gz_display.h` API, chosen by `GZ_BOARD_DISPLAY`: `gz_display_co5300.cpp`
  (QSPI, 22-column gap, brightness by DCS 0x51 starting at 0) and
  `gz_display_ili9341.cpp` (4-wire SPI with D/C, software reset because the
  panel reset is on EN, GPIO45 backlight). Both reuse the vendored
  `esp_lcd_st77916` driver with vendor init tables in
  `godzilla_node/main/gz_panel_tables.h`; no new library. The port envs now
  build their back end; their UI switches on in the next unit. Tables and
  selection native-tested (`test/test_godzilla_panel`).
- **GODZILLA node — full UI on the AMOLED-2.06 and the ES3C28P.** Both boards
  now run the radar, Hunt and status screens at their own resolution, with
  touch (FT3168 / FT6336G); the 2.06 adds the watch. Features follow the
  board's parts, never faked: the ES3C28P has no RTC, so its swipe ring is
  radar, hunt, status and the watch is compiled out; the radar's Recon
  controls appear only where the TF slot is driven (1.85B, ES3C28P; the 2.06's
  SPI slot is a later unit). On the AMOLED the panel dims after 60 s untouched
  and a touch restores it (burn-in care). The status screen names the panel
  on the new boards.
- **GODZILLA node — Recon on the AMOLED-2.06 (microSD over SPI).** The TF bus is
  now chosen per board by `godzilla_node/main/gz_sd.h`: SDMMC 4-bit on the
  1.85B and ES3C28P, SPI on the 2.06 (its own SPI3 host; the display holds
  SPI2), both bundled with the Arduino core. The Recon writer is otherwise
  unchanged and still never formats a card. All three boards now record.
- **GODZILLA node — battery readout on the AMOLED-2.06 and the ES3C28P.**
  `godzilla_node/main/gz_power.h` puts a power line on the status screen,
  read-only and showing only what the hardware measured. The 2.06 reads its
  AXP2101 PMIC (VBUS, battery present, charging state; percentage and voltage
  only when the PMIC's own gauge / ADC are already running, since enabling them
  takes a write and the PMIC is never written). The ES3C28P reads its battery
  divider on IO9 (2:1, R14 / R15 200 k from the schematic), as volts only, with
  no guessed percentage. Native-tested (`test/test_godzilla_power`).
- **GODZILLA node — idle dim and wake on every board.** The screen dims after
  a minute without activity and comes back on a touch or, on the boards with
  an IMU (1.85B, 2.06), when the node is picked up. It dims lower on the
  AMOLED (burn-in care). One build constant disables each:
  `GZ_UI_DIM_AFTER_MS 0` never dims, `GZ_UI_WAKE_ON_MOTION 0` wakes on touch
  only (`godzilla_node/main/gz_wake.h`, native-tested in
  `test/test_godzilla_wake`). Auto-rotate is not included.
- **GODZILLA node — singular / plural count labels.** The radar card, Hunt and
  Recon labels now read "1 hit", "1 sample", "saved 1 row" instead of "1 hits"
  and so on (`godzilla_node/main/gz_fmt.h`, native-tested in
  `test/test_godzilla_fmt`).
- **GODZILLA node — Hunt footer fits the 240 px ES3C28P.** The two lines under
  the trace no longer crowd or overlap on the narrow panel: they sit in a
  stacking column (a wrapped line pushes the next one down), and narrow panels
  use a compact wording (`-80..-52 dBm | 60`, `12s ago | hold: stop`). Wider
  boards keep the full text. Layout from `gz_geom.h`, native-tested at 240x320.
- **GODZILLA node — screen auto-rotate from the IMU.** The UI turns to match how
  the node is held: all four quarter-turns on the square 1.85B, upside-down
  only on the 410x502 AMOLED-2.06 (its layout is fixed to portrait), none on
  the IMU-less ES3C28P. Touch follows automatically. `GZ_UI_AUTO_ROTATE 0`
  turns it off and `GZ_UI_ROT_REVERSE 1` flips the quarter-turn direction
  (`godzilla_node/main/gz_rotate.h`, native-tested in `test/test_godzilla_rotate`).

### Changed

- **GODZILLA node — customiser list geometry extracted; dead Alerts scroll
  removed (item M) (#156).** The customiser main-page and Alerts-subpage row
  geometry (title line, row origin, row height, tap-y → row, footer y) moved out
  of `gz_face_customiser.cpp` into one pure, host-tested `gz_cust_layout.h`,
  native-tested (`test/test_godzilla_cust_layout`) for all three boards'
  `GZ_LCD_WIDTH/HEIGHT/ROUND`: title and footer inside `gz_safe_box`, no row
  overlaps the title, every row at least the montserrat_14 line height, and a
  tap on each drawn row round-trips back to it. The dead Alerts-list scroll
  (marked scrollable on non-clickable parents, so it could not drag on device)
  was removed, the test asserting all rows fit every current board. No on-device
  behaviour change.

## [0.9.2] - 2026-11-16

Release that completes the C5 command surface, lands the ESP-NOW v2 (wire v5)
flag day and the master TX-arm safety system, and brings in the first wave of
PUIE UI work. The one item still owed is the on-device validation pass
(`docs/hardware-validation.md`): confirm `esp_now_get_version()` reports 2 on
both chips. Wire protocol `POSEI_VERSION == C5_VERSION == 5`.

### Added

- **PUIE UI — ARMED indicator, C5 live-dashboard widget, lab-mode shell.** An
  unmistakable ARMED/SAFE state in the status bar (no longer just a thin red
  separator); a reusable C5 live-dashboard widget so new C5 features drop into a
  shared screen; and the lab-mode UI shell (`labmode.h`) — the first scaffolding
  toward guided educational exercises.
- **C5 GPIO-expander design spec** (`docs/specs/2026-11-16-c5-gpio-expander-design.md`)
  — remote GPIO read/write over ESP-NOW v2 as a batched, additive-to-v5 command
  (design only; UI handed to PUIE).
- **Hardware-validation runbook** (`docs/hardware-validation.md`) — turnkey
  POS-AUDIT-127 procedure for the v5 on-device gate.
- **Release-metadata + partition CI guards.** `tools/check_release_consistency.py`
  (a `consistency` CI job) asserts the firmware version, web-flasher manifests,
  and wire `proto-v<N>` agree; the c5-node CI job byte-diffs the committed
  partition table against the one ESP-IDF rebuilds from `partitions.csv`.
- **Technical risk register** and an Asterisk-2 depth/integration plan (project docs).
- **C5 Tier 2 commands (BEACON_SPAM / CIW / APCLONE / KARMA).** The four
  previously stubbed C5 handlers are implemented: 5 GHz/2.4 GHz beacon spam and
  SSID-injection fuzz beacons (raw-TX via `wifi_tx_raw`, no `libnet80211` patch
  needed for beacon subtypes), plus AP-clone and Karma SoftAP honeypots
  (`beacon_spam.c` / `ciw.c` / `apclone.c` / `karma.c`, shared `beacon_tx.*` and
  `softap.*`). Each has a Cardputer screen under `C5 nodes` (`b` / `c` / `o` /
  `k`). Every `POSEI_TYPE_CMD_*` now has both a node handler and a UI — nothing
  is stubbed. Band 1 is code-complete.
- **C5 node CI build.** A new `idf.py build` job (ESP-IDF `release-v5.5`, target
  `esp32c5`) compiles `c5_node/` on every push/PR and uploads the binary — the
  ESP-IDF tree was previously never built in CI. Plus `test/test_proto`, native
  Unity tests pinning the v5 header layout and wire-size math.
- **Master transmit-arm safety switch** (`tx_arm.*`). A global SAFE/ARMED
  switch that must be deliberately armed before any offensive RF transmission
  can start — `menu_execute_action()` refuses to launch a gated action while
  SAFE, with a confirm to arm and an always-visible red status-bar cue. Gates
  WiFi / BLE / Sub-GHz / nRF24 **and the C5** TX actions (deauth, beacon spam,
  CIW, AP clone, Karma, nuke); passive scan/sniff/detect are not gated. State
  persists in NVS. See `docs/tx-arm.md`. **Residual inline-TX paths now gated
  too** — the in-feature deauth hotkeys in `wifi_clients` (d/D), `wifi_clients_all`
  (d/D unicast, x/X broadcast) and `wifi_pmkid` HUNT, plus the Argus/triton and
  WiFi+BLE-combo auto-deauth paths (added to the gated-launch table). The gate
  always sits on the user action on loopTask, never inside a TX task (invariant
  I1). IR pranks remain the one known ungated path.

### Changed

- **ESP-NOW v2 (wire protocol v4 → v5) — flag day.** `POSEI_PAYLOAD_MAX` raised
  230 → 1024 and the frame made **variable length**: `payload_len` moved into
  the 10-byte header and widened to u16, and senders transmit only
  `header + payload_len` bytes, so small control frames stay tiny while large
  responses use the headroom. Requires ESP-NOW v2 (auto-negotiated on ESP-IDF
  >= 5.4, which both chips run); both firmwares log `esp_now_get_version()` at
  boot to confirm. Unblocks untruncated EAPOL/WPA3-SAE and lifts RESP_AP from 5
  to ~23 records/frame (the likely fix for the "Scan 5G+2G slower" note).
  `_Static_assert`s on both sides now pin every payload struct to the ceiling.
  **FLAG DAY: both chips must run v5 — a v4 peer is rejected on the version
  check.** Not yet hardware-validated.
- **C5 single-radio safety.** Starting any TX/SoftAP command now stops the other
  TX/SoftAP jobs first; `softap.c` adopts the destroy-stale-then-create netif
  convention (CHANGELOG 0.8.0).
- **C5 peer admission by capability, not role** (phase1-infra). Dropped the
  `role != 1` gate in `handle_hello` that rejected every non-C5 board from the
  peer table; admission now tracks whatever radios a node advertises
  (`has_5g` / `has_ieee802154`), so a C6 / C3 / S3+PSRAM node can join the same
  ESP-NOW bus. Behavior-neutral on the current single-C5 pair.

### Fixed

- **C5 error-handling hardening.** NULL-checked the one unguarded allocation
  (the WS2812 RMT encoder in `led_fx.c`, plus teardown of a half-built encoder)
  and checked every previously-ignored `xTaskCreate()` return — most importantly
  the scan task, whose silent spawn failure used to leave scanning wedged as
  "busy" until reboot. Failure-path only; the success path is unchanged.
- **C5 partition headroom.** The node image had reached ~93.6% of its 1 MB
  factory partition after v5 + Tier 2; a custom partition table grows it to
  2 MB (~47% used) with every offset unchanged, so NVS survives and the
  documented flash offsets still hold. Note: a local build also needs a stale
  generated `c5_node/sdkconfig` removed (not just `fullclean`) to pick up
  `CONFIG_PARTITION_TABLE_CUSTOM` from `sdkconfig.defaults`; a fresh checkout
  (CI) gets 2 MB automatically.
- **Flash tooling corrected.** Regenerated the committed C5 `partition-table.bin`
  to the 2 MB layout, fixed the web-flasher manifest version/`proto` strings, and
  corrected the C5 recovery BOOT-pin to **GPIO28** (was mislabelled G0 / GPIO9)
  across `install.html` / `testers.html` / `flash/index.html`. Added an inline
  recovery section to the standalone flasher.

## [0.9.1] - 2026-11-05

Phase 1 Tier 1 release: the passive C5 node features and their Cardputer UI,
plus a C5 diagnostics screen and a dashboard-radar cleanup. Validated on
hardware (C5 + Cardputer). No wire-protocol change — `POSEI_VERSION ==
C5_VERSION == 4` is untouched, so a 0.9.0 C5 node interoperates, though the new
passive features need the 0.9.1 C5 firmware to respond.

### Added

- **C5 passive features (Tier 1).** Probe-request sniffer, passive deauth/
  disassoc detector, client (STA) hunt, and a per-channel frame-activity sweep,
  each as a C5 handler (`probe_sniffer.c` / `deauth_detect.c` / `clients_hunt.c`
  / `spectrum.c`) plus a live Cardputer dashboard (`C5 nodes` → `r` / `w` / `h`
  / `a`). The Zigbee sniffer now labels frames Zigbee-vs-Thread (best effort).
- **C5 diagnostics screen (`C5 nodes` → `g`).** Read-only per-node RSSI, free
  heap, last-seen, capability badges, ping RTT, and latest channel/frames —
  built from data already on the wire (HELLO / PONG / STATUS). Zero protocol
  change; `p` re-pings.
- **Tier 2 prep.** Shared sniffer-job scaffold + run-length safety watchdog
  (`c5_job.h`), a documented raw-TX entry point (`wifi_tx_raw`), and a
  capability-routing marker.

### Changed

- **Dashboard radar standardized + enlarged.** One upper-right radar
  (`ui_dashboard_radar`), doubled and positioned clear of the top banner,
  drawn after each screen's content so it is no longer clipped.

### Fixed

- C5 node image rebuilt from the hardware-validated Tier 1 source; Cardputer
  and C5 0.9.1 binaries published on the v0.9.1 GitHub release.

## [0.9.0] - 2026-11-05

TRIDENT C5-node release. The Cardputer source revision bumps `0.8.1 → 0.9.0` (per `C5_NEXT-PHASE_PLAN.md`) once for the whole C5 hardening pass. Cardputer factory, Launcher app-only, and dual-app images are now **built at 0.9.0** and published under `release_binaries/` and on the [v0.9.0 GitHub release](https://github.com/wilcox101-maker/poseidon_adv/releases/tag/v0.9.0), alongside the C5 companion firmware under `c5_node/`. No Cardputer-facing contract (saved files, menu keys) or wire protocol (`POSEI_VERSION`) changed, so this is a minor bump.

### Added

- **Reproducible C5 deauth-blob patch — `tools/patch_libnet80211.sh`.** The ESP32-C5's IDF 5.5 `libnet80211.a` filters management subtypes 0xA/0xC inside `ieee80211_raw_frame_sanity_check`, and `esp_wifi_80211_tx()` still returns `ESP_OK` while silently dropping the frame — so an unpatched build *looks* like deauth works (status counter climbs) while transmitting nothing. The Cardputer's link-time symbol override doesn't work on the C5 because the caller and the sanity check live in the same object file, already internally resolved before our object is considered. This script binary-patches the function to unconditionally return 0 (`li a0,0; ret`, NOP-padded) in place in the toolchain's archive: it parses the `ar` format and the member's ELF section/symbol tables in pure Python (needs only `python3`), overwrites the function at its absolute archive offset length-preservingly, backs up to `.bak`, and verifies from disk. It deliberately does **not** use `ar` extract/modify/re-insert — that round trip was not byte-stable under the Windows riscv toolchain and silently rolled back every patch. Idempotent and refuses to guess. Previously a hand-patch on the maintainer's machine; a fresh clone shipped a C5 whose deauth did nothing. Must be run before a `c5_node` build — see `c5_node/README.md`.
- **Feature inventory.** `FEATURES.md` counts the menu rows, radio paths, Hydra pin map, SaltyJack STA/SoftAP tools, themes, screensavers, and PlatformIO environments in this tree. The README links it. The W5500 stays pinout-only there.

### Fixed

- **C5 deauth had no stop path (POS-AUDIT-119).** A targeted or broadcast burst (up to 60 s from the Cardputer's live dashboard) ran to completion regardless of `CMD_STOP` — ESC/pause on the Cardputer did nothing until the full duration elapsed. `wifi_attacker_deauth_stop()` now exists and `CMD_STOP` calls it; both TX loops poll a per-attack `stop` flag every frame. The restart path (119b/c/d) adds single-active-attack ownership (`s_ctx`) so a duplicate `CMD_DEAUTH` can't spawn a second task fighting the first over the radio, a binary-semaphore handshake so a restart waits for the outgoing task to fully exit (not just notice stop) before re-running setup — closing a window where a slow old task's channel/promiscuous setup could land *after* the new task's and silently retarget the live burst — and a spawn-failure unwind so a failed `xTaskCreate` can't wedge every later call behind the restart timeout forever.
- **C5 WiFi scan hung the Cardputer on heap pressure (POS-AUDIT-121).** If the AP-records `malloc` failed after APs were found, `wifi_scanner_run()` returned with no reply; the Cardputer — which tells "in progress" from "done, zero results" purely by waiting for the empty `RESP_AP` terminator — hung until its own UI deadline. It now logs the failure and sends the zero-payload `RESP_AP` so the failure surfaces immediately.
- **C5 Zigbee sniffer could panic the chip on restart (POS-AUDIT-120).** `esp_ieee802154_enable()` is refcounted; `zb_sniffer_stop()` already guarded `disable()` against a double-call, but a second `CMD_SCAN_ZB` while a sniff was active (retransmit, or re-picking the feature) called `enable()` again unconditionally — the mirror-image refcount hazard. `enable()` now fires only on the real stopped→running transition; channel/filter/promiscuous/receive still re-apply every call so a restart can retarget channel or hop mode.
- **`cardputer-launcher` compiler warnings.** Project sources no longer trip volatile increment, deprecated NimBLE/Network, format, misleading-indentation, comment, or unused-symbol diagnostics. Runtime behavior is unchanged, including the Hydra pin map. Two warnings remain in the pinned SmartRC-CC1101 driver, which is not patched in-tree.
- **C5-feature stack-canary panic/reboot on live hardware (POS-AUDIT-125).** `feat_c5_pmkid_5g()` and `feat_c5_nuke_5g()` each carried one or more `c5_ap_t[64]` (~2.7KB) and/or `c5_saved_set` (~1KB) buffers as plain stack locals, stacked through the menu call chain (`loopTask -> loop -> menu_run -> run_submenu x2 -> menu_execute_action -> feat_c5_*`). On real hardware, entering PMKID 5G or Nuke 5G+HS with live C5 scan results cached tripped a `Stack canary watchpoint triggered (loopTask)` panic, rebooting the Cardputer mid-session (the C5 link itself never dropped; the reboot just re-established it, which read as "drops and reconnects"). The affected locals in both functions (and in `c5_collect_5g()`, which both call into) are now `static`, removing them from the stack; the `c5_saved_set` locals are explicitly re-zeroed on each entry since a `static` local's `= {}` initializer runs only once. `CONFIG_ARDUINO_LOOP_STACK_SIZE` was also raised from Arduino's 8192-byte default to 16384 as additional headroom. Confirmed via a full live hardware sweep: Status, Scan 5G+2G (incl. the AP-detail `ENTER` path), Zigbee sniff, Deauth 5G (through a complete live burst), PMKID 5G, and Nuke 5G+HS all run clean with stable free heap across repeats.
- **Nuke 5G+HS headline clipped to its last couple characters (POS-AUDIT-126).** The "5 GHz NUKE" banner's centering math called `d.textWidth(headline)` *after* `d.setTextSize(3)`, then multiplied the result by `3` again -- `textWidth()` already returns the width scaled by the active text size, so the extra `*3` tripled it. The inflated width pushed the centering offset far negative, drawing the headline mostly off the left edge of the screen with only its tail end ("K"/"E") visible. Removed the redundant multiplier.

### Changed

- **C5 sanity-check bypass is now a documented toolchain patch.** `c5_node/main/CMakeLists.txt` and `c5_node/README.md` record that the bypass is the `tools/patch_libnet80211.sh` binary patch applied to the ESP-IDF install, not an in-tree source override. The dead `wifi_sanity_override.c` source and its `--wrap` / `--allow-multiple-definition` link flags (neither of which worked on the C5) are gone.
- **Fork tracking note.** README records the Hydra pin, shared-SPI, and GPS fixes, the SaltyJack networking how-to, and the warning cleanup that I keep while tracking Evil0ctopus/poseidon_adv. Later upstream syncs should land those as separate commits and leave published `master` history in place. Ownership notes in the Markdown are in the first person.
- **Upstream credit.** Present-facing docs name Evil0ctopus/poseidon_adv as the tree I track. I removed the previous upstream host from links and from the burner catalog. Older factory images that were never republished are no longer listed in `docs/m5burner.json`. The About screen names that same upstream. The 0.9.0 package build refreshes the shipped binaries, so they now carry the current About string.

## [0.8.1] - 2026-10-29

Fork revision. Tracks [Evil0ctopus/poseidon_adv](https://github.com/Evil0ctopus/poseidon_adv). Hydra RF Cap fixes stay on top of upstream. Not a separate product.

### Fixed

- **Hydra pin map.** CC1101 is CS 13 / GDO0 5 and nRF24 is CS 6 / CE 4 on the shared SPI bus (SCK 40, MISO 39, MOSI 14, microSD CS 12). An earlier combo-hat map (CC1101 CS 15 / GDO0 13, nRF24 CS 4 / CE 3) talked to the wrong GPIOs. GDO0 is not a GPS pin and is not driven as a chip-select.
- **Chip-select idle.** CC1101 CS and nRF24 CS stay high after init failure and after the nRF24 session ends, so a floating select cannot answer later SPI. nRF24 CE stays high-Z (that pad is LoRa DIO1 on the other hat).
- **GPS restore.** GPIO 13 is the LoRa-GNSS UART TX and the CC1101 chip-select. Bring-up still calls `gps_end()` before driving it. Restore now restarts the NMEA poller as well as the UART, and only when the user had GPS enabled.

## [0.8.0] - 2026-10-03

### Added

- **Deepwater UI:** shared bounded headers/text, pixel-aligned domain icons,
  scrollable help, paged shortcut footers (`Ctrl+/`), and System > Display
  controls for reduced motion, large text and ambient decoration.
- **UI validation:** native production-layout tests, a cancel-only Windows
  serial smoke test with preference restoration, paint timing, retained-heap
  checks and checksummed LCD readback. Added a build profile for the development
  device's verified dual-app Launcher partition layout.
- **Morse listen + decode:** the Morse tool now has two modes (S=send, L=listen). Listen mode records through the mic, auto-calibrates against ambient noise, and live-decodes incoming dot/dash tone timing back into text on screen; the dot-length unit self-tracks the sender's speed.
- **Defensive Monitor: GPS-tagged WiGLE CSV + live wifi/ble device counters.** DefMon's existing WiFi+BLE time-slicing now also exports every newly-seen WiFi AP to a GPS-tagged WiGLE v1.6 CSV (same schema as Wardrive's, drops into the same upload flow) alongside its anomaly JSONL log, and the screen shows uncapped running totals of distinct WiFi networks and distinct BLE devices seen this session. GPS auto-starts if the user has already opted in (same NVS flag as Wardrive). Real live BLE counting *inside Wardrive itself* was attempted and reverted — see Fixed section; DefMon is the right tool for combined WiFi+BLE because it doesn't carry Wardrive's GPS+SD+AP-table baseline overhead.

### Fixed

- **UI fit and redraw:** root satellite/count overlap removed, WiFi/BLE/file
  selections use theme colors, names fit their columns, help no longer loses
  off-screen paragraphs, and clears no longer silently skip legitimate redraws.
  Theme saves report storage failure instead of claiming success.
- **SaltyJack icon sizing and grid paging:** replaced overlapping 24px sprites
  with theme-aware 16px procedural glyphs; all tools are reachable across grid
  pages rather than allowing selection to disappear off-screen.
- **Wardrive stuck at the AP cache cap (96):** once the in-RAM AP table filled, eviction required a "clean" (already-flushed) victim slot. Rows that never got a GPS fix are never flushed (by design, to avoid null-island CSV rows), so without a GPS lock every slot eventually became permanently dirty and no new AP could ever be added again — the AP counter froze and wardrive looked hung. Eviction now also allows recycling dirty-but-no-GPS slots (they were never going to produce a valid CSV row anyway), and a full table of genuinely pending GPS-tagged rows now forces an immediate flush instead of waiting up to 3s.
- **Two unreachable menu items:** `MENU_BLE` assigned hotkey `d` to both "Drone RID" and "Salty Deep" (Salty Deep was unreachable); `MENU_NET` assigned `w` to both "Ping Sweep" and "WPAD Abuse" (WPAD Abuse was unreachable). Found via static hotkey-collision audit of the whole menu tree. Salty Deep is now `v`, WPAD Abuse is now `z`.
- **Crash: chaining raw-AP WiFi features back to back rebooted the device.** Portal / Evil Twin / AP Signal Test / Karma / Beacon Spam / CIW / AP Clone all bring up their own `esp_netif_create_default_wifi_ap` or `_sta` netif, several with only a fragile "does it already exist" guard (or, in CIW's case, no guard at all). Running several of these in the same session without an intervening reboot hit `assert failed: esp_netif_create_default_wifi_ap/sta ... duplicate key`, hard-crashing and rebooting the device. Found via an automated full-menu sweep test over the serial harness. Every raw-AP/STA bring-up site now unconditionally destroys any stale netif before creating its own instead of trusting an existence check.
- **BLE controller memory stuck resident after a failed NimBLE init.** `radio_switch(RADIO_BLE)`'s failure path only checked `NimBLEDevice::isInitialized()` before deciding whether to release the Bluetooth controller — but `NimBLEDevice::init()` can fail *after* `esp_bt_controller_init()` already succeeded, leaving the controller status at INITED while NimBLE's own flag stays false. That combination meant a failed BLE bring-up (common under memory pressure — Bluetooth needs ~60KB contiguous) permanently stole ~50-60KB for the rest of the boot, starving the very next WiFi/BLE init attempt. Found while adding BLE device counting to Defensive Monitor. Fixed by force-releasing the controller whenever `esp_bt_controller_get_status()` isn't IDLE, regardless of NimBLE's own initialized flag. Benefits every feature that calls `radio_switch(RADIO_BLE)`.

### Changed

- **POSEIDON now uses Deepwater:** navy/ice/cyan with restrained lavender, cleaner
  Terminal and Carousel layouts, optional ambient (new default off), and an
  automatic ~900 ms trident boot reveal with immediate key skip. Existing theme
  IDs, shortcuts and saved preferences are preserved.
- **UI responsiveness:** removed full-body menu-slide allocations and full-screen
  event canvases. Notices are bounded and dismissible; event panels keep their
  service callback ticking. Large text extends beyond notices to menu labels,
  WiFi/BLE results and help. Layout changes immediately reopen the root.
- **SaltyJack visuals** use the shared palette, footer paging and scrollable help;
  entering it no longer adds a second boot splash. Destructive settings and file
  deletion now require an explicit confirmation.
- **Reclaimed ~9.6KB of static RAM** (205,860 -> 196,068 bytes used, verified via build report) by trimming two oversized static tables that were never the actual bottleneck for real capture correctness:
  - `triton.cpp`: `CAPTURE_Q` (deferred hashcat-line SD-write queue) and `WDR_Q` (deferred wardrive-CSV row queue) both reduced from 8 slots to 4. Both queues already drop-on-full as an accepted degradation path (documented in the code) rather than blocking the WiFi task, so halving the depth changes nothing about correctness — it only slightly lowers the burst size that can queue before a drop, which in practice never gets close to 4 in normal hunting sessions. Saves ~4.5KB.
  - `usb_guard.cpp` (Cable Guard): `UG_MAX` (before/after AP scan table size) reduced from 64 to 32. `ug_scan()` already bounds its output to this cap, so the only behavior change is that a very dense AP environment (>32 visible networks) now keeps the strongest 32 per scan instead of 64 — the delta-detection logic (comparing before vs. after) is unaffected in the common case. Saves ~5.3KB.
  - Deliberately did **not** touch `s_emit_line`/`s_emit_pmk` (sized to the computed worst-case hashcat-22000 line length, ~713 bytes, with headroom — shrinking further risks silently truncating real captured handshake data), `BS_N` (BSSID->SSID cache, shrinking it would mean more captures land with a blank ESSID until a fresh beacon is seen), or `M1_N` (in-flight M1/M2 pairing slots, shrinking it risks missing real handshakes in busy multi-AP environments). These carry real functional risk and were not worth trading for RAM.
- **Recovered another ~10.8KB of static RAM without reducing live capture buffers:** C5 result caches now allocate only while C5 is active and are freed on stop (same capacities retained), while the already-bounded C5 result lists were reduced modestly, MIMIR's AP list changed from 64 to 32, and the BLE scan display list changed from 48 to 32. Static RAM is now 185,036 bytes (56.5%), down 20,824 bytes from the original 205,860-byte baseline. The device reports 103KB free / 57.3KB largest contiguous at the menu. Hardware validation showed standalone BLE and the actual Defensive Monitor WiFi-to-BLE phase both succeed with `NimBLEDevice::init() -> 1`; the C5 allocation failure paths free every partial allocation.

### Known issue (not yet fixed)

- System > Layout (`feat_menu_style_toggle`) crashed once during the sweep with `assert failed: xQueueSemaphoreTake queue.c:1713 (pxQueue->uxItemSize == 0)` — a FreeRTOS semaphore-take called on a handle that's actually a data queue. Did not reproduce in 10 isolated attempts, nor in 6 further attempts after deliberately re-recreating the same heap fragmentation (~14.5 KB free / 7.7 KB largest block) that preceded the original crash. Layout itself contains no queue/semaphore code (it only reads/writes an NVS pref and enqueues one SFX toast) and grep found zero direct `xSemaphoreTake`/`xQueueCreate` misuse in the codebase, so the likely cause is a rare cross-task race inside a library (SFX player task vs. I2S Speaker/Mic, or NVS) rather than a bug in Layout. Needs a live GDB/core-dump session to pin down further.
  - Decoded the panic's own backtrace with `addr2line` (no coredump needed — the panic handler already prints one over serial): the real call chain is a menu toggle feature -> `Preferences::begin()` -> `nvs_open_from_partition` -> `nvs_flash_init_partition` -> `nvs::Item::checkHeaderConsistency` -> `_lock_acquire` -> `lock_acquire_generic` -> `xQueueSemaphoreTake` (assert). It's a real assert inside NVS/newlib's internal locking, not our own Preferences call sites (all of ours use the plain default "nvs" partition, no custom `partition_label`). Most likely heap corruption from something else during the long sweep tripping NVS's internal lock object under severe fragmentation, surfacing here rather than at its true origin.
  - Tried live JTAG via the ESP32-S3's built-in USB-JTAG (OpenOCD is already installed): got past a stray `OPENOCD_SCRIPTS` env var pointing at a mismatched ESP-IDF install, but Windows has the JTAG USB interface bound to a driver `libusb`/WinUSB can't open (`LIBUSB_ERROR_NOT_FOUND`). Needs a one-time WinUSB driver swap via Zadig (manual GUI step, ~2 minutes, targets only the JTAG interface — not the COM port used for the serial harness).
  - Tried flash core dump: the partition table already reserves a 64 KB `coredump` partition, but the pinned Bruce prebuilt libs this project uses were compiled with `CONFIG_ESP_COREDUMP_*` entirely absent — can't be turned on from our own sdkconfig without rebuilding those libs from source.
  - Not pursuing further without the Zadig step; if it recurs, the serial backtrace + addr2line trick above is the fast path to a full decode.

## [0.7.0] - 2026-09-11

### Added

- **Wardrive Live Surveillance Alarm:** Integrated real-time Flock Safety ALPR camera and ShotSpotter Raven sensor fingerprinting directly into Wardrive with siren tone alarms (`sfx_alert`), matrix alert banners, and Argus rage mood flashes.
- **Triton RPG Gotchi Leveling & XP:** Persistent 10-rank leveling progression (`Novice` to `Leviathan`) with XP earned on PMKIDs/Handshakes and NVS brain persistence.
- **GATT Explorer Suite:** Human-readable Bluetooth SIG service and characteristic name resolution, live notification streaming (`N`), and full profile SD tree dumps (`S`).
- **New Captive Portals:** Starlink, Tesla Supercharger, and Router Security Update phishing templates with real-time on-screen credential overlay popups.
- **Enhanced WiFi Recon & OS Fingerprinting:** DHCP Option 60/55 OS detection on clients (iOS, Android, Windows, Linux), Probe Sniffer auto-channel hopper (1–13), and Client Signal Geiger proximity counter (`H`).
- **Network Recon Suite:** 16x16 visual grid Subnet Ping Sweep (`/24`), UPnP/SSDP XML device details inspector, and port scanner banner grabbing.
- **IR Protocol Learning & Decoder:** Live decoding of NEC, Samsung, and Sony SIRC protocols with instant replay (`R`) and SD saving (`S`).
- **Visuals & Audio:** 11 cybernetic themes with a scrollable 6-row window, 13 screensavers (including Sat Skyplot, SDR Waterfall, Starfield Warp), 4 audio profiles (Cyberpunk, 8-Bit, Minimal, SDR Radio), and a top status bar battery percentage/charging indicator.

### Fixed

- Fixed Wardrive AP counter starting at zero on boot.
- Fixed Wardrive audio click cues dying after 256 in-RAM AP cache rollover.
- Fixed Matrix Rain screensaver spanning only half the screen; now spans all 42 columns across the full 240px width.

## [0.6.8] - 2026-07-03

### Added

- **KERBEROS — FIDO2 / U2F hardware security key.** Press `k` and the Cardputer
  becomes a real USB security key. The U2F (CTAP1) and CTAP2 protocol stacks are
  hand written on the ESP32-S3 — CBOR, COSE key encoding, ECDSA over NIST P256,
  attestation objects, authenticator data — with no off the shelf FIDO library.
  - **Passkeys**: non-resident (wrapped key handle) and resident / discoverable
    credentials stored in NVS. Usernameless sign in works.
  - **Verified end to end** against Yubico's `python-fido2` reference library:
    attestation and assertion signatures both check out, non-resident and
    resident.
  - Credential private keys are generated on device (mbedTLS) and never leave it.
  - On device presence approval before any signature.
  - Boot "key mode": entering KERBEROS reboots into a FIDO only USB personality
    so it is the sole HID device (the OS only recognises a lone FIDO interface);
    exiting reboots back to normal. Both modes keep the serial port for flashing.
  - Works today as a second factor on Google, GitHub, and any WebAuthn site.
  - Design, plan, and native + on device test suites live in the repo
    (`lib/kerberos_core`, `src/features/kerberos*`, `docs/specs`, `docs/plans`).

### Changed

- Vendored TinyCBOR v0.6.0 (`lib/tinycbor`) for host and device CBOR.

## [0.6.3] - 2026-06-13

### Fixed

- **Deauth now actually transmits.** `esp_wifi_80211_tx` was returning
  `ESP_ERR_NO_MEM` (257) under burst load — the lean 4/4 WiFi TX buffer pool
  filling up silently dropped ~half the frames (GitHub #7, the deauth /
  handshake-capture report). Added a NO_MEM retry so each frame resends until
  it lands. Covers Deauth, Deauth All, Clients, and Argus's hunt.
- **Spectrum analyzer flat-line fix.** Every mode swept frequency but never
  re-entered RX after `setMHZ`, so `getRssi()` read a stale flat value. Now
  re-strobes RX after each hop — real signal across all analyzer modes.
- **Argus overlay cleanup.** Removed the OLD_FURY lightning + ANNOYED glitch
  overlays that bled over his face and the status bar.

## [0.6.2] - 2026-06-11

### Added

- **Sub-GHz analyzer visual modes.** Four new modes on the CC1101 — peak-hold,
  radar PPI scope, digital-phosphor persistence, and a blip sonar — plus a
  full-screen waterfall that scales to available heap. Neon palette throughout.
- **Mass Storage mode.** Exposes the SD card over USB (TinyUSB MSC).
- **Gas Station + Drug Store** sub-GHz signal categories in the broadcast library.

### Changed

- **Argus** (the handshake-hunter gotchi) now hunts 5 GHz handshakes via the
  TRIDENT C5 satellite when one is online, and got a cursed-demigod character
  - lore pass.
- Full website + docs refresh: magenta cyberpunk re-skin, glitch accordions,
  two-lane README (newcomers + nerds), self-hosted Cardputer web-flash bin,
  six previously-uncredited devs added to the credits wall.

### Fixed

- **NimBLE heap-leak reboots** in Defensive Monitor + Drone Remote ID — a
  missing `setMaxResults(0)` let the scan accumulate advertisements until the
  device reset (~550 in). Callback-only now.
- **Defensive Monitor BLE-phase heap guard** — when the heap is too fragmented
  to re-init NimBLE, it stays WiFi-only for that cycle instead of crashing.
- Argus STORM-mode lightning overlay no longer paints over the status bar.
- GPS / LoRa audit fixes.

## [0.6.1] - 2026-05-29

### Added

- **Built-in sub-GHz signal library.** 40 baked OOK signals across the
  Cars / Pranks / Tesla / Home categories — no SD recordings required.
  Tesla Charge Port + Frunk, Princeton/CAME/NICE/Linear/Holtek/Multicode/
  Stanley/Liftmaster garage codes, doorbells (generic Chinese, Auchan/
  Lidl, talking-novelty, Honeywell + Heath/Zenith chimes), restaurant
  pagers (LRS + Genesys), keychain panic alarm, cricket chirp, TV-B-Gone
  RF beep, air horn, wireless outlet packs (5-pack A/B + Etekcity ON/OFF
  - master ALL ON/OFF), ceiling fan (LOW/MED/HIGH/OFF), smoke alarm
  test, window sensor alert, PIR motion tripped, glass break alert.
  Baked signals merge into their natural category alongside any user
  recordings dropped into `/poseidon/signals/<cat>/`; SD entries
  appear first, baked underneath prefixed with `*`.
- **ON-AIR TX indicator.** Big red badge with pulsing dot + frequency
  readout + play counter overlays the broadcast screen for the full
  duration of every CC1101 transmit. Red border slab around the body
  flips to green for 120 ms after TX completes so you can tell "frame
  stuck" from "TX actually fired."
- **Hydra RF Cap hardware prep** (lands before the physical hat
  arrives). Six pre-flight fixes audited against Bruce, bmorcelli's
  SmartRC fork, and PINGEQUA's official pin reference:
  - `nrf24_hw.cpp` now uses the HSPI bus (`sd_get_spi()`) instead of
    the global FSPI, which M5GFX owns for the display. Previously the
    TFT would tear / freeze on every nRF24 operation.
  - `cc1101_park_others()` calls `gps_end()` and reclaims pin 13 from
    the GPS UART driver before driving it as CC1101 CS.
  - `cc1101_begin()` now checks the `Init()` return value — half-init
    chips no longer slip through silently.
  - nRF24 sniffer ports Bruce's 6-pipe mousejack noise-address table
    (was a single 1-byte pipe that captured almost nothing).
  - `nrf_write_reg()` raw SPI moved to the HSPI bus too.
  - CC1101 RMT min pulse width 20 µs → 3 µs (Bruce's value, catches
    fast Manchester edges from 1200-baud transponders).

### Fixed

- nRF24 LoRa NSS pin parking — was floating during nRF24 sessions,
  could drive MISO if a stale LoRa init lingered.

### Notes

- Baked sub-GHz signals are **representative patterns from public
  references** — they TX cleanly through CC1101 but won't necessarily
  fire any specific real-world target. Use them as test signals and
  drop your recorded captures into `/poseidon/signals/<cat>/` on SD
  for verified payloads.
- Hydra cap regression sweep happens the moment the hardware lands.

## [0.6.0] - 2026-05-28

The biggest single drop since 0.5.0. Triton gets a real character
(96x96 Argus mood sprite), the WiFi stack moves to a Bruce-libs-safe
STA-mode raw-TX path that actually lands deauths on-air, BLE features
move from broken xTaskCreate to a cooperative tick pattern that
actually fires, the WiFi Portal gets a working raw-IDF AP recipe, the
IR LED gets its polarity corrected and the Samsung Smart Remote codes
get fact-checked against canonical Flipper-IRDB tables. Plus a dozen
new features and the C5 protocol bumps to v3 with a 5G-scan terminator
fix so the UI knows when a scan ended.

### Added

- **Argus mood sprite for Triton.** Twelve 96x96 RGB565 mood portraits
  (WATCHING / INTERESTED / PLEASED / ANNOYED / RESIGNED / CALCULATING
  / CYNICAL / OLD_FURY / SLEEPING / REFLECTIVE / CURIOUS / STERN)
  generated from a Gemini-rendered sprite sheet. Mood-mapped to
  Triton's hunting state — SLEEPING when idle, PLEASED on capture,
  OLD_FURY during FERAL mode, ANNOYED while dry, RESIGNED in despair.
  Sprite cached to internal SRAM (`heap_caps_malloc(MALLOC_CAP_INTERNAL)`)
  to avoid MMU cache stalls when `esp_wifi_80211_tx` pauses the flash
  bus mid-pushImage.
- **WiFi raw-TX path moved to STA mode** with linker-override of
  `ieee80211_raw_frame_sanity_check`. Bruce's pinned `libnet80211.a`
  filters subtype 0xC/0xA (deauth/disassoc) regardless of TX path,
  but a multi-def `-Wl,-zmuldefs` override returning 0 from our own
  stub gets every subtype through. Replaces the softAP-mode TX path
  that crashed in `ieee80211_hostap_attach +0x2c` null-deref on this
  lib stack.
- **BLE cooperative tick pattern** across Sour Apple, Spam, Karma,
  Flood, FindMy, Finder. Replaces `xTaskCreate(task, 4096, ...)` that
  silently failed `rc=-1` because NimBLE init eats heap down to
  ~2.5 KB on Bruce libs — not enough for a 4 KB task stack. New
  pattern: feature exposes `feature_tick(void)` called from its UI
  loop every iteration. Sour Apple now fires, BLE Spam shows up on
  every nearby phone, Find-My broadcasts pass iCloud relay.
- **WiFi Portal raw-IDF AP recipe.** Stash of softAP-mode (which
  crashes on Bruce libs), now uses
  `esp_bt_controller_mem_release(BTDM)` →
  `esp_netif_create_default_wifi_ap` → shrunk-buf `esp_wifi_init` →
  `esp_wifi_set_config(WIFI_IF_AP)` → `esp_wifi_start` → post-start
  `esp_wifi_set_channel`. Plus a pre-AP teardown so Portal works
  after Triton already inited WiFi STA mode. Sixteen phishing
  templates (Apple, Office365, LinkedIn, Amazon, Netflix, Instagram,
  Hotel, Starbucks, Airport, Router Admin, Zoom, SSO + four others).
- **IR LED active-HIGH polarity fixed.** Cardputer-Adv IR LED is wired
  anode to 3V3, cathode through resistor to GPIO 44. GPIO HIGH = LED
  ON. Earlier diagnostic mis-read picked "GPIO 44 inverted" which
  was matching the wrong premise — GPIO 44 is U0TXD on ESP32-S3 and
  floats HIGH at boot from boot-console pulses. Polarity now LOW =
  OFF; every IR feature parks LOW on exit + a 50 ms background
  watchdog forces LOW when no IR feature is active.
- **Samsung Smart Remote codes verified** against Flipper-IRDB BN59
  remotes + probonopd/irdb device 7,7. Fixed Power 0x40→0x02
  (canonical toggle), removed bogus Smart Hub 0x9E, added Exit 0x2D.
  All 38 remaining codes confirmed correct (volume, channel, D-pad,
  OK, color buttons, media transport, full number pad).
- **AP Signal Test** diagnostic — POSEIDON-SIGTEST AP on ch 1/6/11,
  raw-IDF recipe, verifies the AP path is actually broadcasting from
  the chip. The "is the AP path even working today" probe.
- **Evil Twin** — 5s deauth burst → 25s portal/SSID-clone, time-sliced.
- **BLE BlueDucky** — BLE HID keystroke injection (CVE-2023-45866)
  with Android DuckyScript payloads. *Known limit:* hangs on
  Cardputer-Adv without PSRAM — NimBLE eats too much heap for the
  GATT server allocation. Documented hardware ceiling.
- **SATCOM Tracker** — live satellite tracking (SGP4 + baked TLEs for
  ISS, Tiangong, Hubble, NOAA APT birds, ham SO-50/AO-7, BlueWalker 3
  etc.). Polar skyplot, 24h pass predictor, AOS chirp on next pass.
- **Drone Remote ID** — ASTM F3411 decoder for all six message types
  (Basic, Location, Auth, Self-ID, System, Operator). Decodes every
  DJI / Skydio / Autel craft broadcasting in your sky.
- **Surveillance Hunter** — Flock Safety ALPR + Raven/ShotSpotter
  passive RF detector. Embedded signature DB (Tier-1/Tier-2 OUI
  prefixes, SSID patterns including the CVE-2025-59409 dev SSID,
  XUNTONG manufacturer ID 0x09C8). GPS-tagged hits, .pcap export.
- **Defensive Monitor** — passive multi-class anomaly detector for
  your local airspace.
- **Screensaver Picker** — UI picker for the seven new screensavers
  (sonar / port scan / hex cascade / terminal crack / neural arc /
  glitch BSOD / tide waves), keyed off the active theme.
- **nRF52 family** — four features riding an Adafruit Feather nRF52840
  Bluefruit hat: scan, scout-strike, BLE MITM relay, WiFi+BLE combo.
- **Carousel menu style** — big-card single-focus layout with
  cyberpunk pictograph icons. Toggle at System -> Menu style.
- **Three theme-appropriate idle screensavers** — kick in at 2 min
  idle, pulled from a pool keyed off the active theme.
- **Theme system overhaul.** Six themes now ship (POSEIDON, MATRIX,
  E-INK, SYNTHWAVE, PHANTOM, BLOOD). Magenta splashes, beefed-up
  matrix rain, ambient procedural motion under every menu draw.
- **`ui_ambient_tick`** — theme-aware procedural ambient motion
  painted behind every menu draw. Live preview at
  System -> Ambient Preview.
- **BLE scan vendor labelling** wired in GhostBLE's curated 70-entry
  manufacturer-ID + 30-entry service-UUID tables. Generic "BLE"
  entries now resolve to Sony / Garmin / Govee / DJI / Tile / Anker /
  Wyze / Roku / Fitbit / Eddystone / Google Fast Pair / Drone Remote
  ID.
- **ESP32-C5 web flasher** at `docs/flash/`. Single-page
  install via `esp-web-tools@10.2.1` on jsdelivr CDN. POSEIDON's S3
  flasher still pending — POSEIDON ships via M5Burner today.
- **C5 protocol v3 + 5G scan terminator.** Wire protocol bumped v2→v3
  (flag day — TRIDENT C5 firmware must be rebuilt to match). Adds 9
  new command opcodes (CLIENTS_HUNT, CLIENTS_AP, BEACON_SPAM,
  PROBE_SNIFF, DEAUTH_DETECT, KARMA, APCLONE, SPECTRUM, CIW) and 4
  new response opcodes. Critical fix: C5 now sends a zero-payload
  terminator `RESP_AP` so POSEIDON's UI knows when a scan finished
  instead of spinning forever waiting for results that already came.
- **Deauth autotest harness** + WiFi scan refresh logic improvements.

### Changed

- **Triton hop_task is now a cooperative tick.** Was 4 KB FreeRTOS
  task that silently `pdFAIL`'d on the internal-SRAM ceiling. New
  path iterates from the main UI loop every iteration — Bruce,
  Marauder, Evil-Cardputer, Porkchop all do this and POSEIDON was
  the outlier. Inter-burst delay bumped 5 → 25 ms so the
  dynamic-TX-buffer pool drains between calls.
- **Linker flag** swapped from `--allow-multiple-definition` to
  `-Wl,-zmuldefs`. The previous flag was order-dependent on .o file
  scan order — adding any new feature could silently flip which
  copy of `ieee80211_raw_frame_sanity_check` won the link. Bruce,
  Marauder, Porkchop all use `-zmuldefs` for the same reason.
- **`radio.cpp` simplified.** `radio_switch(RADIO_WIFI)` is now a
  no-op state flag — features bring up WiFi themselves with the
  per-mode recipe that fits their needs. NimBLE init centralized in
  `radio_switch(RADIO_BLE)` so BLE features don't double-init.
- **Full Samsung Smart Remote** keymap under `IR -> Remote` — ~40
  buttons, no modifier keys, every code verified against Flipper-IRDB.
- **WiFi Scan** raw-IDF path replaces Arduino's `WiFi.scanNetworks`
  which OOM'd at default 32-buffer init on this device's fragmented
  DMA RAM. New path finds 10+ APs reliably (was 1).

### Fixed

- **Triton exit crash.** `c5_begin()` called `WiFi.mode(WIFI_STA)`
  based on Arduino's tracked state (which was OFF because Triton
  inited WiFi via raw IDF). That double-created the default STA
  netif and asserted. Now uses `esp_wifi_get_mode` for true state
  check.
- **IR LED stuck on at boot** — first-instruction park in `setup()`
  plus background watchdog hammering pin LOW every 50 ms.
- **WiFi scan finding only 1 AP** — Arduino's default-buf scan path
  starved DMA RAM. Raw-IDF replacement reliably finds 13+.
- **Sour Apple / BLE Spam silent failures** — root caused to
  `xTaskCreate` rc=-1 (NimBLE heap exhaust). Fixed by cooperative
  tick refactor (see Added).
- **BLE static-random MAC byte** — was setting flag bits in `mac[0]`
  (incorrect); now `mac[5] |= 0xC0`. Sour Apple, FindMy, Karma,
  Flood, Spam all affected.
- **PSRAM allocation paths removed** — Cardputer-Adv unit ships
  with broken PSRAM (ID reads 0xffffff). NimBLE explicitly forced
  to internal-RAM allocation; no code path assumes PSRAM exists.

### Removed

- **OTA Update flow.** Was buggy and rarely used; the M5Burner +
  USB / web-flasher paths cover the same ground without the
  partition complexity. Source files moved to `*.disabled` for a
  future rebuild under a build flag with proper heap-budget gates.

### Security notes

POSEIDON is a pentesting tool. It is authorized for use on networks and
devices you own or have written permission to test. See README "Legal"
section.

(history below…)

- **WiFi Beacon Spam — raw-IDF recipe.** The Arduino path crashed in
  `ieee80211_hostap_attach` (+0x2c null deref) on Bruce's pinned
  `esp32-arduino-libs`. New path bypasses Arduino entirely:
  `esp_bt_controller_mem_release(BTDM)` →
  `esp_netif_init` + `esp_netif_create_default_wifi_sta` →
  `esp_wifi_init` with shrunk dynamic TX/RX bufs (16/16) → STA mode +
  promiscuous + raw 802.11 TX on `WIFI_IF_STA`. Sustained ~1200
  frames/sec, channels 1-11 rotate once per full SSID-list pass.
- **Beacon Spam scanner UI.** KITT-style sweeping header, live
  "now broadcasting" SSID in 2x font, fading 5-line recent feed,
  fps + total + live channel readout, hex stream at bottom.
- **IR LED hardware diagnostic** at `IR → LED Test`. Walks
  GPIO 44 / 9 / 41 × normal/inverted carrier polarities. Point a
  phone camera at the LED, note which step lights it up — nails
  down pin + polarity for any Cardputer board variant.
- **Full Samsung Smart Remote keymap** under `IR → Remote`. ~40
  buttons: power (toggle + discrete on/off), source, menu, tools,
  info, guide, smart-hub, mute, volume `u/d`, channel `c/v`, full
  D-pad on the `;./,//` cluster, OK on ENTER, four color buttons,
  media transport, number pad. No modifier keys required.
- **BLE scan vendor labelling** — wired in GhostBLE's curated 70-entry
  manufacturer-ID + 30-entry service-UUID tables (`sigdb_bt.h`).
  Devices that previously showed as generic "BLE" now resolve to
  Sony / Garmin / Govee / DJI / Tile / Anker / Wyze / Roku / Fitbit
  / Eddystone / Google Fast Pair / Drone Remote ID, etc.
- **ESP32-C5 web flasher** at `docs/flash/`. Single-page
  install button via `esp-web-tools@10.2.1` on the jsdelivr CDN.
- **Carousel menu style** — big-card single-focus layout with
  cyberpunk pictograph icons. Toggle at `System → Menu style`.
- **Three theme-appropriate idle screensavers** — kick in at 2 min
  idle, pulled from a pool keyed off the active theme.
- **Theme system overhaul** — three themes, magenta splashes,
  beefed-up matrix rain. Pick at `System → Theme`.
- **`ui_ambient_tick`** — theme-aware procedural ambient motion
  painted behind every menu draw. Live preview at
  `System → Ambient Preview`.
- **Deauth autotest harness** + WiFi scan refresh logic improvements.

### Changed

- **IR LED carrier — bit-banged in CPU instead of LEDC.** The
  Cardputer-Adv's IR LED is active-LOW on GPIO 44 (anode to 3V3,
  cathode through resistor to pin). LEDC's `output_invert` flag
  inverts active PWM transitions but NOT the idle level — so
  `duty=0` between marks let the pin idle LOW and the LED stayed
  solidly on. Replaced LEDC with direct `digitalWrite` toggling at
  13 µs half-period (≈38.5 kHz, within IR receiver tolerance).
- **Samsung remote protocol corrected.** Was sending NEC byte
  layout (`addr, ~addr, cmd, ~cmd`); Samsung32 actually wants
  `addr, addr, cmd, ~cmd` with the same 4500/4500 µs header.
- **CC1101 driver** swapped from `lsatan/SmartRC-CC1101-Driver-Lib`
  to `bmorcelli/SmartRC-CC1101-Driver-Lib` fork — upstream
  bit-bangs MISO in `Reset()` which hangs on Arduino-ESP32 v3.x.
- **Sub-GHz spectrum + waveform features** refactored to share UI
  widgets, tuned demodulator.

### Fixed

- **IR Remote, Clone, and TV-B-Gone all silently no-op'd.** GPIO 44
  is UART0 RX by default and `pinMode(OUTPUT)` doesn't fully detach
  peripheral inputs from the GPIO matrix in Arduino-ESP32 v3. Added
  `gpio_reset_pin((gpio_num_t)44)` before LEDC/GPIO setup.
- **TV-B-Gone backlight blank.** Was using LEDC channel 0 / timer 0
  which is exactly what M5GFX uses for the display backlight —
  reconfiguring the timer to 38 kHz blanked the screen. Moved to
  channel 3 / timer 3.
- **Carousel text strobing** on idle frames.
- **WiFi/BLE deauth robustness** + BLE init lifecycle deferral
  so the controller boot race is gone.
- **Triton mid-session `sd_remount`** that deadlocked HSPI — removed.
- **Web flasher 404.** `docs/flash/` was untracked locally so
  `/flash/` returned 404 on Pages. Now committed with `!docs/flash/bin/**/*.bin`
  - `!docs/bin/**/*.bin` negation rules in `.gitignore` so the
  binaries actually ship.
- **Web flasher CDN.** `docs/flash/index.html` was on `unpkg.com`
  which served an edge-cached old 10.0-era bundle with no ESP32-C5
  support. Same `jsdelivr@10.2.1` fix as `docs/install.html` in
  commit 307f6b5 is now applied here too.

### Documentation

- ESP32-C5 web flasher live page deployed.
- Visual + immersion overhaul design spec + implementation plan
  under `docs/proposals/`.
- Ambient motion + memory optimization implementation plans.

## [0.5.0] - 2026-04-21

### Added — TRIDENT (ESP32-C5 companion satellite over ESP-NOW)

The Cardputer-Adv's ESP32-S3 is 2.4 GHz-only. TRIDENT is an ESP32-C5
plug-in node that pairs automatically with POSEIDON on channel 1 and
gives us the RF territory the S3 physically can't touch:

- **5 GHz deauth** (targeted + broadcast). `esp_wifi_80211_tx()` on
  IDF 5.5 is blocked by `ieee80211_raw_frame_sanity_check` inside
  `libnet80211.a` for management subtypes 0xA/0xC. Worked around via
  a direct binary patch: the function's body is rewritten to
  `li a0, 0; ret` (RISC-V), re-inserted into `libnet80211.a` with
  `objcopy --update-section` + `ar r`. Linker `--wrap` and
  `--allow-multiple-definition` both failed because the caller and
  definition live in the same object file — only a binary patch
  works.
- **802.15.4 Zigbee sniffer** — channel hop 11-26, pcap-compatible
  dump over ESP-NOW.
- **5 GHz PMKID capture** — ESP32-C5 dual-band scans every
  country-allowed channel, association-requests AP, captures M1,
  streams PMKID back to the Cardputer.
- **Full-band WiFi scan** — scanner reports 2.4 + 5 GHz APs with
  auth type (WPA3 / WPA3-EAP / WPA3-EXT shown in red as a
  PMF-mandatory hint, since deauth against those silently does
  nothing).

POSEI v2 protocol — lightweight binary framing over ESP-NOW:
HELLO / SCAN req+resp / DEAUTH / ZIGBEE-SNIFF / PMKID-CAP / STATUS.
Re-entry + duplicate-command guards on the C5 side (ESP-NOW
sometimes delivers the same frame twice; `s_scan_running` +
`s_last_scan_seq` flags now ignore the second copy instead of
racing two scan tasks). Channel-pin to ch 1 after every scan /
attack so the C5 never drifts off the discovery channel.

TRIDENT web flasher — ESP32-C5 isn't in M5Burner's supported chip
list yet, so the install page has a direct WebSerial flash button
(esp-web-tools 10.2.0+ pinned; 10.2.0 is the first release with C5
support via esptool-js 0.5.6). Reads `trident-factory.bin` from the
release assets. Manual esptool + full ESP-IDF build-from-source
paths also documented.

### Added — M5 Launcher integration

New `[env:cardputer-launcher]` PlatformIO env produces a POSEIDON
build linked at `ota_0` / `0x170000` using bmorcelli's canonical
8 MB partition table (`support_files/launcher_8Mb.csv`). Drop the
resulting `firmware.bin` onto SD or upload via bmorcelli's WebUI
and POSEIDON slots into the Launcher's app list with no further
config.

Settings → `[L] back to Launcher` surfaces a "unplug USB to return"
hint — bmorcelli's custom bootloader decides which partition to
run from the RTC reset-reason (POWERON → Launcher, SW → app), so
there's no software way to force a swap from inside an installed
app. Better to say so up-front than have the menu item do nothing.

### Fixed — LoRa end-to-end on CAP-LoRa1262

The SX1262 radio was broken in several compounding ways. After
re-porting the init against M5Stack's own reference example and
d4rkmen/plai's Cardputer-Adv Meshtastic port:

- Pass **BUSY (GPIO 6) to RadioLib's `Module()`** — was
  `RADIOLIB_NC`. Without it RadioLib had nothing to wait on between
  SPI commands, so `startReceive()` would stall silently.
- **Do not create a second `SPIClass`**. Our `SPIClass(FSPI)` was
  the display's SPI2 peripheral. `loraSpi.begin(40,39,14,-1)`
  hijacked the bus from M5GFX and every draw after that froze the
  CPU mid-SPI-transaction. Fixed by sharing the SD helper's HSPI
  (SPI3) — same physical pins 40/39/14, different CS, different
  peripheral, M5GFX untouched.
- **Antenna switch enable before `radio.begin()`** — not after.
  PI4IOE5V6408 P0 HIGH first, then chip init.
- **`setCurrentLimit(140)`** per M5's reference.
- **SD logging inside the scan loop removed**. After `lora_begin()`
  the pin matrix is owned by the radio — any SD write contends for
  pins 40/39/14 and freezes the CPU.
- **`sd_mount()` guard at top of `lora_begin`** so
  `sd_get_spi()` is guaranteed to have been `begin()`-d before we
  hand the `SPIClass&` to RadioLib.

Scan / beacon / Meshtastic / spectrum all now work on 433 / 868 /
915 / US LongFast. Auth display on the WiFi scan list uses the same
red-flag treatment as the C5 scanner (WPA3 / PMF-mandatory modes
highlighted).

### Fixed — flicker across every live / scan screen

Every live screen was redrawing the full body on a 250-400 ms tick
even when nothing changed. Eliminated:

- `ui_draw_status` caches `(radio, extra, heap_bucket)` — only
  repaints the gradient + text when something visibly changed.
  Heap is quantised to 4 KB buckets so minor churn doesn't force
  a redraw. The pulse dot animates independently in its own 5×5
  rect. `ui_force_clear_body` invalidates the cache.
- `feat_wifi_scan`, `feat_ble_scan`, `feat_wifi_clients` loops now
  gate `draw_list()` on `(count, cursor, scanning)` changing —
  not on a timer. Key handlers update state only; the state-change
  gate owns drawing.
- `feat_wifi_spectrum` rewritten to paint static chrome once and
  only redraw bars whose RSSI actually changed. The pulse ring
  erases the old position and draws the new one on channel change
  instead of clearing the whole body every 80 ms.
- `c5_scan::draw_status_header` caches the peer count and the
  status-dot colour; no-op when nothing changed.

### Added — release tooling

- `scripts/prepare_release.sh` packages three artifacts into
  `dist/<version>/` with exact filenames the webflasher manifests
  expect: `poseidon-factory.bin` (S3 factory image),
  `poseidon-launcher.bin` (app-only for bmorcelli's ota_0),
  `trident-factory.bin` (C5 merged image). The web flashers pull
  from `releases/latest/download/<name>` so a fresh tag
  automatically repoints the site.
- `scripts/wsl_sync_and_build.sh` copies back both PIO envs
  (`cardputer` + `cardputer-launcher`).
- `scripts/c5_tail.py` auto-reconnects on USB-CDC resets so the
  serial monitor survives a flash.

## [0.4.3] - 2026-04-20

### Fixed — Sub-GHz record / replay / broadcast actually transmit

All three sub-GHz features were stubbed on the v0.4 platform migration
because the legacy `driver/rmt.h` API linked against IDF 5.5's
`driver_ng` aborted the chip at boot. The UI + file parsers + waveform
preview were fully built but the actual RMT call was a `(void)raw;
(void)len;` no-op. Record toasted `"record unavailable v0.4"`. Replay
and broadcast silently transmitted nothing.

**Migrated to the new `rmt_tx.h` / `rmt_rx.h` API.** New helper module
`src/cc1101_rmt.{h,cpp}` owns channel + encoder lifecycle around the
CC1101 GDO0 pin. Two public calls:

- `cc1101_rmt_tx(pulses, n)` — transmit a pulse train. Converts the
  `int16_t` signed-microsecond format (pos=high, neg=low) to
  `rmt_symbol_word_t[]` pairs, uses the built-in copy encoder, blocks
  on `rmt_tx_wait_all_done`.
- `cc1101_rmt_rx(out, max, timeout_ms, gap_us)` — capture pulses into
  a buffer. 1 MHz resolution (1 µs tick, matches Flipper `.sub` file
  encoding 1:1). ISR-to-task notification on capture complete.

Wired into all three features. Record now actually samples the CC1101
demod output for 20 seconds (10ms silence = end-of-signal). Replay and
broadcast drive GDO0 via RMT with the precise timing the `.sub`
format requires — no more bit-bang approximation.

Boot verified clean on ESP32-S3: no RMT conflict. The three features
that appeared broken since v0.4.0 now actually work.

### Changed — release assets

Dropped the three ancillary bins (`-app.bin`, `-bootloader.bin`,
`-partitions.bin`). v0.4.3 and onward ship only `poseidon-v0.4.3-factory.bin`
which is the only one anyone actually needs. M5Burner's custom repo
points at factory.bin. esptool users want factory.bin. PlatformIO
users build from source. Cleaner release page, no user confusion.

## [0.4.2] - 2026-04-20

### Added — three-tier polish pass (15 items)

Tier 1 (QoL wins):

- WiFi scan: **S=save** dumps filtered results to `/poseidon/wifiscan-<ts>.csv` (ssid/bssid/channel/rssi/auth).
- BLE scan: **S=save** dumps filtered results to `/poseidon/blescan-<ts>.csv` (mac/type/name/rssi).
- BLE scan: **W=whisper** in the detail popup jumps straight into WhisperPair on the selected device; skips the rescan phase.
- MouseJack: **T=type** now prompts for a custom payload via `input_line()` instead of hardcoding `cmd /c echo pwned`. The only real TODO in the codebase — closed.
- Portal: new credentials fire a two-tone 1800Hz/2400Hz beep + `CRED CAPTURED <user>` WAVES overlay via a deferred flag (HTTP response stays snappy). Also serial-log for live tail.
- Deleted `src/deauth_autotest.cpp` and its `#ifdef POSEIDON_AUTO_DEAUTH_TEST` call site in `main.cpp` — served its purpose during v0.4 debug; the real fix is shipped in `wifi_sanity_override.cpp`.

Tier 2 (architectural):

- **Wardrive AP table now public** (`src/wifi_wardrive.h`). `g_wdr_aps[256]` + `g_wdr_ap_count` survive across feature exits — the session's richest BSSID→SSID→auth dictionary is now queryable by any WiFi-centric feature.
- **Triton seeds from wardrive on entry**: closes the "first 30s of hashcat lines have blank ESSID" gap. Serial logs the seed count.
- **wifi_pmkid seeds from wardrive too**: handshakes captured right after a wardrive session now carry the real ESSID field from frame zero.
- **Sub-GHz last-capture global** (`src/subghz_types.h`): `g_subghz_last_cap` (pulses + count + freq + ts) populated by `subghz_scan` after every successful decode. Infrastructure for future "play the last thing you caught" workflows that skip the SD round-trip.
- **nRF24 last-device global** (`src/nrf24_types.h`): `g_nrf24_last_device` set when MouseJack targets from the sniffer list. Readied for HUNT-bundle / TRIDENT handoff.
- **In-feature `?` help**: `menu.cpp` exports `g_current_feature_item` + `ui_show_current_help()`. Press `?` inside a feature to render its own long-form info paragraph without ESCing back to the menu. Wired into wifi_scan / ble_scan / ble_whisperpair / subghz_jam_detect as the starter set; other features can add the binding with one line.

Tier 3 (strategic):

- **TRIDENT `status` command**: desktop companion can now query `{"cmd":"status"}` to get fw version, active radio, free heap, wardrive AP count without screen-scraping.
- **TRIDENT `loot` command**: `{"cmd":"loot","which":"creds|ntlm|responder|whisperpair|wigle"}` streams SD logs as JSON-line events (`loot_begin` / `loot_row` / `loot_end`) — live credential relay to the desktop without pulling the SD card.
- **Mesh `!poseidon ping` / `!poseidon status`**: LoRa Meshtastic messages prefixed with `!poseidon` are parsed in the RX path and respond with broadcast text. Turns the mesh into a C2 channel for field-deployed nodes.
- **New feature: `Radio → Sub-GHz → Jam Detect`**: RSSI-anomaly monitor. 10-second baseline warmup, then alerts on sustained `baseline + 15 dBm` spikes — the signature of a jammer or sustained TX in-band. Red overlay + two-tone siren + CSV log to `/poseidon/jamdetect.csv`. Peer to the WiFi deauth-detect feature.
- **New menu: `Tools → Hunt`**: bundles all four hot/cold RSSI locators (BLE tracker hunt + passive tracker scan + sub-GHz finder + 2.4 GHz finder) under one submenu. Operator picks "what am I hunting?" first instead of digging through per-radio menus.

### Fixed — theme persistence

- `theme_picker` was calling `theme_set()` inside a 6-iteration render loop every frame (~300 NVS writes/sec while browsing), which made the persisted theme a near-random final intermediate value. New `theme_preview(id)` is RAM-only; `theme_set()` is called once on ENTER commit.
- `theme_set()` no longer elides based on `s_current` — preview may have shifted it, so write-through on commit is mandatory.

### Fixed — WhisperPair scan UUID match

- Was constructing the 128-bit long form of `0xFE2C` to filter Fast Pair service data; NimBLE's internal equality across the 16/128-bit boundary was missing every hit. Now uses `NimBLEUUID((uint16_t)0xFE2C)` and also iterates all service-data entries as belt-and-braces. Scan duty cycle bumped (interval 100, window 99). Added `R=rescan` + empty-state adv-counter so the user can tell the scan is alive before a Fast Pair device happens to beacon.

## [0.4.1] - 2026-04-20

### Added — WhisperPair probe (CVE-2025-36911)

New BLE feature under `w` in the BLE menu. Scans for Google Fast Pair
advertisements (service UUID `0xFE2C`), classifies each as DISCOVERABLE
(pairable, spec-compliant) or NON-DISCOVERABLE (in-use). On a selected
target, connects GATT → discovers the Key-Based Pairing characteristic
(`FE2C1234-8366-4814-8EB0-01DE32100BEA`) → writes a 2-stage probe.

**Stage 1 (any target):** real secp256r1 ephemeral keypair (via mbedTLS
hardware accel), sends 80-byte envelope = 16B ciphertext + 64B ephemeral
pubkey. Vulnerable firmware responds with a notify on the KBP char even
though the accessory isn't in pairing mode — a compliant provider must
silently drop the write. Result: `VULNERABLE` / `LIKELY PATCHED` /
`NO_FE2C_SVC` / `CONNECT_FAIL`.

**Stage 2 (when we have the accessory's anti-spoofing pubkey):** real
ECDH → `K = SHA-256(shared_secret.x)[0:16]` → AES-128-ECB decrypt the
response → lift the BR/EDR address from bytes 1..6. Pubkeys loaded at
runtime from `/poseidon/fastpair_keys.bin` (67 bytes per record: 3B
model ID BE + 64B raw X||Y pubkey). Lets the probe extract the
Classic-BT MAC normally hidden behind RPA until pairing mode.

Verdict + BR/EDR MAC (when extracted) logged to
`/poseidon/whisperpair.csv`.

**Module is probe-only.** The ESP32-S3 has no BR/EDR radio, so the full
attack (SSP bond + A2DP/HFP hijack + Find Hub registration) cannot
complete on-device. The CVE demonstration + extracted BR/EDR hand off
to external Classic-BT hardware. Built-in 15-device model-ID lookup
covers popular accessories (Pixel Buds, Sony XM4/XM5, Jabra, JBL,
Nothing, OnePlus, etc.); unknown IDs display as hex.

Credit: CVE-2025-36911 disclosed by [COSIC @ KU Leuven](https://www.esat.kuleuven.be/cosic/news/whisperpair-hijacking-bluetooth-accessories-using-google-fast-pair/)
(Preneel, Singelée, Antonijević, Duttagupta, Wyns) in January 2026,
$15K Google bounty. Reference PoCs:
[aalex954/whisperpair-poc-tool](https://github.com/aalex954/whisperpair-poc-tool),
[SpectrixDev/DIY_WhisperPair](https://github.com/SpectrixDev/DIY_WhisperPair).

**Authorized testing only** — probe devices you own. Disclosed CVE,
patches rolling out; this is a demonstration + self-check tool.

## [0.4.0] - 2026-04-19

### Fixed — deauth frames actually TX on-air

The ESP-IDF WiFi blob (`libnet80211.a`) contains a function
`ieee80211_raw_frame_sanity_check(int32_t, int32_t, int32_t)` that is
called from `esp_wifi_80211_tx` before every raw-frame send. It rejects
MGMT subtypes `0xC` (deauth) and `0xA` (disassoc) by returning non-zero,
causing TX to return `ESP_ERR_INVALID_ARG (258)` and logging
`wifi:unsupport frame type: 0c0/0a0`. That filter is the actual blocker —
not the interface, not the mode, not the silent-AP pattern.

Every previous fix attempt was at the wrong layer. Fun fact: the
"patched libs" from `bmorcelli/esp32-arduino-lib-builder` do **not**
actually patch this function. We verified the symbol is still strong
and the filter string is still in every Bruce-lib zip.

**The real fix** (credit: [GANESH-ICMC/esp32-deauther](https://github.com/GANESH-ICMC/esp32-deauther)):
link-time symbol override. Define
`ieee80211_raw_frame_sanity_check` in our own code returning 0, and add
`-Wl,--allow-multiple-definition` so the linker prefers our `.o` over
the library's `.a`. See `src/features/wifi_sanity_override.cpp` and the
linker flag in `platformio.ini`.

Verified on-device: autotest fired 800 deauth/disassoc frames at a
non-PMF WPA2 AP, result `ok=800 fail=0 rate=99%`. Target client
disconnected within seconds.

Fixes all five deauth paths: targeted (`wifi_deauth`), per-client
(`wifi_clients`), all-clients channel-hop (`wifi_clients_all`),
broadcast-all (`wifi_deauth_extras`), and Triton autonomous. No code
changes to those features — they were all correct, just blocked at the
blob.

### Fixed — NimBLE 2.x migration (13 files)

NimBLE-Arduino 1.4.1 crashes at BLE init on Core 3.3.8. Bumped to
`^2.3.9` (matching Bruce) and migrated every BLE feature file:

- `NimBLEAdvertisedDeviceCallbacks` → `NimBLEScanCallbacks`
- `onResult(*)` → `onResult(const *) override`
- `setAdvertisedDeviceCallbacks` → `setScanCallbacks`
- `scan->start(dur_sec, callback, is_continue)` → `scan->start(dur_ms, is_continue)` — unit change sec→ms, callback arg gone (UI polls `isScanning()`)
- `NimBLEAddress::getNative()` → `getBase()->val`
- `setAdvertisementType(MODE)` → `setConnectableMode(MODE)`
- `addData(std::string(...))` → `addData(uint8_t*, size_t)`
- Server/characteristic callbacks now take `NimBLEConnInfo&`
- `NimBLEHIDDevice::inputReport/manufacturer/hidInfo/...` → `getInputReport/setManufacturer/setHidInfo/...`
- `getServices()/getCharacteristics()` return vector by reference, not pointer
- `NimBLEDevice::getInitialized` → `isInitialized`

All 13 BLE feature files compile clean + BLE scan tested on-device
(enumerates devices over 6s, no reboot).

### Added — full platform migration

Platform moved to `pioarduino/platform-espressif32@55.03.38` (Arduino
Core 3.3.8 / ESP-IDF 5.5.4) with
`bruce_esp32-arduino-libs-20260123`. Migration was required for recent
NimBLE/RadioLib/lwIP versions — deauth was solved separately by the
symbol override above.

Toolchain fallout (fixed):

- `c5_cmd.cpp`, `mesh.cpp` — ESP-NOW recv callback signature changed in
  IDF 5.x from `(mac, data, len)` to `(recv_info, data, len)`. Wrapped
  in `#if ESP_IDF_VERSION_MAJOR >= 5` for dual-platform builds.
- `meshtastic_node.cpp` — `esp_read_mac` / `ESP_MAC_WIFI_STA` moved to
  `esp_mac.h`. Gated on the same macro.
- RMT legacy driver (`driver/rmt.h`) conflicts with IDF 5.5 `driver_ng`
  at boot — stubbed out in `subghz_record/replay/broadcast` pending a
  proper migration to the new `rmt_tx.h/rmt_rx.h` API. Those three
  features are no-ops in v0.4; scan/spectrum/brute force still work.

Rollback path: `cp platformio.ini.stable platformio.ini` + `git checkout
v0.3.0` — but you don't need it, v0.4 just works.

Build note: must run from WSL2 / native Linux, not Git Bash on Windows.
pioarduino's `idf_tools.py` hard-fails on MSys environment markers. See
`docs/v0.4-platform-migration.md`.

### Added — SaltyJack LAN attack suite (phase 1)

### Added — SaltyJack LAN attack suite (phase 1)

New top-level submenu (`j` from root) that ports LAN-side pentest attacks from
[@7h30th3r0n3](https://github.com/7h30th3r0n3)'s [Evil-M5Project](https://github.com/7h30th3r0n3/Evil-M5Project)
and [RaspyJack](https://github.com/7h30th3r0n3/Raspyjack). Named in homage.

- **SaltyJack ▸ About** — homage landing page, credits, arsenal overview
- **SaltyJack ▸ DHCP Starve** — floods the associated network's DHCP server
  with random-MAC Discover/Request cycles until the pool is exhausted. Live
  counters for discover / offer / request / ACK / NAK. Auto-detects pool
  exhaustion (NAK >= 20). Requires POSEIDON to be associated to the target
  WiFi first.

Phase-2 attacks coming in subsequent commits: Rogue DHCP (STA + AP modes),
Responder (LLMNR + NBT-NS + SMB1 NTLMv2), WPAD proxy NTLM harvest, on-device
NTLMv2 wordlist cracker. All direct ports of Evil-Cardputer source with
proper attribution in every file.

Hardware path: works now on WiFi STA mode (device joins target). Once the
user's W5500 SPI Ethernet module arrives, same attacks work over wired too
via lwIP's transport-agnostic `netif`.

## [0.3.0] - 2026-04-17

### Added — Meshtastic node (full participant)

POSEIDON is now a full Meshtastic leaf node on the default LongFast public channel,
not just a listener. Four new menu entries under LoRa:

- **Mesh Chat** (`c`) — live feed of received text messages, type to broadcast
- **Mesh Nodes** (`n`) — scrollable roster of seen nodes with short name, id, SNR,
  RSSI, hops, last-seen, GPS pin indicator. ENTER opens page screen for that node
- **Mesh Page** (`p`) — direct-message a specific node (paging)
- **Mesh Pos** (`g`) — toggle periodic Position broadcast; POSEIDON appears as a
  pin on other Meshtastic apps when GPS has a fix

Wire-level compatibility (byte-exact vs firmware v2.7.23):

- LoRa PHY: 906.875 MHz, SF11, BW250, CR4/5, preamble 16, sync 0x2B, CRC on
- 16-byte packet header (to/from/id/flags/channel/next_hop/relay_node) LE
- AES-CTR-128 with default LongFast PSK, counter block in bytes 12-15 of nonce
- Hand-rolled protobuf codec for Data, User, Position (no nanopb dep)
- Node ID derived from WiFi MAC matching `NodeDB::pickNewNodeNum`
- Packet ID = 10-bit counter | 22-bit random, non-zero guarantee

Leaf-only design:

- We receive and send but do not forward other nodes' packets
- No PKI (AES-CCM + Curve25519), MQTT, ACKs, telemetry, multi-channel

### Fixed — LoRa spectrum rewrite + freeze + ESC (2026-04-17)

The LoRa analyzer was freezing on a blank screen when a frequency was
selected, and ESC wasn't backing users out of bar/waterfall modes.

Root cause of the freeze: `run_bars` and `run_waterfall` were retuning
the SX1262 210+ times per frame (one per pixel column) via a full
standby → setFrequency → startReceive → RSSI dance. Any single retune
hanging on a BUSY wait froze the whole feature. Plus, the SX1262's RSSI
is wideband at the tuned frequency — you can't actually get per-bin
spectrum from a single reading, so the sweep was misleading anyway.

**Rewrite:**

- Tune once at band center, stay in continuous RX (no sweep per frame)
- Sample ambient RSSI per frame — non-blocking, ~1 ms
- X-axis reinterpreted as time instead of frequency (honest about what
  the signal actually shows)
- New packet-capture pipeline: `poll_packet()` pulls real LoRa frames
  as they arrive and buffers them in a 6-deep history ring (RSSI, SNR,
  size, age) — every view now shows detected packets as an overlay
- All three modes retained with clearer semantics:
  - **Bar Meter** — RSSI bars over time with peak hold + packet overlay
  - **Waterfall** — scrolling RSSI heatmap with packet overlay
  - **Oscilloscope** — single-frequency waveform, trimmable with +/-
- TAB cycles band and retunes once instead of sweep-per-frame
- Tight input polling (every 4 ms) in bars and waterfall so ESC/backtick
  catches quick taps — the slow-render + delay(15) pattern was dropping
  key presses below ~10 Hz

### Fixed — LoRa PI4IOE antenna switch + boot loop (2026-04-17)

LoRa feature was panic'ing the whole device with a `Guru Meditation
Error: LoadProhibited` on Core 1. Panic traced to `M5.getIOExpander(0)`
returning a reference to an unregistered slot, which then LoadProhibited
as soon as a method was called on it. Nothing in POSEIDON ever registers
an IOExpander with M5Unified.

The esp_restart() fallback in `lora_radio()` then put the device into
a hard boot loop cycling every few hundred ms — `rst:0x3 RTC_SW_SYS_RST`
forever, device unusable.

**Fix:**

- Replaced `M5.getIOExpander(0)` with direct I2C writes to the
  PI4IOE5V6408 at address 0x43 via `M5.In_I2C` — register 0x01 for
  direction, 0x05 for output, with a presence probe so missing hats
  log a warning instead of hanging
- `lora_radio()` now returns a dummy `SX1262` instance (disconnected
  pins, all RadioLib calls no-op or return error) instead of calling
  `esp_restart()` on null. Any code path that reaches for the radio
  before `lora_begin()` now fails gracefully with a log warning

### Fixed — WiFi deauth correctness (2026-04-17)

Testers reported POSEIDON's deauth was noticeably weaker than Flipper Marauder,
Ghost ESP, and aircrack-ng. Audit of the deauth pipeline found the primary path
(`feat_wifi_deauth`) was firing frames self-addressed to the AP's own BSSID —
no client ever saw a frame addressed to it or broadcast. Plus several
secondary issues that added up to real-world ineffectiveness.

**Core fix:**

- `wifi_deauth.cpp` — `addr1` (destination) now correctly set to broadcast
  `FF:FF:FF:FF:FF:FF` for the sweep phase, and to specific STA MACs for unicast
  rounds. Was previously hardcoded to the target BSSID, which is a no-op.

**Attack pipeline hardening:**

- Every deauth frame is now paired with a disassoc frame (subtype 0xA0,
  reason 8). Mirrors aircrack-ng `--deauth`, Marauder, and Ghost ESP patterns.
  Some client drivers ignore one but honor the other.
- Sequence Control field now increments per frame (starts at a random 12-bit
  seed). Previously static zero, which caused modern client drivers and AP
  firmware to rate-limit or drop our frames as apparent duplicates.
- `esp_wifi_80211_tx` return value now checked at every call site. A `drops:`
  counter surfaces driver-level rejects to the UI so you can see when the
  blob is filtering frames vs actually sending them.
- Targeted mode (`feat_wifi_deauth`) now runs a promiscuous sniffer in parallel
  with the attack to harvest connected STA MACs, then alternates broadcast
  bursts + unicast bursts to each learned client. Matches aircrack-ng's
  64-frame alternating pattern.
- Channel-hopper in `wifi_clients_all` no longer races unicast/broadcast
  bursts. The hotkey deauth handlers lock the hopper for the duration of the
  burst, restore after.

**New safety:**

- PMF / 802.11w / WPA3 warning screen before firing targeted deauth against
  WPA3-PSK, WPA2/WPA3 transition, WPA2-Enterprise, or WPA3-ENT-192 targets.
  These use Protected Management Frames which cryptographically drop plain
  deauth — previously the UI showed "flooding 40fps" with zero actual kicks.

**New shared code:**

- `src/features/wifi_deauth_frame.h` — single source of truth for frame
  construction. Deauth + disassoc pair builder, correct 802.11-2016 Sequence
  Control encoding, PMF detection helper. All four deauth sites now use it.

**Docs:**

- `docs/deauth-injection-patch.md` — explains why stock ESP-IDF's WiFi blob
  filters some spoofed-addr2 frames at the TX FIFO, and documents the
  platform-fork approach for full parity with Marauder/Ghost ESP on-air
  effectiveness. Not required for the above fixes to land; the blob patch
  is a multiplier, not a replacement.

**Triton integration:**

- Triton's background hunt task now routes all broadcast deauths through the
  shared `wifi_deauth_broadcast` helper — so TM_HUNT, TM_STORM, and TM_SURGICAL
  modes inherit the disassoc pair + seq increment. Previously Triton was
  firing deauth-only frames with static seq=0, same way the interactive
  features used to. Triton's effectiveness against stubborn clients should
  jump commensurately.

**Testers:** rebuild + reflash. No config changes required. You should see
the `drops:` counter in the targeted deauth UI and an `sta:N` counter showing
learned clients. Feedback welcome — specifically whether previously stubborn
targets (modern iPhones / Androids, OpenWrt APs) now kick.

### Fixed — LoRa crash on frequency select (2026-04-17)

Testers reported POSEIDON crashing the moment a frequency was picked in a
LoRa feature. Two bugs compounded:

- `lora_hw.cpp` was passing `cfg.bw_khz / 1000.0f` to RadioLib's `setBandwidth`,
  which expects **kHz** directly. The 125 kHz preset became `0.125` — not a
  valid SX1262 bandwidth — and the call silently errored out. The radio was
  then left in a half-configured state that crashed on the next retune.
- `lora_spectrum.cpp` `lora_read_rssi` retuned the SX1262 while it was still
  in RX mode from the previous sweep iteration. The BUSY line never deasserted
  and RadioLib eventually aborted mid-sweep.

**Fix:**

- Pass `cfg.bw_khz` unchanged (no divide-by-1000)
- Check return values on every post-`begin()` setter so future invalid config
  fails loud at init instead of crashing later
- Call `radio.standby()` before every `setFrequency` in the spectrum sweep
  and check the `startReceive` return value too

## [0.1.0] - 2026-04-14

First tagged release. Everything up to this point.

### Added

- **Core shell:** hierarchical letter-mnemonic menu, slide transitions
  between submenus, scrollable lists with cursor-centered windowing,
  per-item info panels via the `=` key, lazy radio-domain switcher
  (WiFi ↔ BLE ↔ off) to survive ESP32-S3 RAM constraints.
- **Visuals:** Hokusai Great Wave splash with magenta scanline materialization
  - title glow-in, per-feature dashboard chrome (hex storm backdrop,
  magenta title bar, cyan frequency bars, corner radar sweep, smooth
  border-fade strobe on events), full-screen action overlays for
  capture moments (matrix rain / radar / waves / glitch blocks).
- **WiFi arsenal:** scan with open-only filter, per-AP client list + global
  client hunter (vendor + DHCP hostname), targeted deauth + broadcast
  deauth (now auto-scans + nukes every AP without selection), deauth
  detector, AP clone, 4-template Evil Portal, beacon spam, probe request
  sniff, karma, PMKID + full 4-way EAPOL handshake capture, 2.4 GHz
  spectrum analyzer, WiGLE 1.6 CSV wardriving, saved-WiFi connect.
- **BLE arsenal:** classifying scan (OUI + Continuity subtype + Fast Pair
  IDs + SIG UUIDs via `ble_db`), spam (Apple / Samsung / Google / Windows),
  HID Bad-KB with disguise picker, AirTag / Find-My tracker detect +
  Geiger-counter locator, GATT explorer, connection flood with
  kill-scan-first fix, karma, Sour Apple (CVE-2023-42941), Find-My
  broadcaster (1/8/32 flock), Salty Deep Lovense/WeVibe controller,
  connectable GATT clone, iBeacon, passive sniffer CSV.
- **Network tools:** port scan, ping, DNS, LLMNR+NBT-NS+mDNS Responder
  (+ SMB:445 stub), UPnP/SSDP scanner, RaspyJack-style LAN Recon
  (ARP sweep → portscan → banner grab → OUI → CSV).
- **Triton:** autonomous handshake gotchi with ε-greedy softmax RL
  channel picker, mood-driven ASCII face, hashcat 22000 output, learned
  brain persisted to SD. Now uses C5 in parallel: rotates through 5 GHz
  deauths every 6s to cascade dual-band clients back to 2.4.
- **C5 companion:** ESP-IDF v5.5.4 firmware for the ESP32-C5 with dual-band
  WiFi scan (2.4 + 5 GHz, country=US for full UNII coverage), 802.15.4
  Zigbee sniffer with active beacon-request injection + live channel hop
  indicator, 5 GHz deauth (first pocket tool to do this), WS2812
  NeoPixel status LED with mode-driven palette.
- **Other:** IR TV-B-Gone + generic IR remote, ESP-NOW mesh, DuckyScript-lite
  BadUSB runner, file browser, clock, flashlight/stopwatch/dice/morse/
  MAC-rand/calc/screen-test tools, GPS NMEA parser, per-MAC hostname
  cache via DHCP Option 12 parsing.
- Firmware version string (`v0.1.0`) on splash, About screen, and serial boot.
- GitHub Actions build CI with firmware artifact upload on tag push.

### Changed

- `Deauth all` no longer prompts for AP selection. Scans first, then
  rotates through every AP found blasting broadcast deauths. Deeper
  bursts per AP (32 frames × 6ms) so the attack actually lands before
  rotation.
- Dashboard border strobe is now smooth 500 ms magenta fade instead of
  hard 60 ms on/off, rate-limited to min 900 ms between flashes.
- WiFi scan + clients lists remember cursor across menu exits.

### Fixed

- C5 status reboot: all C5 features now enter via `radio_switch(RADIO_WIFI)`
  so BLE tears down cleanly before WiFi mode flips. Raw `WiFi.mode(WIFI_STA)`
  was racing with in-flight NimBLE callbacks.
- C5 peer / result arrays were mutated by the ESP-NOW recv callback
  while the UI printed names → half-written entries lacked null terminators
  → printf walked past buffer → TWDT reset. Now all access is under a
  `portMUX` critical section and the UI uses a safe `c5_peer_name_copy()`.
- BLE init on ESP32-C6 boards no longer calls
  `esp_bt_controller_mem_release(ESP_BT_MODE_CLASSIC_BT)` — that was
  corrupting NimBLE init.
- NimBLE UUID extraction was reading chars 32-35 of the canonical form
  (`"34fb"`); fixed to chars 4-7 (`"XXXX"`).
- BLE flood stopping any lingering scan + canceling in-flight connects.
- Probe/deauth frame MAC byte order now matches NimBLE LE.
- Dropped dead OPI/QSPI PSRAM init (fails on this Cardputer unit);
  codebase no longer assumes PSRAM exists.
- SD card mount: all features now go through `sd_helper::sd_mount()`
  which uses the Cardputer's actual SPI pinout (40/39/14/12). `SD.begin()`
  with defaults was silently failing everywhere.

### Security notes

POSEIDON is a pentesting tool. It is authorized for use on networks and
devices you own or have written permission to test. See README "Legal"
section.
