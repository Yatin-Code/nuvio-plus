#!/bin/bash
# Offline parity tests for Nuvio Plus 1.8.2 AG-5 slice (plugins + updater).
#   bash tests/plug182_parity.sh
#   SANITIZE=1 bash tests/plug182_parity.sh
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-plug182.XXXXXX")
trap 'rm -rf "$work"' EXIT

flags=(-std=gnu11 -O1 -g -Isrc -pthread -ffunction-sections -fdata-sections -Wl,--gc-sections)
if [ "${SANITIZE:-0}" = "1" ]; then
  flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer)
fi
if command -v pkg-config >/dev/null 2>&1; then
  SDL_CFLAGS=$(pkg-config --cflags sdl2)
  SDL_LIBS=$(pkg-config --libs sdl2)
else
  SDL_CFLAGS=""
  SDL_LIBS="-lSDL2"
fi

echo "--- plug182_parity: plugins (SANITIZE=${SANITIZE:-0}) ---"
gcc "${flags[@]}" -DTEST_PLUGINS tests/plug182_parity.c src/js.c -o "$work/plug"
"$work/plug"

echo "--- plug182_parity: atualizacao (SANITIZE=${SANITIZE:-0}) ---"
# shellcheck disable=SC2086
gcc "${flags[@]}" $SDL_CFLAGS -DTEST_ATUALIZACAO tests/plug182_parity.c src/js.c -o "$work/upd" $SDL_LIBS -lm
"$work/upd"
