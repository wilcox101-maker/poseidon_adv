# Fork status

`wilcox101-maker/poseidon_adv` vs upstream `Evil0ctopus/poseidon_adv`.

**Synced to upstream:** `cc0b058` (2026-10-03; upstream unchanged since) · **HEAD:** `+235 / -0` (ahead / behind) · **updated:** 2026-12-04

Ledger only — the narrative lives in the README's "This fork" section, releases in `CHANGELOG.md`. Refresh the counts with `git fetch upstream && git rev-list --left-right --count upstream/master...HEAD`.

## Active state & assignments — 2026-12-04

Tonight's bench + release pass (via Dale, overseen by Claudius):

- **ESP-NOW v5 proven on silicon.** First 3-board bring-up (Cardputer + C5 + GODZILLA) cleared gate
  checks **A–C** — C5 `ESP-NOW version=2`, 2 peers + green dot, 5G large-frame scan round-trip.
  Logged **POS-AUDIT-127** (`docs/POS-AUDIT-LOG.md`, result block in `docs/hardware-validation.md`).
  Clears the on-device half of owed R1.
- **Released 0.9.3** (was 0.9.2): GODZILLA node + TX-arm removal + v5-proven. `m5burner.json` stays at
  the published 0.9.1 (no tag cut yet — needs Dale per `RELEASE_CHECKLIST.md`).
- **OPEN — D & E (PSPE drafting):** AP-clone coexistence (D) and NVS-survives-reflash (E) remain for
  the full RC bar; PSPE is drafting batched procedures → POS-AUDIT-128/129.
- **ASSIGNED — GODZILLA UI nav redesign → PUIE.** Design: `docs/godzilla-ui-redesign-design.md`
  (persistent top chrome + radar-home hub + edge arrows; touch feedback; IMU a bonus on 1.85B/AMOLED
  only). Claudius authored the design + reviews. (An earlier quick UX note was shared with Dale directly, never committed — the design doc is authoritative.)
- **IDEA — node time-server (pending Dale):** Cardputer as stratum source (NTP on wifi / GPS) pushing
  a Unix-epoch field on the existing ESP-NOW HELLO so nodes discipline their clock; biggest win on the
  RTC-less ES3C28P. Owner would be PSPE (protocol) if greenlit.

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
