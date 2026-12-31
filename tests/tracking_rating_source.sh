#!/bin/bash
# Focused settings picker test with fake connectivity; no network or user data.
set -eu
cd "$(dirname "$0")/.."
dir=$(mktemp -d "/tmp/nuvio-rating-source.XXXXXX")
trap 'rm -rf "$dir"' EXIT
flags=(-std=c11 -D_DEFAULT_SOURCE -DNV_TPK_NUVIO_HOME -O1 -g -Isrc -I/usr/include/SDL2 -ffunction-sections -fdata-sections)
if [ "${SANITIZE:-0}" = 1 ]; then flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer); fi
sources=(tests/tracking_rating_source.c)
if [ "${REAL_DISK:-0}" = 1 ]; then
  flags+=(-DTEST_REAL_DISK)
  sources+=(src/dados.c)
  mkdir "$dir/dados"
fi
cc "${flags[@]}" "${sources[@]}" -Wl,--gc-sections -o "$dir/test" -lm -lpthread
if [ "${REAL_DISK:-0}" = 1 ]; then NUVIO_DADOS="$dir/dados" "$dir/test"; else "$dir/test"; fi
