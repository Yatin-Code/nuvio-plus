#!/bin/bash
# Focused offline test for avatar catalog 15-minute refresh throttle (T122).
set -eu
cd "$(dirname "$0")/.."
dir=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-avatar-throttle.XXXXXX")
trap 'rm -rf "$dir"' EXIT
flags=(-std=gnu11 -D_GNU_SOURCE -DNV_TPK_NUVIO_HOME -O1 -g -Isrc -ffunction-sections -fdata-sections)
link=(-Wl,--gc-sections -Wl,--wrap=time)
if [ "${SANITIZE:-0}" = 1 ]; then
  flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all -fno-pie)
  link+=(-no-pie)
fi
cc "${flags[@]}" tests/perfis_avatar_throttle.c src/perfis.c src/js.c src/jsw.c "${link[@]}" -o "$dir/test" -lpthread
"$dir/test"
