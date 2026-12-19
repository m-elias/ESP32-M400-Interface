#!/usr/bin/env bash
# ESP32-M400-Interface build helper
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Usage: scripts/build.sh <sketch-dir> <board> [version]
#   board: lilygo-poe | wt32-eth01 | elecrow-rotary-2in1
# Output: build/<sketch>-<board>-<version>-ota.bin  (app only: Firmware page / over the network; keeps settings)
#         build/<sketch>-<board>-<version>-usb.bin  (complete flash image at 0x0: USB/serial flashing; resets everything)
#           The USB image is the "merged" file: bootloader + partition table + app in one.
# Extra compiler defines can be passed in EXTRA_FLAGS, e.g.
#   EXTRA_FLAGS="-DOTA_TEST_CRASH" scripts/build.sh firmware/m400_interface lilygo-poe v0.1.0-crashtest
set -euo pipefail

SKETCH_DIR="${1:?sketch dir}"
BOARD="${2:?board: lilygo-poe | wt32-eth01 | elecrow-rotary-2in1}"
VERSION="${3:-$(git -C "$(dirname "$0")/.." describe --tags --always --dirty 2>/dev/null || echo dev)}"
case "$VERSION" in [0-9]*) VERSION="v$VERSION" ;; esac   # versions read v0.3.27 everywhere

# The soundboard boards are a classic ESP32 with 4 MB flash. min_spiffs gives two 1.9 MB
# app slots for updates over the network (the default only has 1.25 MB each).
FQBN="esp32:esp32:esp32:PartitionScheme=min_spiffs"
case "$BOARD" in
  lilygo-poe) BOARD_FLAG="-DBOARD_LILYGO_POE" ;;   # LilyGO T-Internet-POE (LAN8720, clock out on GPIO17)
  wt32-eth01) BOARD_FLAG="-DBOARD_WT32_ETH01" ;;   # Wireless-Tag WT32-ETH01 (LAN8720, clock in on GPIO0)
  # Elecrow CrowPanel 2.1" rotary display (volume knob): ESP32-S3R8, 16 MB flash, 8 MB octal PSRAM.
  # Two 3 MB app slots for updates over the network.
  elecrow-rotary-2in1)
    BOARD_FLAG="-DBOARD_ELECROW_ROTARY_2IN1"
    FQBN="esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB" ;;
  *) echo "unknown board '$BOARD'" >&2; exit 1 ;;
esac

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
NAME="$(basename "$SKETCH_DIR")"
TMP="$ROOT/build/tmp-$NAME-$BOARD"
mkdir -p "$ROOT/build" "$TMP"

arduino-cli compile \
  --fqbn "$FQBN" \
  --build-property "compiler.cpp.extra_flags=-DFW_VERSION=\"$VERSION\" $BOARD_FLAG ${EXTRA_FLAGS:-}" \
  --output-dir "$TMP" \
  "$SKETCH_DIR"

cp "$TMP/$NAME.ino.bin"        "$ROOT/build/$NAME-$BOARD-$VERSION-ota.bin"
cp "$TMP/$NAME.ino.merged.bin" "$ROOT/build/$NAME-$BOARD-$VERSION-usb.bin"
# Keep the symbols of every build: a crash report's addresses can only be read with them.
mkdir -p "$ROOT/build/elf" && cp "$TMP/$NAME.ino.elf" "$ROOT/build/elf/$NAME-$BOARD-$VERSION.elf"
echo "Built: build/$NAME-$BOARD-$VERSION-ota.bin (+ -usb.bin)"
