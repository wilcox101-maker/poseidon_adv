# GODZILLA node UI — navigation redesign (design)

**For:** PUIE. **From:** Claudius (overseer), at the owner's request, 2026-12-04. This supersedes an
earlier quick UX note that was shared with the owner directly and never committed to the repo — this
design doc is the single authoritative source.
**Status:** design for approval, then a build plan. Grounded in `godzilla_node/main/gz_ui.cpp`
(screen ring + event handler), `gz_ui_radar.cpp`, `gz_touch*.h`, `gz_board_*.h`, `gz_rotate.h`.

## Intent / why
GODZILLA is a tool you glance at in the field. Today it's a flat LVGL swipe-ring
(`go_to((s_cur+step) % GZ_SCR_COUNT)`), left/right only, with no indication of where you are or how
to get back. The owner's bench verdict: clunky, blind-swiping, "where am I in the interface?" The redesign
makes navigation **deliberate and self-locating** without adding hardware.

## Goals
- You always know **which screen you're on** and how many exist.
- You can reach **any screen in one deliberate action**, not N blind swipes.
- Discrete, visible controls (**arrows / buttons**), not gesture-only.
- One UI tree that works on all three boards.

## Non-goals
- No new hardware input. No change to the radios, classifiers, detection protocol, or the RF rules.
- Not a visual restyle of each screen's content (legibility tweaks are a follow-on).

## Anti-goals (would make this a failure even if it "works")
- A nav chrome that eats so much of a 240×320 screen that the radar loses its glanceable area.
- Per-board divergence where the nav behaves differently on each board.
- Anything that depends on the IMU (the ES3C28P has none) or on BOOT/PWR as runtime buttons.

## Constraints (the hardware reality)
- **No usable physical nav buttons.** All boards expose only BOOT (GPIO0, a strapping pin — unsafe as
  a runtime button); AMOLED-206 adds a PWR key. So all nav controls are **on-screen touch targets**.
- **IMU is not universal.** QMI8658 on 1.85B + AMOLED only; **ES3C28P has none** (`GZ_BOARD_HAS_IMU 0`).
  IMU tilt can only ever be a *bonus accelerator*, never the primary path.
- **Three sizes/shapes:** 1.85B 360×360 round, AMOLED-206 410×502, ES3C28P 240×320 portrait. Chrome
  must lay out on the smallest (240×320) and inside the round board's safe area (`gz_safearea.h`).
- **One LVGL task on core 1** (gz_ui.cpp) is the only LVGL caller — keep it that way.
- **No slide animation** (QSPI full-screen moves are slow; current code loads screens flat).
- **Memory tight** (ESP32-S3, 512 KB SRAM shared). Chrome should be a small shared widget set, not a
  per-screen rebuild.

## Approaches considered
- **A — Evolve the ring: persistent chrome + edge arrows.** Lowest risk; keeps a linear ring under a
  dot-strip + arrows. Doesn't fully kill "hunt for a screen."
- **B — Hub-and-spoke launcher.** Radar is home; a tap opens a screen grid; Back returns home. Most
  intuitive for orientation; biggest rework; grid must lay out on 240×320 and round.
- **C — Command bar + drawer.** Full-bleed screens + a persistent status bar that opens a jump drawer.
  Keeps the radar immersive; middle complexity.
- **Chosen: a blend of A's always-on chrome and B's hub** (the owner's call, 2026-12-04). The persistent
  chrome gives constant orientation; the hub kills blind-swiping; edge arrows keep quick stepping.
  C's drawer is folded in as "tap the top bar = open the hub," so there's one jump affordance, not two.

## The design

### 1. Persistent chrome (always on `lv_layer_top()`)
Built once, survives `lv_screen_load`, never rebuilt per screen. Two thin strips:
- **Top bar:** current screen name · a **dot/segment per screen** with the current one lit (position +
  count at a glance) · **⚠ alert count** · **peer count**. Tapping the top bar opens the **hub** (below).
- **Bottom edge:** **◀ / ▶ step arrows** (tap = previous/next screen, the ring kept as a convenience)
  and a **⌂ home** button (jump straight to radar).

Sizing: strips are height-capped (e.g. ~18–22 px on 240×320) so the radar keeps its area; on the round
board they sit inside the safe-area inset; on AMOLED they can be taller.

### 2. Hub (radar-home launcher)
- **Radar stays the home screen** (`GZ_UI_HOME = GZ_SCR_RADAR`).
- Tapping the top bar (or a dedicated hub button) overlays a **launcher**: one tile per screen
  (radar, hunt, lab, status, + watch on RTC boards), each with an icon + label + live badge (e.g.
  alert count on radar's tile). Tap a tile → `go_to` it directly. Tap-outside / back / home dismisses.
- The launcher is an overlay on the top layer, not a screen in the ring, so it's reachable from
  anywhere and never itself gets "lost."

### 3. Gestures (kept, demoted to convenience)
- Swipe **L/R** still steps the ring (existing `LV_EVENT_GESTURE` handler).
- **Swipe-down = home** (new `LV_DIR_BOTTOM` branch → `go_to(GZ_UI_HOME)`).
- Long-press keeps its per-screen context action (radar card → hunt, hunt → stop, watch → set).
- **First-run help card** naming the gesture set (dismiss-and-don't-show-again), since gestures are
  otherwise invisible — the discoverability gap the touch targets now cover anyway.

### 4. Touch feedback (fold in UX-spec P2)
- `LV_STATE_PRESSED` style on every interactive object (tiles, arrows, home, top bar, radar cards) so
  a press visibly registers before release.
- A brief edge-chevron flash on a recognised swipe, so gesture input is confirmed without waiting for
  the (un-animated) screen swap.

### 5. IMU as a bonus layer (1.85B / AMOLED only)
Where `GZ_BOARD_HAS_IMU`, a deliberate **sideways tilt-and-hold** may step the ring (reusing the
`gz_rotate.h` hysteretic quarter-turn sensing). Never the only way to move; disabled cleanly on
ES3C28P. Ship this last, behind a build flag, after the touch chrome is proven.

## Cross-board
- Chrome laid out from the active board's `GZ_LCD_*` dims + `gz_safearea.h` insets; same widget tree,
  board-driven geometry. Verify on 240×320 (ES3C28P) and 360×360 round (1.85B) first — the two hardest.

## What's left to the builder (PUIE)
- Exact chrome dimensions/typography per board; the hub tile grid layout per board shape.
- Whether the hub is a modal overlay or a dedicated top-layer object (recommend top-layer object so it
  composites over any screen without a screen load).
- Icon set for the tiles (reuse radar/hunt/watch glyphs already in the tree where they exist).
- Host tests (`test/test_godzilla_*`) for the pure nav-state logic: ring transitions, hub
  selection, home jump, dot-strip index — pinned off-device like the existing nav tests.
- Keep it all on the one LVGL task; no Arduino-loop LVGL calls.

## Rollout
P1 persistent chrome + hub + swipe-down-home (self-contained in gz_ui.cpp + a shared chrome widget);
bench it. P2 touch feedback. P3 IMU bonus. Legibility (bigger primary type, from the old UX spec) folds
into whichever pass touches each screen.
