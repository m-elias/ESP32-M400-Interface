#!/bin/sh
# usage: tools/preview/build.sh <sketch dir>   e.g. tools/preview/build.sh firmware/m400_interface
set -e
SKETCH=$(cd "$1" && pwd)
cd "$(dirname "$0")"; mkdir -p out shots
g++ -std=c++17 -Istub -I../../tests/host/stub -DBOARD_LILYGO_POE -I"$SKETCH" -I"$SKETCH/src/webui" -o out/dump dump.cpp && out/dump
echo "Pages written to $(pwd)/out"
