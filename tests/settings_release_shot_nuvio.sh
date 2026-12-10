#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p evidence
tmp=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-release-shot.XXXXXX")
trap 'rm -rf "$tmp"' EXIT
read -r -a sdl_cflags <<< "$(pkg-config --cflags sdl2 SDL2_image SDL2_ttf)"
read -r -a sdl_libs <<< "$(pkg-config --libs sdl2 SDL2_image SDL2_ttf)"
sources=()
for source in src/*.c src/dts/*.c; do
  [[ "$source" == src/main.c ]] || sources+=("$source")
done
if ! "${CC:-cc}" -DAJUSTES_TESTE -DAJUSTES_SHOT_GLES -DNV_LINUX_DESKTOP -DNV_SHOT_HOOKS \
  -DNV_TPK_NUVIO_HOME -DNV_TESTE_HOME "${sources[@]}" tests/ajustes_shot.c \
  -Isrc "${sdl_cflags[@]}" -ffunction-sections -fdata-sections -Wl,--gc-sections \
  "${sdl_libs[@]}" -lGLESv2 -lz -lm -pthread -ldl -Wno-deprecated-declarations -w \
  -o "$tmp/shot" >"$tmp/build.log" 2>&1; then
  tail -80 "$tmp/build.log"
  exit 1
fi
xvfb-run -a env NUVIO_AJ_QUADROS="release-about release-supporters release-licenses release-licenses-end" \
  "$tmp/shot" evidence/32-33-release
