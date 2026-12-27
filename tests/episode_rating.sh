#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cc -std=gnu11 -O1 -Isrc -I/usr/include/SDL2 -ffunction-sections -fdata-sections -Wl,--gc-sections "$@" \
  tests/episode_rating.c src/js.c src/metaprov.c src/metaep.c -lm -o "$work/t"
"$work/t"
