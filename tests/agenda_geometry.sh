#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
if [ "$(uname -s)" = "Darwin" ]; then
  ld_flags=(-Wl,-dead_strip -Wl,-undefined,dynamic_lookup)
  sdl_flags=(-I/opt/homebrew/include -I/opt/homebrew/include/SDL2)
else
  ld_flags=(-Wl,--gc-sections)
  sdl_flags=($(pkg-config --cflags sdl2 2>/dev/null || true))
fi
cc tests/agenda_geometry.c src/layout.c -DNV_TOUCH_UI -O1 -Isrc \
  ${sdl_flags[@]+"${sdl_flags[@]}"} -ffunction-sections -fdata-sections \
  "${ld_flags[@]}" -lm -o "$work/agenda-geometry"
"$work/agenda-geometry"
