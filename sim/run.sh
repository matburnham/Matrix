#!/bin/sh
# Build the Teensy sketch for this PC and show it in a browser: sh sim/run.sh
set -e
cd "$(dirname "$0")/.."
libs=Display/.pio/libdeps/teensy31
[ -d "$libs/LEDText" ] || { echo "Run 'cd Matrix && pio run' once first, to fetch the libraries"; exit 1; }
python3 -I tools/makefont.py
bin=sim/build/sign

# only compile if something that goes into it has changed
if [ ! -x $bin ] || [ -n "$(find Display/Display.ino Display/*.h sim/*.h sim/sim_main.cpp sim/run.sh \
    $libs/LEDMatrix $libs/LEDText -newer $bin -print -quit)" ]; then
  echo "Compiling..."
  mkdir -p sim/build
  g++ -std=gnu++17 -O2 -w -fpermissive -DGIT_VERSION='"sim"' \
    -Isim -IMatrix -I$libs/LEDMatrix -I$libs/LEDText \
    -include sim/Arduino.h -x c++ Display/Display.ino -x none \
    sim/sim_main.cpp $libs/LEDMatrix/LEDMatrix.cpp $libs/LEDText/LEDText.cpp -o $bin
fi
g++ -std=c++17 -O2 sim/picture.cpp -o sim/build/picture # the D1's picture converter
[ "$1" = "--build-only" ] || exec python3 -I sim/server.py $bin
