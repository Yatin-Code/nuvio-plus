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
for modo in off on; do
  work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-source-${modo}.XXXXXX")
  mkdir -p "$work/dados"
  trap 'rm -rf "$work"' EXIT
  flag=()
  [ "$modo" = on ] && flag=(-DNV_TPK_NUVIO_HOME)
  cflags=(-O1 -g -Isrc -DNV_SHOT_HOOKS "${sdlFlags[@]}" -Wno-deprecated-declarations -Wno-macro-redefined)
  sources=()
  for source in src/*.c src/dts/*.c; do
    [ "$source" != src/main.c ] && sources+=("$source")
  done
  # The flag is presentation-only. Other translation units (notably home.c)
  # reject it outside a TPK build, so only the test object and the two units
  # whose opt-in defaults/constants this check exercises carry it.
  for source in "${sources[@]}"; do
    [ "$source" = src/streams.c ] && continue
    [ "$source" = src/ajustes.c ] && continue
    cc "${cflags[@]}" -c "$source" -o "$work/$(basename "$source" .c).o"
  done
  # ajustes.c owns the factory text scale; compile it with the flag so the
  # opt-in 100% default is exercised here exactly as in the flagged TPK build.
  cc "${cflags[@]}" "${flag[@]}" -c src/ajustes.c -o "$work/ajustes.o"
  # The test itself carries streams.c (and the flag), so it reads the exact
  # constants it exercises without an extra hook layer.
  cc "${cflags[@]}" "${flag[@]}" -c tests/source_nuvio.c -o "$work/source_nuvio.o"
  cc -o "$work/test" \
    $(find "$work" -maxdepth 1 -name '*.o' -print) -lm -lz "${glFlags[@]}" "${sdlFlags[@]}"
  echo "== source_nuvio flag=$modo"
  NUVIO_DADOS="$work/dados" "$work/test"
  rm -rf "$work"
  trap - EXIT
done
