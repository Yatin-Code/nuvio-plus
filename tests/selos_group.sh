#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
dir=$(mktemp -d)
trap 'rm -rf "$dir"' EXIT
cc -O1 -g -Isrc -I/usr/include/SDL2 -ffunction-sections -fdata-sections -Wl,--gc-sections \
  tests/selos_group.c src/{regexjs,selospacote,stream_parse,fontefiltro,linguas,js,badges}.c \
  -pthread -lm -o "$dir/test"
"$dir/test"
