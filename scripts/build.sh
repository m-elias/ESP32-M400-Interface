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

# The sketch's own pages, gzipped from the text this build makes (version and board
# included): about a fifth of the bytes, so a page load holds far less memory. The list
# is the sketch's gz_pages.txt; pages_gz.h isn't kept in git, and without it (or if a
# copy doesn't match its page) the plain page goes out.
if [ -f "$SKETCH_DIR/gz_pages.txt" ]; then
  PAGES="$TMP/pages"; mkdir -p "$PAGES/out"
  {
    echo '#include <cstdio>'
    grep -v '^#' "$SKETCH_DIR/gz_pages.txt" | awk 'NF==2 {print $1}' | sort -u | sed 's/.*/#include "&"/'
    echo 'static void put(const char *n, const char *s) { char p[96]; snprintf(p, sizeof p, "out/%s", n); FILE *f = fopen(p, "w"); fputs(s, f); fclose(f); }'
    echo 'int main() {'
    grep -v '^#' "$SKETCH_DIR/gz_pages.txt" | awk 'NF==2 {printf "  put(\"%s\", %s);\n", $2, $2}'
    echo '}'
  } > "$PAGES/dump.cpp"
  g++ -std=c++17 -I"$ROOT/tools/preview/stub" -I"$ROOT/tests/host/stub" -I"$SKETCH_DIR" -I"$SKETCH_DIR/src/webui" \
    -DFW_VERSION="\"$VERSION\"" $BOARD_FLAG ${EXTRA_FLAGS:-} -o "$PAGES/dump" "$PAGES/dump.cpp"
  (cd "$PAGES" && ./dump)
  ARGS=""
  for n in $(grep -v '^#' "$SKETCH_DIR/gz_pages.txt" | awk 'NF==2 {print $2}'); do ARGS="$ARGS $n=$PAGES/out/$n"; done
  python3 "$SKETCH_DIR/src/webui/tools/gzip_assets.py" --include "src/webui/webui.h" --out "$SKETCH_DIR/pages_gz.h" $ARGS
fi

# --wrap=esp_wifi_init: lets the shared library cap Wi-Fi's buffers on boards without PSRAM (WEBUI_WIFI_BUFS).
arduino-cli compile \
  --fqbn "$FQBN" \
  --build-property "compiler.cpp.extra_flags=-DFW_VERSION=\"$VERSION\" -DWEBUI_WRAP_WIFI_INIT $BOARD_FLAG ${EXTRA_FLAGS:-}" \
  --build-property "compiler.c.elf.extra_flags=-Wl,--wrap=esp_wifi_init" \
  --output-dir "$TMP" \
  "$SKETCH_DIR"

cp "$TMP/$NAME.ino.bin"        "$ROOT/build/$NAME-$BOARD-$VERSION-ota.bin"
cp "$TMP/$NAME.ino.merged.bin" "$ROOT/build/$NAME-$BOARD-$VERSION-usb.bin"
# Keep the symbols of every build: a crash report's addresses can only be read with them.
mkdir -p "$ROOT/build/elf" && cp "$TMP/$NAME.ino.elf" "$ROOT/build/elf/$NAME-$BOARD-$VERSION.elf"
echo "Built: build/$NAME-$BOARD-$VERSION-ota.bin (+ -usb.bin)"
