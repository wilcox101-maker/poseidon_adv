# GODZILLA "blocked text" — chrome-inset consistency (PUIE)

Status: bug brief for PUIE · Author: Claudius (overseer, for the owner) · 2026-12-04
From bench photos (es3c28p, 0.9.3 + P1): title/list text sits **under** the persistent
P1 chrome on some screens.

## Root cause

P1 added persistent chrome on `lv_layer_top()` (top bar + bottom nav) and exposed
`gz_ui_chrome_geom()` — the content rect *between* the strips, meant so "a screen can be
laid out between the insets" (`gz_ui_chrome.h`). But only the **radar** was reworked to use
it (`gz_ui_chrome_geom()` is called in exactly one screen path, `gz_ui.cpp:727`). The other
screens still lay out against the full panel:

- **BLE LAB** — title at `GZ_LAB_TITLE_Y (36) + GZ_UI_DY` (`gz_ui_lab.cpp:72`). `GZ_UI_DY`
  is a board-*centering* offset (`gz_geom.h`), chrome-unaware → the title lands under the
  top bar, and the list's last rows run under the bottom nav. **Confirmed in photo.**
- **STATUS** — builds its list `band` from a `box` (`gz_ui.cpp:~451`). Audit whether `box`
  is the chrome content rect or the full panel; if the latter, same overlap.
- **HUNT / WATCH** — audit the same way.

Self-test is **exempt**: it calls `gz_ui_chrome_set_visible(false)` and owns the full box.

## Fix

Every screen's top/bottom layout bound comes from `gz_ui_chrome_geom()` (the content rect),
not from `GZ_LCD_HEIGHT` / `GZ_UI_DY` / a fixed design-canvas Y. Concretely:

1. In each screen builder (lab, status, hunt, watch), take `gz_nav_chrome_t cg =
   gz_ui_chrome_geom();` and clamp the title's top and the list/body's bottom to
   `[cg.content_y, cg.content_y + cg.content_h]` (use the real field names from
   `gz_nav.h`).
2. Keep `GZ_UI_DY` only for *within-content* centring on the round boards — apply it inside
   the chrome content rect, not against the panel.
3. The three boards differ: the round 1.85B gives up the most height to the strips, so the
   clamp matters most there.

## Self-test BLE value (separate, minor)

In the bench photo the `BLE` value (`16.0/s`) appears to **ghost/overdraw** while `Wi-Fi`
(`0.0/s`) is clean. The self-test hides the chrome, so this is not an inset issue. Confirm
on-device whether it's a real overdraw (live value not clearing on update) or a camera /
LCD-refresh artifact. If real: ensure the value label clears before redraw (fixed-width
field, or `lv_label_set_text` on a dedicated label rather than a direct draw).

## Validate

Render-check **all three** boards (1.85B round, AMOLED-2.06, es3c28p): each screen's title
and its last list row clear of **both** the top bar and the bottom nav. Flash the es3c28p
for the owner to confirm against the photo.

## Scope

Presenter-layout only; no change to detection, the store, or the nav state machine. Pairs
with the list-view home redesign (`docs/godzilla-list-view-design.md`) — both are P1-chrome
integration follow-ups.
