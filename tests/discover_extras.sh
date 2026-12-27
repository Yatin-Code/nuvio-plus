#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
ldflag=-Wl,--gc-sections
if [ "$(uname)" = Darwin ]; then ldflag=-Wl,-dead_strip; fi
cc -std=gnu11 -O1 -Isrc -I/usr/include/SDL2 -I/opt/homebrew/include/SDL2 \
  -ffunction-sections -fdata-sections "$ldflag" "$@" -DNV_TPK_NUVIO_HOME tests/discover_extras.c src/js.c -lpthread -lm -o "$work/test"
"$work/test"
