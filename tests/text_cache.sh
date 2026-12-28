#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-text-cache.XXXXXX")
trap 'rm -rf "$work"' EXIT
read -r -a sdl <<< "$(pkg-config --cflags --libs sdl2 SDL2_ttf)"
flags=(-O1 -g -ffunction-sections -fdata-sections)
if [ "$(uname -s)" = Darwin ]; then
  flags+=(-Wl,-dead_strip)
else
  flags+=(-Wl,--gc-sections)
fi
if [ "${SANITIZE:-0}" = 1 ]; then
  flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all)
  if [ "$(uname -s)" = Linux ]; then flags+=(-no-pie); fi
fi
"${CC:-cc}" "${flags[@]}" -Isrc tests/text_cache.c src/text.c src/bidi.c src/dobra.c \
  -o "$work/test" "${sdl[@]}" -lm
"$work/test" "${1:-deploy/app}"
