# GODZILLA screen-gallery render harness

Regenerates the README's GODZILLA gallery (`docs/screens/godzilla/*.png`) from
the node's **own LVGL 9.2.2 UI code**, on a PC, with sample data — not device
photos. It links the real screen modules (`gz_ui_chrome` / `_list` / `_hunt` /
`_lab` / `_watch` / `_status`) against a host build of LVGL, feeds synthetic
detections, and dumps one PNG per screen × board:

| | Signals | Hunt | Lab | Watch | Status |
|---|---|---|---|---|---|
| 185b (360×360 round) | ✓ | ✓ | ✓ | ✓ | ✓ |
| amoled206 (410×502) | ✓ | ✓ | ✓ | ✓ | ✓ |
| es3c28p (240×320) | ✓ | ✓ | ✓ | — (no RTC) | ✓ |

## Run

    tools/render_godzilla/build.sh

Needs `g++`, `gcc`, `python3` + Pillow. LVGL 9.2.2 is located automatically from
`.pio/libdeps/*/lvgl` (present after a `pio run`); otherwise set `LVGL_DIR=...`,
or the script shallow-clones `lvgl` v9.2.2 into `.build/`. Output overwrites the
PNGs in `docs/screens/godzilla/`.

## Files

- `render.cpp` — host `main`: a software LVGL display at each board's real
  resolution, builds every screen the way `gz_ui.cpp`'s UI task does (chrome
  insets, `GZ_UI_RADAR_LEGACY 0` so Signals is home), dumps a PPM per screen.
- `stubs.cpp` — sample-data backing for the device stores (radar / BLE-lab /
  clock) that the screens read. **Synthetic only — no real MACs, SSIDs or
  locations.** Edit the sample set here.
- `shim/Arduino.h`, `shim/Wire.h` — tiny host shims so the watch TU (which pulls
  `Arduino.h` + the RTC I²C path) compiles. Never executed; the watch time comes
  from the clock stub.

## Notes

- Faithful by construction: the layout is the real screen code. Only the data is
  synthetic and the Status runtime values are sample text (the live hardware
  refresh stays in `gz_ui.cpp`).
- Not built in CI and not part of the firmware; a developer tool only.
