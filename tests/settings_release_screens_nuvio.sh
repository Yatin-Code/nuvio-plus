#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
tmp=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-release-screens.XXXXXX")
trap 'rm -rf "$tmp"' EXIT

read -r -a sdl_cflags <<< "$(pkg-config --cflags sdl2 SDL2_image SDL2_ttf)"
read -r -a sdl_libs <<< "$(pkg-config --libs sdl2 SDL2_image SDL2_ttf)"
sources=()
for source in src/*.c src/dts/*.c; do
  case "$source" in src/main.c|src/ajustes.c) continue;; esac
  sources+=("$source")
done
for mode in off on; do
  flags=(-DAJUSTES_TESTE -DREGISTRO_TESTE -D_GNU_SOURCE)
  if [[ "$mode" == on ]]; then flags+=(-DNV_TPK_NUVIO_HOME -DNV_TESTE_HOME); fi
  if ! "${CC:-cc}" "${sources[@]}" tests/settings_release_screens_nuvio.c -Isrc \
    "${sdl_cflags[@]}" "${flags[@]}" -ffunction-sections -fdata-sections \
    -Wl,--gc-sections "${sdl_libs[@]}" -lGL -lz -lm -pthread \
    -Wno-deprecated-declarations -w -o "$tmp/test-$mode" >"$tmp/build-$mode.log" 2>&1; then
    tail -60 "$tmp/build-$mode.log"
    exit 1
  fi
  mkdir "$tmp/data-$mode"
  NUVIO_TRACKING_TEST_DATA="$tmp/data-$mode" "$tmp/test-$mode"
done
