#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
read -ra flags <<< "$(pkg-config --cflags sdl2 SDL2_image SDL2_ttf)"
cc -O1 -Isrc -DNV_TESTE_HOME -DNV_LINUX_DESKTOP -DNV_TPK_NUVIO_HOME -ffunction-sections -fdata-sections \
  "${flags[@]}" tests/home182_scroll.c -Wl,--gc-sections -lm -o "$work/scroll"
"$work/scroll"
