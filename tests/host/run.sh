#!/bin/sh
# Runs the mixer-link and musician-account tests on this computer (no ESP32 needed): the real
# mixer.cpp, sim.cpp and users.cpp against small stand-ins for the Arduino APIs.
# usage: tests/host/run.sh       (needs g++ and the ESP32 Arduino core installed)
set -e
cd "$(dirname "$0")"
CORE=$(ls -d ${ARDUINO_CORE:-$HOME/.arduino15/packages/esp32/hardware/esp32/*/cores/esp32} | tail -1)
SKETCH=../../firmware/m400_interface
mkdir -p out
# The core's String class, copied so its includes find the stand-ins
cp "$CORE/WString.h" "$CORE/WString.cpp" "$CORE/stdlib_noniso.h" "$CORE/stdlib_noniso.c" out/
gcc -c -O1 -Istub -o out/noniso.o out/stdlib_noniso.c
g++ -std=c++17 -O1 -g -Wall -Wno-unused-function -DBOARD_LILYGO_POE -Iout -Istub -I"$SKETCH" -I"$SKETCH/src/webui" \
  -o out/test test.cpp out/WString.cpp stub/itoa.cpp "$SKETCH/mixer.cpp" "$SKETCH/sim.cpp" "$SKETCH/users.cpp" stub/auth_stub.cpp out/noniso.o
out/test
# The volume knob's level steps
g++ -std=c++17 -O1 -Wall -I../../firmware/volume_knob -o out/knob_steps knob_steps_test.cpp
out/knob_steps
# Both sketches hold esp-webui-core as a submodule (src/webui): keep them on the same version
a=$(git -C ../../firmware/m400_interface/src/webui rev-parse HEAD 2>/dev/null || echo none)
b=$(git -C ../../firmware/volume_knob/src/webui rev-parse HEAD 2>/dev/null || echo none)
[ "$a" = "$b" ] && [ "$a" != none ] ||
  { echo "FAIL the two src/webui submodules are on different esp-webui-core versions ($a / $b)"; exit 1; }
echo "both sketches use esp-webui-core $a"
