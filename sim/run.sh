#!/bin/sh
# Build the Teensy sketch for this PC and show it in a browser: sh sim/run.sh
set -e
cd "$(dirname "$0")/.."
libs=Matrix/.pio/libdeps/teensy31
[ -d "$libs/LEDText" ] || { echo "Run 'cd Matrix && pio run' once first, to fetch the libraries"; exit 1; }
python3 -I tools/makefont.py
mkdir -p sim/build
g++ -std=gnu++17 -O2 -w -fpermissive -DGIT_VERSION='"sim"' \
  -Isim -IMatrix -I$libs/LEDMatrix -I$libs/LEDText \
  -include sim/Arduino.h -x c++ Matrix/Matrix.ino -x none \
  sim/sim_main.cpp $libs/LEDMatrix/LEDMatrix.cpp $libs/LEDText/LEDText.cpp -o sim/build/sign
[ "$1" = "--build-only" ] || exec python3 -I sim/server.py sim/build/sign
