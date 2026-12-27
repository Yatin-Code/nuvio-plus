#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
flags=(-ffunction-sections -fdata-sections)
if [ "$(uname -s)" = Darwin ]; then flags+=(-Wl,-dead_strip); else flags+=(-Wl,--gc-sections); fi
if [ "${SANITIZE:-0}" = 1 ]; then flags+=(-fsanitize=address,undefined); fi
cc -std=gnu11 -O1 -g -Isrc -I/opt/homebrew/include/SDL2 -pthread "${flags[@]}" src/addons.c tests/addons_placeholder.c -o "$work/test"
"$work/test"
