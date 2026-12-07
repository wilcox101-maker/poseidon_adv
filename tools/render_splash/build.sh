#!/usr/bin/env bash
#
# Host preview of the Poseidon ADV boot splash: renders src/splash_art.h to PNG
# frames + a x3 GIF so the "Sonar sweep" can be checked against BRAND's
# reference art without flashing a board. Dev tool only — not built in CI.
#
#   tools/render_splash/build.sh [out-dir] [version]
#
# Needs g++ and python3 + Pillow.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
OUT="${1:-$HERE/out}"; mkdir -p "$OUT"
VER="${2:-$(grep -oE '[0-9]+\.[0-9]+\.[0-9]+' "$ROOT/src/version.h" | head -1)}"

g++ -std=gnu++17 -O2 -I"$ROOT/src" "$HERE/render_splash.cpp" -o "$HERE/render_splash"
"$HERE/render_splash" "$OUT" "$VER"

python3 - "$OUT" <<'PY'
import sys, os
from PIL import Image
out = sys.argv[1]
fr = [Image.open(os.path.join(out, 'f%02d.ppm' % i)) for i in range(48)]
big = [f.resize((720, 405), Image.NEAREST) for f in fr]
big[0].save(os.path.join(out, 'preview.gif'), save_all=True, append_images=big[1:], duration=50, loop=0)
fr[24].save(os.path.join(out, 'preview.png'))
print('wrote', os.path.join(out, 'preview.gif'), '+ preview.png')
PY
