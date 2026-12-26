#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
dir=$(mktemp -d)
trap 'rm -rf "$dir"' EXIT
cc -O1 -g -Isrc -I/usr/include/SDL2 -ffunction-sections -fdata-sections -Wl,--gc-sections \
  tests/release_filter.c src/js.c -lm -pthread -o "$dir/test"
TZ=UTC "$dir/test"
TZ=Asia/Kolkata "$dir/test"
