#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cc -std=gnu11 -O1 -Isrc -I/usr/include/SDL2 -ffunction-sections -fdata-sections -Wl,--gc-sections "$@" \
  tests/agenda_schedule.c src/js.c -lm -o "$work/check"
"$work/check"
