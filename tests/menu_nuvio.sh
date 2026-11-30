#!/bin/bash
# Headless stock-Nuvio sidebar check (tests/menu_nuvio.c), no GL window.
#   bash tests/menu_nuvio.sh
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-nuvio-test.XXXXXX")
trap 'rm -rf "$work"' EXIT
if [ "$(uname -s)" = Linux ]; then
  read -r -a sdlFlags <<< "$(pkg-config --cflags --libs sdl2 SDL2_image SDL2_ttf)"
  glFlags=(-lGL)
else
  sdlFlags=(-I/opt/homebrew/include -I/opt/homebrew/include/SDL2 -L/opt/homebrew/lib -lSDL2 -lSDL2_image -lSDL2_ttf)
  glFlags=(-framework OpenGL)
fi
flags=(-O1 -g -Isrc "${sdlFlags[@]}" -Wno-deprecated-declarations -Wno-macro-redefined)
objects=()
for source in src/*.c src/dts/*.c; do
  case "$source" in src/main.c|src/menu.c) continue;; esac
  object="$work/$(basename "$source" .c).o"
  cc "${flags[@]}" -c "$source" -o "$object"
  objects+=("$object")
done
cc "${flags[@]}" -DNV_TPK_NUVIO_HOME -c tests/menu_nuvio.c -o "$work/test.o"
cc "${objects[@]}" "$work/test.o" -o "$work/test" -lm -lz "${glFlags[@]}" "${sdlFlags[@]}"
"$work/test"
