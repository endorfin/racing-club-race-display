#!/usr/bin/env bash
# ./test.sh    checks the protocol and draws every screen into build/screens.png and the README picture; needs SDL2, no board
set -euo pipefail
cd "$(dirname "$0")"
lib=.arduino/libraries/LovyanGFX/src
[ -d "$lib" ] || { echo "run ./build.sh first, it fetches LovyanGFX"; exit 1; }
out=build/test
mkdir -p "$out/objects" "$out/screens"
flags="-DLGFX_SDL -I$lib $(sdl2-config --cflags) -O1 -w"
export lib out flags
compile() {
  object="$out/objects/$(echo "$1" | shasum | cut -c1-12).o"
  [ "$object" -nt "$1" ] && return
  case $1 in *.c) cc $flags -c "$1" -o "$object" ;; *) c++ -std=c++17 $flags -c "$1" -o "$object" ;; esac
}
export -f compile
find "$lib/lgfx/Fonts" "$lib/lgfx/utility" "$lib/lgfx/v1" \( -name '*.c' -o -name '*.cpp' \) -not -path '*/platforms/*' -print0 |
  xargs -0 -P 6 -I{} bash -c 'compile "$1"' _ {}
find "$lib/lgfx/v1/platforms/sdl" -name '*.cpp' -print0 | xargs -0 -P 6 -I{} bash -c 'compile "$1"' _ {}
c++ -std=c++17 $flags test/test.cpp firmware/race-display/src/race.cpp firmware/race-display/src/screens.cpp firmware/race-display/src/image.cpp \
  firmware/race-display/src/demo.cpp \
  "$out"/objects/*.o $(sdl2-config --libs) -o "$out/test"
rm -f "$out"/screens/*
"$out/test" "$out/screens"
uv run --no-project --quiet --with pillow tools/sheet.py "$out/screens" build/screens.png
uv run --no-project --quiet --with pillow tools/readme.py "$out/screens" docs/screens.png
