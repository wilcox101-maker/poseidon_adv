# GODZILLA UI evaluation and enhancement plan — PUIE, 2026-12-07

Basis: poseidon_adv master `8b31b3c`. Every screen was host-rendered on all three boards
(`tools/render_godzilla`), the interactions were traced in `godzilla_node/main/gz_ui*.cpp`, and the
Cardputer's `src/features/c5_godzilla.cpp` was reviewed. This is host evidence only; nothing here is
bench-verified.

## Progress
| # | Item | PR | State |
|---|---|---|---|
| 1 | Settings entry (hub gear tile) | #221 | CI green, awaiting merge |
| 2 | Layout faults (title zone, chips) | #222 | CI green, awaiting merge |
| 3 | Alert → Hunt, strength bar | #223 | CI green, awaiting merge |
| 4 | Hunt keep-awake, heat, peak hold | #224 | CI running |

The four branch from master independently. Whichever merges second or later needs master merged into it,
with small overlaps in `gz_ui.cpp`, `gz_ui_chrome.cpp` and `CHANGELOG.md`.

## Verdict
The navigation model is sound: a five-screen ring, persistent chrome, a hub, and gestures explained on first
run. Signals → Hunt is a good core loop. The gaps are mostly **wiring and consistency**, not missing engines:
- a finished feature (the customiser, with the alert settings and three faces) had no way in;
- the alert pop-up was a dead end;
- there were a few board-specific layout faults;
- the Cardputer view is a bench readout rather than a tool.

## Findings

### A. Broken or unreachable
1. **The customiser was never reachable.** `gz_face_customiser_*`, the Minimal and Modular faces, and the
   per-family Alerts page are built and persisted, but nothing opened them (since 2026-11-20). As a result:
   - the alert mask was always "all on";
   - the case finish couldn't be changed;
   - the ES3C28P had no settings surface at all.

   It also turned out that the watch is always the Classic face (no face dispatcher exists), and that
   always-on only dims the alert overlay. Only Alerts and Case finish have a live effect. → #221
2. **The top-bar title collided with the page dots on the round 1.85B** because of a fixed 56 px name zone.
   → #222
3. **The ES3C28P chip row clipped:** "Alerts 5" ran off its pill. → #222
4. **The alert overlay's mini-radar plotted a hashed bearing.** That is the invented direction the list-view
   redesign retired. → #223

### B. Workflow friction
5. **An alert was a dead end:** dismiss was the only action. → #223
6. **Hunt on the ES3C28P dimmed mid-walk.** No IMU, so only touch wakes it. → #224
7. **A list tap jumps straight into Hunt,** with no way to inspect a row without retargeting. Lab already has
   tap-for-detail, so the two lists are inconsistent.
8. **Hunt's empty state still described the retired radar dial.** → #224 (text); a route to Signals is in #5
   below.
9. **Status is 11–13 lines of text,** and its actions (tap: self-test, hold: Recon) are hidden gestures.
   Recon is a real workflow behind a long-press on a diagnostics page.
10. **The top-bar alert badge isn't a separate target:** a tap anywhere on the bar opens the hub.

### C. Consistency and presentation
11. **BLE Lab looks like a different app:** plain text rows, cryptic tags ("Sensr?", "Tg4"), no strength bars,
    and the panel half empty.
12. **The AMOLED 2.06 (410×502) is under-used.** It uses the same fixed Montserrat sizes as 240×320, and the
    top bar looks thin.

### D. Cardputer side (`C5 → x GODZILLA dets`)
13. **A bench readout, not a tool:** newest rows only, no scrolling or selection, no alerts-only filter, no
    per-node view, and it's filed under the C5 menu.

## Enhancements — ranked
Size: S ≤ ½ day, M ≈ 1 day, L > 1 day. All passive and UI-side unless marked **PSPE**.

| # | Enhancement | Fixes | Size | State / notes |
|---|---|---|---|---|
| 1 | Settings entry: a hub gear tile opens the customiser with only the live rows (Alerts; Case finish on RTC boards); the face rows sit behind `GZ_CUST_FACE_ROWS` | A1 | M | #221 |
| 2 | Layout faults: measured title zone; compact chip labels at 240 px | A2, A3 | S | #222 |
| 3 | Alert → Hunt: HUNT button; RSSI strength bar replaces the hashed-bearing mini-radar | B5, A4 | S–M | #223 |
| 4 | Hunt keeps the screen awake while the target is heard; heat-coloured dBm; peak-hold line | B6, B8 | S | #224 |
| 5 | Row detail sheet on Signals (family, address, channel/addr-type, hits, age, pinned) with HUNT and PIN; Hunt's empty state links to Signals | B7, B8 | M | next |
| 6 | Status tidy: summary card plus diagnostics; Recon as a visible REC button; self-test as a visible button | B9 | S–M | Recon on SD boards only |
| 7 | Tapping the alert badge opens Signals filtered to Alerts | B10 | S | |
| 8 | Lab restyle to the Signals row style | C11 | M | keep Lab's 1 Hz re-sort |
| 9 | AMOLED scaling pass (font choice by `GZ_UI_S`, thicker chrome) | C12 | M–L | after 1–8 |
| 10 | "With you for N min" on repeat-gated trackers | new | M | **PSPE**: needs a first-seen time in the radar row |
| 11 | On-device session history of the last ~20 alert events | new | M | **PSPE** owns the store (bounded RAM ring) |
| 12 | Cardputer GODZILLA view → a real tool: scrolling, Enter for detail, `a` alerts-only, `n` per-node, node list | D13 | M–L | Cardputer heap rules apply |
| 13 | Face dispatcher, so the customiser's Face/Accent/Background/Pod rows do something (then `GZ_CUST_FACE_ROWS=1`) | A1 | L | the Minimal / Modular / Command faces exist but are never shown |

Bench-gated and unchanged: **P3 tilt-to-step** waits for the P1/P2 bench.
