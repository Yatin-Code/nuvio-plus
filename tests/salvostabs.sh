#!/bin/bash
# Isolated real-GL regression proof; optional output directory holds PNG sheets.
set -euo pipefail
cd "$(dirname "$0")/.."
tmp=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-salvostabs.XXXXXX")
trap 'rm -rf "$tmp"' EXIT
out="${1:-$tmp/pngs}"
mkdir -p "$out"
sources=()
for source in src/*.c src/dts/*.c; do
  case "$source" in src/main.c|src/salvospainel.c) continue;; esac
  sources+=("$source")
done
proof_source=()
if [ -n "${SALVOSTABS_BASELINE:-}" ]; then
  git show "$SALVOSTABS_BASELINE:src/salvospainel.c" > "$tmp/salvospainel.c"
  proof_source=(-DSALVOSTABS_SOURCE=\"$tmp/salvospainel.c\")
fi
if [ "$(uname -s)" = Linux ]; then
  read -r -a SDL_CFLAGS <<< "$(pkg-config --cflags sdl2 SDL2_image SDL2_ttf)"
  read -r -a SDL_LIBS <<< "$(pkg-config --libs sdl2 SDL2_image SDL2_ttf)"
  export SDL_VIDEODRIVER="${SDL_VIDEODRIVER:-offscreen}" LIBGL_ALWAYS_SOFTWARE="${LIBGL_ALWAYS_SOFTWARE:-1}"
  cc "${sources[@]}" tests/salvostabs.c "${proof_source[@]}" -Isrc -o "$tmp/test" \
    -DNV_LINUX_DESKTOP -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=0 -DNV_REC_URL='"http://127.0.0.1:8799"' -O1 -g "${SDL_CFLAGS[@]}" \
    "${SDL_LIBS[@]}" -lz -lGL \
    -Wno-deprecated-declarations -Wno-macro-redefined
else
  cc "${sources[@]}" tests/salvostabs.c "${proof_source[@]}" -Isrc -o "$tmp/test" \
    -DNV_REC_URL='"http://127.0.0.1:8799"' -O1 -g -I/opt/homebrew/include -I/opt/homebrew/include/SDL2 \
    -L/opt/homebrew/lib -lSDL2 -lSDL2_image -lSDL2_ttf -lz -framework OpenGL \
    -Wno-deprecated-declarations -Wno-macro-redefined
fi
mkdir -p "$tmp/data"
NUVIO_DADOS="$tmp/data" "$tmp/test" "$out"
