# POSEIDON v5 gate — bench run sheet

Tick-through for the ESP-NOW v5 release gate. Bench: **1× Cardputer + 1× C5 + 1× GODZILLA**,
all serial **115200 8N1**. Full step detail + key facts: `docs/de-test-procedures.md`. Log results
in `docs/POS-AUDIT-LOG.md` (append rows, never edit history).

**Source basis** (the owner, 2026-12-13): each new section states, before it runs, the primary source it rests on
(ESP-IDF/Arduino source, datasheet section, upstream code) and how another project handles the same thing. No
basis, no run. Sections A–E predate the field.

Serial monitor (PlatformIO, per board, swap COMx):
`& "$env:USERPROFILE\.platformio\penv\Scripts\python.exe" -m platformio device monitor -b 115200 -p COMx`

## A–C — DONE ✓ (POS-AUDIT-127, 2026-12-04)
- [x] **A** C5 boot `ESP-NOW version=2`
- [x] **B** Cardputer `5` → Status: 2 peers (C5-5980 + GODZILLA), green dot; PONG
- [x] **C** Scan 5G+2G returns a 5G-badged AP (v5 1024-byte large-frame path)

## D — SoftAP ↔ ESP-NOW coexistence  → POS-AUDIT-128
No arming step (SAFE/ARMED gone in 0.9.3). Use the **C5** AP Clone (`5` → AP Clone), not host Wi-Fi AP Clone.
- [ ] 1. `5` → Status: both peers green; note C5 free heap (baseline)
- [ ] 2. `5` → AP Clone → scan → pick AP → start; status line shows **channel 1**
- [ ] 3. Cloned SSID appears on a phone/laptop Wi-Fi list (SoftAP up)
- [ ] 4. RESP_STATUS keeps updating (ch1, station count ticks) = ESP-NOW link alive with SoftAP up
- [ ] 5. `5` → Status: C5 still green AND GODZILLA still green + still publishing
- [ ] 6. STOP from Cardputer → SoftAP disappears promptly; peers stay green
- [ ] 7. (optional, not a fail) force non-ch1 clone → link goes unreachable till the ~5-min cap; record if run

**Pass:** SoftAP up; RESP_STATUS flowing on ch1; both peers green; GODZILLA still publishing; STOP lands.
**Fail:** a peer drops; no RESP_STATUS with SoftAP up; STOP doesn't land; GODZILLA knocked off.

## E — NVS survives an app-only reflash  → POS-AUDIT-129
**App-only upload only** (`pio run -e cardputer -t upload --upload-port COM<y>`). NOT the erase/factory web-flasher (that wipes NVS by design — expected, not this test).
- [ ] 1. Set + record before-vector: SFX volume (non-default) + mute; non-default Theme; GPS user-enable ON; screensaver timeout changed
- [ ] 2. Power-cycle once; confirm before-vector persists (reached NVS, not just RAM)
- [ ] 3. App-only reflash: `pio run -e cardputer -t upload --upload-port COM<y>` (no erase)
- [ ] 4. After reboot: every recorded setting survived = NVS preserved
- [ ] 5. (optional C5) `idf.py -C c5_node app-flash -p COM<x>` (app-only, never erase-flash); confirm survives

**Pass:** every recorded setting survives the app-only reflash.
**Fail:** settings reset to defaults (flag the namespace).

## After D & E
A–C passed + D & E logged pass → all A–E green → v5 gate fully cleared (closes the on-device half of R1),
RC may carry v5. A fail is logged (new row) and is a signal to the owner, not an automatic block.
