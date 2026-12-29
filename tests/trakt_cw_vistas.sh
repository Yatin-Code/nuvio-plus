#!/bin/bash
# Issue traktcw: "a seguir" de series so do Trakt + selo de serie vista no arranque.
#   bash tests/trakt_cw_vistas.sh
set -euo pipefail
cd "$(dirname "$0")/.."
dir=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-traktcw.XXXXXX")
trap 'rm -rf "$dir"' EXIT
if [ "$(uname -s)" = Linux ]; then
  sdlInc=$(pkg-config --cflags sdl2 2>/dev/null || true)
  ldflag=""
else
  sdlInc="-I/opt/homebrew/include -I/opt/homebrew/include/SDL2"
  ldflag="-Wl,-dead_strip"
fi
cc ${ldflag:+"$ldflag"} src/trakt.c src/traktscrobble.c src/metaep.c src/jsw.c \
  tests/stub_fichameta.c tests/stub_traktlinks.c src/js.c src/metaprov.c tests/trakt_cw_vistas.c \
  -Isrc -Itests $sdlInc \
  -o "$dir/teste" -O1 -g -Wall -Wextra -lpthread -lm
for mode in current missing stale; do
  TRAKT_META="$mode" "$dir/teste" | grep -E 'trakt-cw-vistas|PASS'
done
