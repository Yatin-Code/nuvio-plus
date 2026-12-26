#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
dir=$(mktemp -d)
trap 'rm -rf "$dir"' EXIT
cc -O1 -g -Isrc -I/usr/include/SDL2 -ffunction-sections -fdata-sections -Wl,--gc-sections \
  tests/hero_tmdb_fallback.c src/js.c -pthread -lm -o "$dir/test"
"$dir/test"
