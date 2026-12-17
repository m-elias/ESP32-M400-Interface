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
g++ -std=c++17 -O1 -g -Wall -Wno-unused-function -DBOARD_LILYGO_POE -Iout -Istub -I"$SKETCH" \
  -o out/test test.cpp out/WString.cpp stub/itoa.cpp "$SKETCH/mixer.cpp" "$SKETCH/sim.cpp" "$SKETCH/users.cpp" stub/auth_stub.cpp out/noniso.o
out/test
# The volume knob's level steps
g++ -std=c++17 -O1 -Wall -I../../firmware/volume_knob -o out/knob_steps knob_steps_test.cpp
out/knob_steps
# The knob uses copies of the soundboard's stylesheet and firmware-update code: keep them identical
for f in web_styles.h ota.h ota.cpp net.h net.cpp captive_dns.h captive_dns.cpp auth.h auth.cpp eth.h users.h; do
  cmp -s "../../firmware/m400_interface/$f" "../../firmware/volume_knob/$f" ||
    { echo "FAIL firmware/volume_knob/$f differs from firmware/m400_interface/$f (copy it over)"; exit 1; }
done
echo "knob's shared files match the soundboard's"
