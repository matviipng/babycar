#!/usr/bin/env bash
# Build (and flash over USB if a port is given). Run from the project root.
#   bash tools/build.sh car  [PORT]   main ESP32 (with display)      -> build/bin/car.bin
#   bash tools/build.sh disp [PORT]   CYD display                    -> build/bin/display.bin
#   bash tools/build.sh solo [PORT]   main ESP32 without a display   -> build/bin/car-solo.bin
#                                     (set your own passwords first, see firmware/BabyCar/BabyCar.ino)
set -eo pipefail
A="${ARDUINO_CLI:-arduino-cli}"
CAR_FQBN="esp32-bluepad32:esp32:esp32:PartitionScheme=min_spiffs"
DISP_FQBN="esp32:esp32:esp32:PartitionScheme=min_spiffs"
PY="${PYTHON:-python3}"; "$PY" -c "" >/dev/null 2>&1 || PY=python     # on Windows python3 may be a Store stub
# не оставлять в прошивке пути с именем пользователя
MAP=""
for d in "$HOME" "$(command -v cygpath >/dev/null && cygpath -w "$HOME" || true)"; do
  if [ -n "$d" ]; then MAP="$MAP -fmacro-prefix-map=$d=."; fi
done
mkdir -p build/bin
build() {   # папка скетча, плата, флаги, имя, порт
  "$PY" -X utf8 tools/embed.py web/index.html "$1/web_page.h"
  rm -rf "build/$4"
  "$A" compile --fqbn "$2" --build-property "compiler.cpp.extra_flags=$3$MAP" --build-property "compiler.c.extra_flags=$MAP" \
      --build-path "build/cache-$4" --output-dir "build/$4" "$1"
  cp "build/$4/$(basename "$1").ino.bin" "build/bin/$4.bin"; echo "-> build/bin/$4.bin"
  if [ -n "$5" ]; then "$A" upload -p "$5" --fqbn "$2" --input-dir "build/$4" "$1"; fi
}
case "$1" in
  car)  build firmware/BabyCar "$CAR_FQBN" "-DDISPLAY_LINK -DPUBLIC_BUILD" car "$2" ;;
  disp) build firmware/BabyCarDisplay "$DISP_FQBN" "-DPUBLIC_BUILD" display "$2" ;;
  solo) build firmware/BabyCar "$CAR_FQBN" "" car-solo "$2" ;;
  *) echo "usage: bash tools/build.sh car|disp|solo [PORT]" ;;
esac
