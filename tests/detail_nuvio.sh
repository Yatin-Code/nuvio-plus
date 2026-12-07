#!/bin/bash
# Focused opt-in Nuvio movie detail check (tests/detail_nuvio.c).
#   bash tests/detail_nuvio.sh
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-detail-nuvio.XXXXXX")
trap 'rm -rf "$work"' EXIT
if [ "$(uname -s)" = Linux ]; then
  read -r -a sdlFlags <<< "$(pkg-config --cflags --libs sdl2 SDL2_image SDL2_ttf)"
  glFlags=(-lGL)
else
  sdlFlags=(-I/opt/homebrew/include -I/opt/homebrew/include/SDL2 -L/opt/homebrew/lib -lSDL2 -lSDL2_image -lSDL2_ttf)
  glFlags=(-framework OpenGL)
fi
flags=(-O1 -g -Isrc "${sdlFlags[@]}" -Wno-deprecated-declarations -Wno-macro-redefined -DNV_LINUX_DESKTOP)
# Same offline descoberta stub the existing detail_layout test uses.
cc "${flags[@]}" -Drede_baixar=buscar_fixture -c src/descoberta.c -o "$work/descoberta.o"
objects=("$work/descoberta.o")
for source in src/*.c src/dts/*.c; do
  case "$source" in src/main.c|src/detail.c|src/descoberta.c|src/pessoa.c) continue;; esac
  object="$work/$(basename "$source" .c).o"
  extra=()
  # 03.6: expose the existing related-titles fixture hook so the More Like
  # This section can be checked with and without data.
  [ "$source" = src/extras.c ] && extra=(-DNV_SHOT_HOOKS)
  cc "${flags[@]}" "${extra[@]}" -c "$source" -o "$object"
  objects+=("$object")
done
for modo in off on; do
  opt=()
  [ "$modo" = on ] && opt=(-DNV_TPK_NUVIO_HOME)
  cc "${flags[@]}" "${opt[@]}" -c src/pessoa.c -o "$work/pessoa-$modo.o"
  cc "${flags[@]}" "${opt[@]}" -c tests/detail_nuvio.c -o "$work/test-$modo.o"
  cc "${objects[@]}" "$work/pessoa-$modo.o" "$work/test-$modo.o" -o "$work/test-$modo" -lm -lz "${glFlags[@]}" "${sdlFlags[@]}"
  echo "== detail_nuvio flag=$modo"
  "$work/test-$modo"
done
