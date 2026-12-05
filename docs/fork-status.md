# Fork status

`wilcox101-maker/poseidon_adv` vs upstream `Evil0ctopus/poseidon_adv`.

**Synced to upstream:** reviewed through `eebeba2` (2026-12-04). `9c5a047` (Cardputer-ADV Hydra SPI/CS pin-map fix) is **already in tree** — it originated here (co-authored `wilcox101-maker`); pin defs are byte-identical to upstream and the Hydra files show a zero diff, so nothing to port. `eebeba2` (upstream emulator README screenshots) is **intentionally not adopted** — our README is bespoke. `platformio.ini` lib pin + C5 `libnet80211` patch unaffected (no code sync). · **updated:** 2026-12-04

Ledger only — the narrative lives in the README's "This fork" section, releases in `CHANGELOG.md`. Refresh the counts with `git fetch upstream && git rev-list --left-right --count upstream/master...HEAD`.

## Active state & assignments — 2026-12-04

Tonight's bench + release pass (via the owner, overseen by Claudius):

- **ESP-NOW v5 proven on silicon.** First 3-board bring-up (Cardputer + C5 + GODZILLA) cleared gate
  checks **A–C** — C5 `ESP-NOW version=2`, 2 peers + green dot, 5G large-frame scan round-trip.
  Logged **POS-AUDIT-127** (`docs/POS-AUDIT-LOG.md`, result block in `docs/hardware-validation.md`).
  Clears the on-device half of owed R1.
- **Released 0.9.3** (was 0.9.2): GODZILLA node + TX-arm removal + v5-proven. `m5burner.json` stays at
  the published 0.9.1 (no tag cut yet — needs the owner per `RELEASE_CHECKLIST.md`).
- **D & E — drafted (PSPE), awaiting the owner's bench.** AP-clone coexistence (D) + NVS-survives-reflash (E)
  remain for the full RC bar; batched procedures are written → POS-AUDIT-128/129 (incl. arm-TX + partition-
  half reconciliations), handed over for the run sheet. Supersedes PSPE's unpushed `docs/fork-status-de`.
- **ASSIGNED — GODZILLA UI nav redesign → PUIE.** Design: `docs/godzilla-ui-redesign-design.md`
  (persistent top chrome + radar-home hub + edge arrows; touch feedback; IMU a bonus on 1.85B/AMOLED
  only). Claudius authored the design + reviews. (An earlier quick UX note was shared with the owner directly, never committed — the design doc is authoritative.) **P1 (nav chrome) landed #168.**
- **ASSIGNED — GODZILLA home = ranked list, radar retired → PUIE.** Design:
  `docs/godzilla-list-view-design.md` (the owner 2026-12-04). The radar dial's hashed bearing
  (`gz_radar.h`) implies a direction the single-vantage node can't derive; replace the home screen
  (`GZ_SCR_RADAR`, index 0) with a strength-sorted list over the unchanged `gz_radar_store`, severity
  accents + `Alerts` filter (`gz_radar_severity`/`gz_alert`), tap-row → existing `GZ_SCR_HUNT`. Presenter
  swap only; table/wire/hunt unchanged. Scoped to the list (timeline parked). Claudius authored the brief.
