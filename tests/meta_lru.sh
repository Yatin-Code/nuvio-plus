#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
ldflag=-Wl,--gc-sections
if [ "$(uname)" = Darwin ]; then ldflag=-Wl,-dead_strip; fi
cc -std=gnu11 -O1 -Isrc -I/usr/include/SDL2 -I/opt/homebrew/include/SDL2 \
  -ffunction-sections -fdata-sections "$ldflag" "$@" tests/meta_lru.c -lpthread -lm -o "$work/test"
"$work/test"
