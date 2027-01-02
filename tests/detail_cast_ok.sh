#!/bin/bash
export TMPDIR="${TMPDIR:-/tmp}"
TMPDIR="${TMPDIR%/}"
# Elenco da ficha offline (detail_cast_ok.c): parser real, zero rede.
#   bash tests/detail_cast_ok.sh
set -eu
cd "$(dirname "$0")/.."
test_dir=$(mktemp -d "$TMPDIR/nuvio-detail-cast-ok.XXXXXX")
trap 'rm -rf "$test_dir"' EXIT
export NUVIO_DADOS="$test_dir/data"
mkdir -p "$NUVIO_DADOS"
sources=()
for source in src/*.c src/dts/*.c; do
  if [ "$source" != src/main.c ] && [ "$source" != src/detail.c ]; then sources+=("$source"); fi
done
flags=(-O1 -g -Isrc -Wno-deprecated-declarations -Wno-macro-redefined)
if [[ "$(uname -s)" == Darwin ]]; then
  link=(-I/opt/homebrew/include -I/opt/homebrew/include/SDL2 -L/opt/homebrew/lib
        -lSDL2 -lSDL2_image -lSDL2_ttf -lz -framework OpenGL)
else
  pkg-config --exists sdl2 SDL2_image SDL2_ttf
  read -r -a sdk_flags <<< "$(pkg-config --cflags sdl2 SDL2_image SDL2_ttf)"
  read -r -a sdk_libs <<< "$(pkg-config --libs sdl2 SDL2_image SDL2_ttf)"
  flags+=("${sdk_flags[@]}")
  link=("${sdk_libs[@]}" -lz -lGLESv2 -pthread -lm -ldl)
fi
cc "${flags[@]}" "${sources[@]}" tests/detail_cast_ok.c -o "$test_dir/test" "${link[@]}"
"$test_dir/test"