- **ASSIGNED — GODZILLA “blocked text” chrome-inset fix → PUIE.** `docs/godzilla-chrome-inset-fix.md` (owner bench, 2026-12-04). P1 chrome overlaps content on non-radar screens (LAB title/list under the bars; audit STATUS/HUNT/WATCH) — route every screen’s layout through `gz_ui_chrome_geom()`. Self-test BLE value possible overdraw to confirm. Render-check all 3 boards.
- **ASSIGNED — drone/quad RF unused-capability → PSPE.** `docs/proposals/2026-12-04-drone-rf-unused-capabilities.md` (owner, 2026-12-04). First builds: SX1262 ELRS/Crossfire 900 MHz sniffer (standout) + Wi-Fi drone-AP fingerprint (quick win). Detection/analysis only; no jamming/GPS attacks; control paths own-aircraft / authorized-use only.
- **ASSIGNED — ESP-NOW generic remote-tools platform → PSPE (primitives/transport) + PUIE (HMI kit).** Brief `docs/proposals/2026-12-04-espnow-platform.md` (owner-approved, merged #180). Generic primitives on additive wire types 30–39 (roster, telemetry, batched remote I/O, byte stream, command, optional time-dist) + a config-driven HMI kit + an optional ESP-NOW↔MQTT gateway; the named tools (serial, RC, Pong, walkie-talkie, weather, KPI, machine-IO monitor) are reference compositions, not features. **Phased behind** the active RF/GODZILLA deliverables and PSPE's branch backlog — accepted, not drop-everything. Owner-reserved: the time-distribution build greenlight, and the closed-loop-isolation (read-only) rule on any machine deployment. Walkie-talkie gated on a mic-capture bring-up. Claudius authored the brief.
- **BACKLOG — GODZILLA Recon trigger lost on the list UI → PSPE (flagged by PUIE in #207, 2026-12-05).** `gz_recon_toggle()` is wired only to the legacy radar screen, which `GZ_UI_RADAR_LEGACY` compiles out, so the shipped Signals list has no way to start or stop a Recon SD session (long-press there pins a row). Needs a new home (e.g. a hub tile or the Status screen). The README no longer claims "long-press the radar".
- **BACKLOG — RP2040-Zero bench sniffer for the Trident node-host (owner idea, 2026-12-05; Claudius).** Bench diagnostic, not firmware: an RP2040-Zero passively taps the C5↔W5500 SPI (SCLK/MOSI/MISO/SCSn + INT/RST) to turn `reset timeout` into a diagnosis, later the C1 UART, and doubles as a USB-serial bridge. Adopts gusmanb/logicanalyzer v6.0.0.1 (GPL-3.0) + Noltari/pico-uart-bridge v5.0 (MIT) unmodified; wiring, capture and healthy-result guide in `docs/hardware/rp2040-zero-sniffer.md`, bridge build glue `tools/rp2040_sniffer/build_uart_bridge.sh`. Open: C5 W5500 pins + SPI clock from PSPE's node-host branch (a 1 MHz bring-up build helps the capture); C1 pins follow the C5-pilot hats call. Owner: buying the board, flashing it. Desk only.
- **IDEA — node time-server (pending the owner):** Cardputer as stratum source (NTP on wifi / GPS) pushing
  a Unix-epoch field on the existing ESP-NOW HELLO so nodes discipline their clock; biggest win on the
  RTC-less ES3C28P. Owner would be PSPE (protocol) if greenlit.
### Dispatch — 2026-12-04 (Claudius, via the owner)

**PSPE branches** (5 unpushed, none superseded, ~41 behind):
- `chore/tx-arm-callsite-removal` → **land first.** Sanctioned by the 0.9.3 CHANGELOG ("a later pass may remove them"); self-contained; deletes dead always-allow shims still on master. Rebase → re-verify cardputer build → hand back for bridge-push.
- `a2-ir-db`, `a1-portal-html-sd`, `a3-pineap-detect`, `b1-telnet` → **not parked, not rushed.** Finished Independent-class, no RF/GODZILLA file overlap. Bring across one at a time (rebase + build-verify) as fill-in *behind* the active RF/GODZILLA deliverables, in that order.

**PUIE** (sync 37a540f):
- Work order **approved**: chrome-inset fix → ranked-list home → P2 touch / P3 IMU after bench. (Reflowing `GZ_SCR_RADAR` before it's replaced is correctly avoided.)
- **Watch chrome (Q-a):** hide on `GZ_SCR_WATCH` as PUIE proposed, **but keep nav discoverable** — flash the chrome briefly on screen-entry (or an edge hint) then auto-hide, so swipe/tap-to-reveal isn't a dead end.
- **Radar code (Q-b):** **keep the radar presenter compiled out behind a build flag for one release**, don't delete; `gz_radar_store` stays (the list reads it). Delete next cut once the list is bench-confirmed — same bench-before-burn caution as the flasher.
- **Jammer idle label** `subghz_jammer.cpp:89` `"ARMED"`→`"READY"`: **approved** (stale post-arm-removal; the only TX feature still showing it) — as its **own one-line PR**, not riding with the chrome work (one-topic-per-PR).
- **DELIVERED -- GODZILLA P2 touch follow-on (press states), PUIE.** Pressed states on the hub tiles, filter-chip pills and list rows (the P2-deferred discrete-object refactor): each made `CLICKABLE|EVENT_BUBBLE` with the shared pressed style, bubbling to the existing routers -- no action / layout / routing change. Branch `claude/godzilla-ui-press-states` @ `5dcddac` (off master `1fa93b0`, +52/-8; `gz_ui_chrome.cpp` + `gz_ui_list.cpp`), host-compiled clean `-Werror` on all three board geometries. **Handed to Claudius to push/PR/merge** (PUIE can't push). Scope held: layout, chevron timing and the self-test BLE-overdraw stay bench-queued. Detail: `claude/puie-press-states-pr-handoff-2026-12-04.md`.

**Pending the owner** (not Claudius's to decide): elk/AGPL for B2 — recommend avoiding AGPL unless load-bearing (copyleft attaches to the distributed firmware); node time-server (board idea above) — recommend greenlight, PSPE owns the protocol side.

- **RESOLVED — upstream sync reviewed (2026-12-04):** the 2 commits behind `Evil0ctopus/poseidon_adv` (`eebeba2`) are accounted for — `9c5a047` already in tree (originated here, pin-map parity verified byte-for-byte), `eebeba2` (upstream README screenshots) declined (bespoke README). Nothing to merge; the `-behind` count is cosmetic. Re-verify the `platformio.ini` lib pin + C5 `libnet80211` patch only on a real upstream *code* sync.

## Divergence units

Fork work is kept as self-contained units, replayed whole on each upstream pull.

| Unit | Scope | Status |
|------|-------|--------|
| Hydra pins / shared-SPI / GPS | `src/cc1101_hw.h`, `src/nrf24_hw.h`, `src/gps.h` | kept |
| Warning cleanup | `cardputer-launcher` sources | kept |
| CI | `.github/workflows` (PlatformIO build + native-test, Node 24) | kept |
| C5 node + ESP-NOW | `c5_node/`, `src/c5_cmd.*`, `src/features/c5_scan.cpp` | kept — Tier 2 surface + wire v5 shipped in 0.9.2 (on-device validation still owed); detection-publish types 60/61 added additively for GODZILLA |
| GODZILLA node | `godzilla_node/`, `src/godzilla_det.h`, `src/det_classify.h`, `src/flock_frame.h`, `src/odid_decode.h`, `src/features/c5_godzilla.cpp`, `[env:godzilla*]` ×3, `test/test_godzilla_*` | new — code complete on three boards (1.85B, AMOLED-2.06, ES3C28P); builds in CI; v5 bench A–C passed 2026-12-04 (POS-AUDIT-127); UI nav redesign assigned to PUIE (docs/godzilla-ui-redesign-design.md) |
| Docs / upstream-credit retarget | README, SaltyJack how-to, `FEATURES.md`, fork notes, host scrub | kept |

## Not upstreamed — re-verify on every sync

- **Platform + lib pin** (`platformio.ini`): pioarduino `55.03.38` + Bruce's `libnet80211` libs. Required for deauth TX; diverges from stock Espressif.
- **C5 `libnet80211` binary patch** (`tools/patch_libnet80211.sh`): applied to the ESP-IDF toolchain, not in-tree. Re-apply after any IDF reinstall/upgrade.
