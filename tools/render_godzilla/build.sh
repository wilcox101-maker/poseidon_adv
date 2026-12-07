#!/usr/bin/env bash
#
# Regenerate the GODZILLA screen gallery (docs/screens/godzilla/*.png) from the
# node's own LVGL 9.2.2 UI code — host build, sample data only. See README.md.
#
# Needs: g++, gcc, python3 + Pillow. LVGL 9.2.2 is found from .pio/libdeps/*/lvgl
# (after a `pio run`), else $LVGL_DIR, else it is shallow-cloned into .build/.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
M="$ROOT/godzilla_node/main"
B="${BUILD_DIR:-$HERE/.build}"; mkdir -p "$B/out"
OUT="$ROOT/docs/screens/godzilla"
CONF="-I$M -DLV_CONF_INCLUDE_SIMPLE"   # lv_conf.h lives in godzilla_node/main

LVGL="${LVGL_DIR:-}"
[ -z "$LVGL" ] && LVGL="$(find "$ROOT/.pio/libdeps" -maxdepth 2 -type d -name lvgl 2>/dev/null | head -1 || true)"
if [ -z "$LVGL" ] || [ ! -f "$LVGL/lvgl.h" ]; then
  LVGL="$B/lvgl"; [ -d "$LVGL" ] || git clone --depth 1 --branch v9.2.2 https://github.com/lvgl/lvgl "$LVGL"
fi
echo "LVGL: $LVGL"

# 1) liblvgl.a (cached across runs)
if [ ! -f "$B/liblvgl.a" ]; then
  mkdir -p "$B/obj"
  find "$LVGL/src" -name '*.c' ! -path '*/drivers/*' > "$B/srcs.txt"
  [ -f "$LVGL/lv_init.c" ] && echo "$LVGL/lv_init.c" >> "$B/srcs.txt"
  while read -r f; do
    o="$B/obj/$(echo "$f" | sed 's#[/.]#_#g').o"
    [ -f "$o" ] || gcc -c -O0 -w -I"$LVGL" $CONF -o "$o" "$f"
  done < "$B/srcs.txt"
  ar rcs "$B/liblvgl.a" "$B"/obj/*.o
fi

build_board() {   # $1 board-define  $2 name  $3 has_rtc
  local DEF="$1" NAME="$2" RTC="$3" OD="$B/o_$2"; mkdir -p "$OD"
  local C="-O0 -w -std=gnu++17 -I$LVGL -I$M $CONF $DEF"
  local OBJS=""
  for f in gz_ui_chrome gz_ui_list gz_ui_hunt gz_ui_lab gz_ui_status gz_ui_help gz_ui_history; do
    g++ $C -c "$M/$f.cpp" -o "$OD/$f.o"; OBJS="$OBJS $OD/$f.o"
  done
  g++ $C -DBOARD_NAME="\"$NAME\"" -c "$HERE/render.cpp" -o "$OD/render.o"
  g++ $C -c "$HERE/stubs.cpp" -o "$OD/stubs.o"
  g++ $C -I"$HERE/shim" -c "$M/gz_ui_alert.cpp" -o "$OD/gz_ui_alert.o"
  g++ $C -c "$M/ui/faces/gz_face_customiser.cpp" -o "$OD/gz_face_customiser.o"
  OBJS="$OBJS $OD/render.o $OD/stubs.o $OD/gz_ui_alert.o $OD/gz_face_customiser.o"
  if [ "$RTC" = 1 ]; then
    g++ $C -DARDUINO=200 -I"$HERE/shim" -c "$M/gz_ui_watch.cpp" -o "$OD/gz_ui_watch.o"
    OBJS="$OBJS $OD/gz_ui_watch.o"
  fi
  g++ $OBJS "$B/liblvgl.a" -lm -o "$B/render_$NAME"
  "$B/render_$NAME" "$B/out"
}

build_board ""                     185b      1
build_board "-DGZ_BOARD_AMOLED206" amoled206 1
build_board "-DGZ_BOARD_ES3C28P"   es3c28p   0

python3 - "$B/out" "$OUT" <<'PY'
import sys, glob, os
from PIL import Image
src, dst = sys.argv[1], sys.argv[2]
for p in sorted(glob.glob(os.path.join(src, '*.ppm'))):
    name = os.path.basename(p)[:-4] + '.png'
    Image.open(p).save(os.path.join(dst, name))
    print('wrote', name)
PY
echo "gallery -> $OUT"
