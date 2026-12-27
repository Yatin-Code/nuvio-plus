#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
flags=(-std=gnu11 -O1 -g -Isrc -Wall -Wextra)
if [[ ${SANITIZE:-0} == 1 ]]; then flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer); fi
cc "${flags[@]}" src/js.c tests/trailermeta182.c -lm -o "$work/test"
"$work/test"
if [[ $(uname -s) == Linux ]]; then
  read -r -a sdl <<< "$(pkg-config --cflags sdl2 SDL2_image SDL2_ttf)"
  cc "${flags[@]}" "${sdl[@]}" -DNV_LINUX_DESKTOP -DNV_TPK_NUVIO_HOME \
    -ffunction-sections -fdata-sections tests/trailermeta182_publish.c \
    -Wl,--gc-sections -pthread -lm -o "$work/publish"
  "$work/publish"
fi
