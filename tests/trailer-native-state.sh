#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
flags=()
if [ "${SANITIZE:-0}" = 1 ]; then flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer); fi
TR_DIR=$(mktemp -d "${TMPDIR:-/tmp}"/nuvio-native-trailer.XXXXXX)
trap 'rm -rf "$TR_DIR"' EXIT
if [ "$(uname -s)" = "Darwin" ]; then
  ld_flags=(-Wl,-dead_strip,-undefined,dynamic_lookup)
  sdl_flags=(-I/opt/homebrew/include -I/opt/homebrew/include/SDL2)
else
  ld_flags=(-Wl,--gc-sections)
  sdl_flags=($(pkg-config --cflags sdl2 2>/dev/null || true))
fi
cc ${flags[@]+"${flags[@]}"} -DNV_TPK -O1 -g -Isrc ${sdl_flags[@]+"${sdl_flags[@]}"} \
  -ffunction-sections -fdata-sections tests/trailer-native-state.c src/trailerfonte.c \
  "${ld_flags[@]}" -o "$TR_DIR/test"
"$TR_DIR/test"
