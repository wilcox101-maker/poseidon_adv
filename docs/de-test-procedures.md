# POS-AUDIT checks D & E — bench procedures

Companion to `docs/hardware-validation.md`: expands its one-line checks **D** and
**E** into full batched procedures. Bench: **1× Cardputer + 1× C5 + 1× GODZILLA**.
Checks A–C passed 2026-12-04 (POS-AUDIT-127). Log D as **POS-AUDIT-128**, E as
**POS-AUDIT-129** in `docs/POS-AUDIT-LOG.md`. Schema: `ID | Date | Trigger | Area |
Hardware | Result | Notes`. Result states: **pass / fail / intermittent**.

Two reconciliations vs the original runbook:
1. The runbook's D says "arm TX first" — **stale.** The SAFE/ARMED interlock was
   removed in 0.9.3 (#160); AP Clone launches directly now, no arming step.
2. The runbook's E bundled "2 MB partition boots clean" + "NVS survives reflash."
   The partition-boot half is already satisfied — the C5 booted clean during A–C
   with no partition-table errors (POS-AUDIT-127). E below covers the
   NVS-survives-reflash half.

---

## D — SoftAP ↔ ESP-NOW coexistence (POS-AUDIT-128)

**Goal:** bringing up the C5's AP-clone SoftAP must not kill the v5 ESP-NOW control
link to the Cardputer, and must not knock the second peer (GODZILLA) off the bus.

**Key facts**
- Use the **C5** AP Clone: root menu `5` → "AP Clone" (`feat_c5_apclone`, C5 hotkey
  `o`). NOT the host-side WiFi "AP Clone" (`feat_wifi_apclone`) — a different SoftAP
  that doesn't test the C5 link.
- The C5 screens host the SoftAP on **channel 1 by default** (= the ESP-NOW
  channel), so the control link stays reachable. Feedback is `RESP_STATUS`
  `{frames_sent, channel}`; for AP clone `frames_sent` is the associated-station
  count. RESP_STATUS arriving while the SoftAP is up = control link alive.

**Steps**
1. Precondition: Cardputer → `5` → Status shows both peers green (C5 + GODZILLA).
   Note C5 free heap from Diagnostics if shown (baseline).
2. Cardputer → `5` → AP Clone → scan, pick a target AP → start. Confirm the status
   line shows channel 1.
3. On a phone / laptop Wi-Fi list, confirm the cloned SSID appears (SoftAP up).
4. On the AP-clone screen, confirm RESP_STATUS keeps updating (channel 1, station
   count ticks as a client joins) = ESP-NOW link alive concurrent with the SoftAP.
5. Check `5` → Status: C5 still green AND GODZILLA still green and still publishing
   detections (the SoftAP didn't evict the other peer).
6. Trigger STOP from the Cardputer: the SoftAP disappears promptly (phone loses the
   SSID), peer stays green.
7. (Optional — documents expected behaviour, NOT a fail) Force the clone to a
   non-ch1 channel: the control link goes unreachable (RESP_STATUS stops, STOP
   won't land) until the node's ~5-minute safety cap auto-stops it. Known property
   of channel-bound ESP-NOW; record if run.

**Pass:** SoftAP up; RESP_STATUS flowing on the ch1 clone; both peers stay green;
GODZILLA keeps publishing; STOP ends the clone on ch1.
**Fail:** a peer drops during the clone; no RESP_STATUS while the SoftAP is up (link
dead on ch1); STOP on ch1 doesn't land; GODZILLA knocked off the bus.
**Intermittent:** holds some runs, stalls others — record repro + run count.

Log row:
`| 128 | 2026-12-__ | v5 gate check D | SoftAP<->ESP-NOW coexist (C5 AP Clone, ch1) | Cardputer + C5 + GODZILLA | __ | SoftAP up:Y/N · RESP_STATUS during SoftAP:Y/N · C5 green throughout:Y/N · GODZILLA green+publishing:Y/N · STOP landed on ch1:Y/N · anomalies:__ |`

---

## E — NVS survives an app-only reflash (POS-AUDIT-129)

**Goal:** user / pairing state in NVS must survive a normal firmware update
(app-only reflash) — an update must not wipe settings.

**Key facts**
- NVS canaries (Cardputer namespaces): `sfx` (volume/mute), `pui` (theme / menu
  style), `gps` (user-enabled flag), `pscr` (screensaver timeout), `kerberos`
  (FIDO creds / PIN).
- **Reflash method is the whole point.** An app-only upload preserves NVS; a
  factory/erase flash (web-flasher offset 0 + erase) wipes NVS by design. Use the
  app-only path: `pio run -e cardputer -t upload --upload-port COM<y>`. Do NOT use
  the erase/factory web-flasher for this test. On a Launcher/dual-app layout use
  app `upload`, never factory flash.

**Steps**
1. Set and record a before-vector: SFX volume to a non-default level + toggle mute;
   Theme to a non-default theme; GPS user-enable ON (GPS/Wardrive); screensaver
   timeout changed.
2. Power-cycle once; confirm the before-vector persists (proves it reached NVS, not
   just RAM).
3. App-only reflash: `pio run -e cardputer -t upload --upload-port COM<y>` (app
   partition only — no erase, not the factory web-flasher).
4. After reboot: reopen the same screens; confirm every recorded setting survived =
   NVS preserved across the app update.
5. (Optional — C5) if the C5 holds pairing/state in NVS: `idf.py -C c5_node
   app-flash -p COM<x>` (app-only; never `erase-flash`); confirm it survives.

**Pass:** every recorded setting survives the app-only reflash (NVS intact).
**Fail:** settings reset to defaults after an app-only reflash (flag the namespace).
**Intermittent:** some keys survive, others reset — record which.
**Not a failure:** a factory/erase flash wiping NVS is expected and is not this test.

Log row:
`| 129 | 2026-12-__ | v5 gate check E | NVS survives app-only reflash | Cardputer (+C5 opt) | __ | before: sfx=__ theme=__ gps=__ pscr=__ · committed across power-cycle:Y/N · app-only upload (no erase):Y/N · all survived:Y/N · keys reset:__ |`

---

## After D & E

With A–C passed and D + E logged pass, all of A–E are green → the v5 gate is fully
cleared (closes the on-device half of R1), and a release candidate may carry v5 per
`release-versioning-policy.md`. A fail is still logged (append a new row, never edit
history) and is a signal to the owner, not an automatic block.
