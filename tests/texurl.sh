#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cc -std=gnu11 -DNV_LINUX_DESKTOP -Isrc -I/usr/include/SDL2 -O1 -g \
  -ffunction-sections -fdata-sections -Wl,--gc-sections "$@" tests/texurl.c -o "$work/test" -lm
"$work/test"
