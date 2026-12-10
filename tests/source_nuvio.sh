#!/bin/bash
# Focused source-sheet check, with and without the opt-in Nuvio flag.
#   bash tests/source_nuvio.sh
set -eu
cd "$(dirname "$0")/.."
if [ "$(uname -s)" = Linux ]; then
  read -r -a sdlFlags <<< "$(pkg-config --cflags --libs sdl2 SDL2_image SDL2_ttf)"
  glFlags=(-lGL)
else
  sdlFlags=(-I/opt/homebrew/include -I/opt/homebrew/include/SDL2 -L/opt/homebrew/lib -lSDL2 -lSDL2_image -lSDL2_ttf)
  glFlags=(-framework OpenGL)
fi
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-source.XXXXXX")
trap 'rm -rf "$work"' EXIT
cflags=(-O1 -g -Isrc -DNV_SHOT_HOOKS "${sdlFlags[@]}" -Wno-deprecated-declarations -Wno-macro-redefined)
objects=()
for source in src/*.c src/dts/*.c; do
  case "$source" in src/main.c|src/streams.c|src/ajustes.c|src/addons.c|src/addonsui.c|src/experiencia.c|src/jellyfin.c|src/plrui.c|src/festa.c|src/registro.c|src/sync.c) continue;; esac
  object="$work/$(basename "$source" .c).o"
  cc "${cflags[@]}" -c "$source" -o "$object"
  objects+=("$object")
done
for modo in off on; do
  dir="$work/$modo"
  mkdir -p "$dir/dados"
  flag=()
  [ "$modo" = on ] && flag=(-DNV_TPK_NUVIO_HOME)
  modoObjects=()
  # These dependencies expose flag-specific settings, source status and the
  # 1.4.9-only route into the diagnostics console; compiling them in the mode
  # they are linked in is what keeps the flag=on link resolvable.
  for unit in ajustes addons addonsui experiencia festa jellyfin plrui registro sync; do
    cc "${cflags[@]}" "${flag[@]}" -c "src/$unit.c" -o "$dir/$unit.o"
    modoObjects+=("$dir/$unit.o")
  done
  # The test itself includes streams.c for direct access to the source sheet.
  cc "${cflags[@]}" "${flag[@]}" -c tests/source_nuvio.c -o "$dir/source_nuvio.o"
  cc -o "$dir/test" "${objects[@]}" "${modoObjects[@]}" "$dir/source_nuvio.o" \
    -lm -lz "${glFlags[@]}" "${sdlFlags[@]}"
  echo "== source_nuvio flag=$modo"
  NUVIO_DADOS="$dir/dados" "$dir/test"
done
