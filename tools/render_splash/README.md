# Boot-splash preview harness

Host preview of the Poseidon ADV boot splash ("Sonar sweep", style 5B — the owner's
pick 2026-12-04, art by BRAND). Renders `src/splash_art.h`'s 48 frames to PNG +
a ×3 GIF so the animation can be checked against BRAND's reference art
(`Brand-Studio assets/poseidon/splash/`) without flashing a board.

## Run

    tools/render_splash/build.sh            # -> out/preview.gif, out/preview.png, out/fNN.ppm

Needs `g++` and `python3` + Pillow. Optional args: `build.sh [out-dir] [version]`.

## How it stays faithful

`src/splash_art.h` holds the whole drawing — palette, BRAND's 5×7 cell font, the
trident, geometry/motion — as `splash_draw_frame()`, templated on a tiny GFX
surface. The firmware (`src/splash.cpp`) draws it into an `M5Canvas`; this tool
draws the **same** code into a software RGB565 canvas (`render_splash.cpp`). One
source of truth, so the preview is what the device renders.

Device deviations from BRAND's generator (by design, per the letter):
- The four contacts are at **fixed decorative positions** (BRAND's art derives
  them from bench data; the splash must not imply live readings), with no
  node/pod names.
- The segmented strip is a cosmetic time fill (boot finishes before the splash).
