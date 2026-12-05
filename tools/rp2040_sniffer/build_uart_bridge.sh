#!/usr/bin/env bash
# Build Noltari/pico-uart-bridge (MIT) for the Waveshare RP2040-Zero with the
# Trident sniffer-harness pins, so one tap harness serves both the logic
# analyzer and the bridge. See docs/hardware/rp2040-zero-sniffer.md.
#
# Thin glue only: fetches the pinned upstream source and passes CMake pin
# overrides. Nothing upstream is modified or vendored here. It builds a .uf2;
# it never flashes anything (flashing is the owner's call).
#
# Needs: git, cmake, make, python3, arm-none-eabi-gcc + newlib.
# Usage: tools/rp2040_sniffer/build_uart_bridge.sh [workdir]   (default: build/rp2040_uart_bridge)
set -euo pipefail

REPO="https://github.com/Noltari/pico-uart-bridge.git"
TAG="v5.0"
SHA="4ac734f550b17938d2e8c4d1da2ac844eb7c81e9"   # pinned: tag v5.0

# Harness pins (RP2040 hardware-UART RX-capable pins on the LogicAnalyzer channel map).
# RX pins are the taps. TX pins are driven idle-high by the bridge: leave them UNCONNECTED.
UART0_TX=12; UART0_RX=13   # UART0 RX = GP13 = LogicAnalyzer CH14 (link direction B->A)
UART1_TX=8;  UART1_RX=9    # UART1 RX = GP9  = LogicAnalyzer CH10 (link direction A->B)

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
WORK="${1:-$ROOT/build/rp2040_uart_bridge}"
SRC="$WORK/pico-uart-bridge"
OUT="$WORK/out"

for t in git cmake make python3 arm-none-eabi-gcc; do
  command -v "$t" >/dev/null || { echo "missing tool: $t" >&2; exit 1; }
done

mkdir -p "$WORK"
if [ ! -d "$SRC/.git" ]; then
  git clone --quiet --branch "$TAG" --depth 1 "$REPO" "$SRC"
fi
got="$(git -C "$SRC" rev-parse HEAD)"
[ "$got" = "$SHA" ] || { echo "pin mismatch: $TAG is $got, expected $SHA" >&2; exit 1; }
git -C "$SRC" submodule update --init --recursive --depth 1 --quiet

# Pins go in as C defines. At v5.0 the README's -DBOARD_UART*_PIN CMake options and
# the CMakeLists' BRIDGE_UART*_PIN cache vars both miss board.h, which reads
# BOARD_UART*_PIN as a preprocessor symbol. CFLAGS (env) is merged with the Pico
# toolchain's own flags; -DCMAKE_C_FLAGS would replace them and drop -mcpu.
PIN_DEFS="-DBOARD_UART0_TX_PIN=$UART0_TX -DBOARD_UART0_RX_PIN=$UART0_RX"
PIN_DEFS="$PIN_DEFS -DBOARD_UART1_TX_PIN=$UART1_TX -DBOARD_UART1_RX_PIN=$UART1_RX"
CFLAGS="${CFLAGS:-} $PIN_DEFS" cmake -S "$SRC" -B "$OUT" \
  -DPICO_BOARD=waveshare_rp2040_zero >/dev/null
grep -q "BOARD_UART0_RX_PIN=$UART0_RX" "$OUT/CMakeFiles/uart_bridge.dir/flags.make" \
  || { echo "pin defines did not reach the uart_bridge compile flags" >&2; exit 1; }
make -C "$OUT" -j"$(nproc 2>/dev/null || echo 2)" >/dev/null

uf2="$(ls "$OUT"/*.uf2 | head -1)"
echo "built: $uf2"
command -v sha256sum >/dev/null && sha256sum "$uf2"
