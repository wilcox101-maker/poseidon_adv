# GODZILLA list view — design note (home screen)

Status: brief for PUIE · Author: Claudius (overseer, for the owner) · 2026-12-04
Scope: the node home screen only. Hunt, lab, watch and status screens are unchanged
except for the tap-in wiring in §6.

## 1. Intent

Replace the radar dial on the GODZILLA home screen (`GZ_SCR_RADAR`) with a ranked
signal-strength **list**. The list is the honest, dense-field-safe presenter for the
detections the node already holds. The warmer/colder **hunt** screen (`GZ_SCR_HUNT`,
already built) stays as the per-device drill-down.

This note is scoped to the list, per the owner (2026-12-04). The timeline/strip-chart idea
explored in chat is parked, not adopted.

## 2. What's wrong with the dial

Grounded in `godzilla_node/main/gz_radar.h` and `gz_ui_radar.cpp`:

- The dot **radius** is honest: `radius from RSSI, strong = centre` (clamped
  `GZ_RADAR_RSSI_WEAK -95 .. GZ_RADAR_RSSI_STRONG -35`).
- The dot **angle** is not. `gz_radar.h`: *"angle from an FNV-1a + fmix32 hash of
  (kind, address)"*. It is a stable hash of the MAC, chosen only so a dot keeps its spot
  between refreshes. It encodes **no bearing** — the node has one vantage and no antenna
  array, so angle-of-arrival does not exist. The sweep line is pure animation.
- A PPI dial *reads* as "angle = direction." Users will infer a location the hardware
  cannot provide. At 20+ devices the dial is also unreadable: 48 rows (`GZ_RADAR_MAX`)
  of hash-scattered dots is noise.

The list keeps every honest field and drops the invented angle.

## 3. The design

Portrait reference mock (ES3C28P 240×320) delivered in chat 2026-12-04. Row shape:

```
┌──────────────────────────────────────────────┐
│ ● Pixel 8                                 -41 │   ← dot=family, name, live dBm
│   Wi-Fi probe · public      ▇▇▇▇▇▇▇▇▇▇▁▁▁▁     │   ← family·MAC-type, RSSI bar
├──────────────────────────────────────────────┤
│ ● Watch                                   -47 │
│   BLE · random              ▇▇▇▇▇▇▇▇▁▁▁▁▁▁     │
└──────────────────────────────────────────────┘
```

- **Sorted strongest-first** (by `rssi`, desc). The thing worth attention is always on
  top; no scrolling to find it.
- **Scroll** the tail (reuse the existing `LV_DIR_VER` scrollable list already used by
  the status/lab screens — see `s_st_list` in `gz_ui.cpp`).
- **Fade/evict** on the table's own clocks: dim past `GZ_RADAR_FADE_MS` (30 s), drop
  past `GZ_RADAR_TTL_MS` (60 s). Same behaviour the dial used.

## 4. Data model — reuse as-is

No change to the table or store. The list is a new presenter over the existing
`gz_radar_table_t` / `gz_radar_store` (spinlocked snapshot). Fields already present on
`gz_radar_row_t`:

| Row field | List use |
|---|---|
| `rssi` | strength bar (scale `-95..-35`) + live dBm value |
| `family` | dot colour + subtitle via `gz_radar_family_name()` |
| `kind` (WIFI/BLE), `aux` (channel / addr_type) | subtitle: `Wi-Fi probe · public` / `BLE · random` |
| `addr[6]` | identity fallback (see §7), and the hunt target |
| `hits`, `last_seen_ms` | age column / fade |

The honest axes (`rssi`, `family`, `last_seen`) are exactly what the list shows. The
only geometry dropped is `gz_radar_xy()` and the hashed bearing.

## 5. Severity — surface the alerts the dial buried

