#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-tmdb-pages.XXXXXX")
trap 'rm -rf "$work"' EXIT
read -r -a sdl <<< "$(pkg-config --cflags sdl2)"
flags=(-std=gnu11 -O1 -g -DNV_TPK_NUVIO_HOME -DNV_LINUX_DESKTOP
       -ffunction-sections -fdata-sections)
if [ "$(uname -s)" = Darwin ]; then
  flags+=(-Wl,-dead_strip)
else
  flags+=(-Wl,--gc-sections)
fi
if [ "${SANITIZE:-0}" = 1 ]; then
  flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all)
  if [ "$(uname -s)" = Linux ]; then flags+=(-no-pie); fi
fi
"${CC:-cc}" "${flags[@]}" "${sdl[@]}" -Isrc tests/tmdb_browse_pages.c \
  src/tmdb_browse.c -lm -o "$work/test"
"$work/test"
