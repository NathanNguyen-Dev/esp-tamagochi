#!/bin/bash
# Build + flash cyd_tamagotchi to an ESP32-2432S028R (CYD) with arduino-cli.
#   ./tools/flash_cyd.sh            compile + upload (port auto-detected, or CYD_PORT=/dev/cu.xxx)
#   ./tools/flash_cyd.sh build      compile only
#   ./tools/flash_cyd.sh monitor    compile + upload + serial monitor (Ctrl+C to quit)
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
FQBN="esp32:esp32:esp32:PartitionScheme=huge_app,UploadSpeed=921600"

if ! command -v arduino-cli >/dev/null; then
  echo "arduino-cli not found. Install it with:  brew install arduino-cli   (see cyd_tamagotchi/README_CYD.md)"
  exit 1
fi

PORT="${CYD_PORT:-}"
if [ -z "$PORT" ] && [ "$1" != "build" ]; then
  PORT=$(ls /dev/cu.wchusbserial* /dev/cu.usbserial* /dev/cu.SLAB_USBtoUART* /dev/ttyUSB* 2>/dev/null | head -1 || true)
  if [ -z "$PORT" ]; then
    echo "No CYD serial port found. Plug the board in (data USB cable) and check: ls /dev/cu.*"
    echo "Or set it by hand:  CYD_PORT=/dev/cu.xxxx ./tools/flash_cyd.sh"
    exit 1
  fi
  echo "Using port $PORT"
fi

ARGS=(compile --fqbn "$FQBN" --libraries "$ROOT/libs" --build-path "$ROOT/build/cyd")
[ "$1" != "build" ] && ARGS+=(--upload -p "$PORT")
arduino-cli "${ARGS[@]}" "$ROOT/cyd_tamagotchi"

if [ "$1" = "monitor" ]; then
  arduino-cli monitor -p "$PORT" -c baudrate=115200
fi