`gz_radar_severity(family)` already classifies every row into
`GZ_SEV_SURVEIL` (Flock, Raven, Remote ID, skimmer, LE gear, ALPR),
`GZ_SEV_TRACKER` (Find My, AirTag, Tile, SmartTag, covert camera, smart glasses), or
`GZ_SEV_NEUTRAL`. The P1 chrome already counts alert-eligible rows (`gz_alert.h`,
`gz_radar_store.h`).

In the list, severity drives a **left-edge accent** on the row (red = surveillance,
amber = tracker, none = neutral) and a filter chip:

- Filter chips: `All N` · `BLE n` · `Wi-Fi n` · `AP n` · **`Alerts n`** (surveil+tracker).
- `Alerts` is the one filter that overrides the strength sort — a weak AirTag you can't
  see still matters. Within `Alerts`, sort surveil before tracker, then by `rssi`.

This is honest (severity is a family classification, not a position) and it is the
single most useful thing the node can tell the operator.

## 6. Interaction / wiring

- **Tap a row** → load `GZ_SCR_HUNT` with that row's `(kind, addr)` as the hunt target.
  The hunt screen and `gz_ui_hunt_*` already exist; this is a target handoff, not new
  work. Long-press on hunt already means "stop hunting" (`gz_ui_hunt_long_press`), so the
  back path is unchanged.
- **Long-press a row** (optional, §8) → pin to top, sticky above the strength sort.
- The list lives inside the P1 chrome (top bar, page dots, edge arrows, swipe-down-home)
  landed in #168. Home stays screen index 0 in the ring
  (`radar → hunt → lab → watch → status`); rename the slot `GZ_SCR_LIST` for clarity and
  update `k_scr_name` / `k_scr_icon`.

## 7. Build steps for PUIE

1. Add `gz_ui_list.{h,cpp}`: a vertical-scroll list presenter over a `gz_radar_store`
   snapshot, rows per §3/§5, sorted per §3. Reuse the status/lab list scaffold.
2. Point home (`GZ_SCR_LIST`, was `GZ_SCR_RADAR`, index 0) at it; swap the refresh
   dispatch at `gz_ui.cpp:541` from `gz_ui_radar_refresh` to `gz_ui_list_refresh`.
3. Filter chips incl. `Alerts`, backed by `gz_radar_severity` / `gz_alert`.
4. Row tap → `GZ_SCR_HUNT` target handoff.
5. Retire the dial presenter: remove the dial/sweep/dot build in `gz_ui_radar.cpp`.
   Leave `gz_radar_xy()` and the hashed-bearing in `gz_radar.h` for now but mark
   deprecated and unused by the UI (native tests may still reference the geometry;
   don't break them in this PR — rip the dead geometry in a follow-up).
6. Keep all three board profiles building (`godzilla`, `godzilla-amoled206`,
   `godzilla-es3c28p`); the round boards give up width to the P1 strips, so the list
   must lay out from the chrome insets, not the full panel.

## 8. Open choices (Claudius' calls unless the owner/PUIE overrides)

- **Unknown identity** → show OUI vendor or MAC last-4, never a bare "unknown". Far more
  useful mid-hunt. (Recommended.)
- **Long-press to pin** a row above the sort. (Recommended, small.)
- **Age column**: show `last_seen` as a right-aligned age (`2s`, `now`) vs. rely on fade
  only. Lean: show it; it's cheap and answers "is this live?".

## 9. Validation

- Native: the `gz_radar.h` table tests stay green (model unchanged). Add a native test
  for the list's sort + filter predicate (pure, no LVGL), mirroring the `gz_nav` test.
- On-device (the owner's bench): home shows a sorted list; strong device sits top; an AirTag
  shows an amber accent and appears under `Alerts` even when weak; tapping a row opens
  hunt locked to it; 20+ devices scroll without the old dial clutter.

## 10. What this explicitly does not do

No timeline/strip-chart, no multi-trace, no ambient band — parked. No change to the
detection path, the wire protocol, or the hunt algorithm. Presenter swap plus severity
surfacing, over an unchanged table.
