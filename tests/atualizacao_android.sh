#!/bin/bash
export TMPDIR="${TMPDIR:-/tmp}"
TMPDIR="${TMPDIR%/}"
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
if [ "$(uname -s)" = Linux ]; then
  read -r -a platform <<< "$(pkg-config --cflags sdl2)"
  platform+=(-ffunction-sections -fdata-sections -Wl,--gc-sections -lm)
else
  platform=(-I/opt/homebrew/include -I/opt/homebrew/include/SDL2 -L/opt/homebrew/lib -Wl,-dead_strip -lSDL2 -lSDL2_image -lSDL2_ttf -lz -framework OpenGL)
fi
for variant in full lite-arm64 lite-armv7; do
flags=()
case "$variant" in lite-arm64) flags=(-DNV_APK_LITE=1);; lite-armv7) flags=(-DNV_APK_LITE=1 -DTEST_ARMV7);; esac
cc "${flags[@]}" tests/atualizacao_android.c src/js.c -Isrc -O1 -g "${platform[@]}" -o "$work/test"
"$work/test" "$@"
done
