#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
dir=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-appstatus.XXXXXX")
trap 'rm -rf "$dir"' EXIT
for mode in off on; do
  flags=()
  [ "$mode" = off ] || flags+=(-DNV_TPK_NUVIO_HOME)
  [ "${SANITIZE:-0}" = 0 ] || flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer)
  cc -std=c11 -D_DEFAULT_SOURCE -O1 -g -Isrc -I/usr/include/SDL2 -ffunction-sections -fdata-sections "${flags[@]}" tests/appstatus.c -Wl,--gc-sections -o "$dir/test"
  "$dir/test"
done
