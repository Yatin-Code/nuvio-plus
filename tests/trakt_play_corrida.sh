#!/bin/bash
# play[]/nPlay do Trakt: trakt_playback_remover x trakt_continuar em fios
# diferentes, sob ThreadSanitizer. Relato de corrida = falha.
#   bash tests/trakt_play_corrida.sh
set -euo pipefail
cd "$(dirname "$0")/.."
export TMPDIR="${TMPDIR:-/tmp}"
dir=$(mktemp -d "$TMPDIR/nuvio-traktplay.XXXXXX")
trap 'rm -rf "$dir"' EXIT
if [ "$(uname -s)" = Linux ]; then
  sdlInc=$(pkg-config --cflags sdl2 2>/dev/null || true)
  ldflag=""
  # In this host, PIE plus ASLR prevents the GCC TSan runtime from starting.
  # A non-PIE test binary runs the same instrumented race check correctly.
  tsanFlags=(-fno-pie -no-pie)
else
  sdlInc="-I/opt/homebrew/include -I/opt/homebrew/include/SDL2"
  ldflag="-Wl,-dead_strip"
  tsanFlags=()
fi
cc ${ldflag:+"$ldflag"} "${tsanFlags[@]+"${tsanFlags[@]}"}" src/trakt.c src/traktscrobble.c src/metaep.c src/jsw.c \
  tests/stub_fichameta.c tests/stub_traktlinks.c src/js.c src/metaprov.c tests/trakt_play_corrida.c \
  -Isrc -Itests $sdlInc \
  -o "$dir/teste" -O1 -g -fsanitize=thread -Wall -Wextra -lpthread -lm
rc=0
TSAN_OPTIONS="halt_on_error=1 exitcode=66" "$dir/teste" >"$dir/saida" 2>"$dir/erro" || rc=$?
if [ "$rc" != 0 ] || grep -q "ThreadSanitizer" "$dir/erro"; then
  grep -A14 "WARNING: ThreadSanitizer" "$dir/erro" | head -30 || true
  echo "FALHOU: corrida em play[]/nPlay (rc=$rc)"
  exit 1
fi
tail -1 "$dir/saida"
