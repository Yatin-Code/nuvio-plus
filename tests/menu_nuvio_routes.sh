#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-sidebar-routes.XXXXXX")
trap 'rm -rf "$work"' EXIT
read -r -a sdl <<< "$(pkg-config --cflags sdl2)"
flags=(-O1 -g -std=gnu11 -ffunction-sections -fdata-sections -Wno-deprecated-declarations)
if [ "$(uname -s)" = Darwin ]; then flags+=(-Wl,-dead_strip); else flags+=(-Wl,--gc-sections); fi
if [ "${SANITIZE:-0}" = 1 ]; then
  flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all)
  if [ "$(uname -s)" = Linux ]; then flags+=(-no-pie); fi
fi
"${CC:-cc}" "${flags[@]}" "${sdl[@]}" -Isrc tests/menu_nuvio_routes.c -o "$work/test" -lm
"$work/test"
