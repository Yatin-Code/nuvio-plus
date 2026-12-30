#!/bin/bash
export TMPDIR="${TMPDIR:-/tmp}"
TMPDIR="${TMPDIR%/}"
# Ajustes por perfil nesta TV. Ver o .c.
#
#   bash tests/ajustes_perfil.sh
set -eu
cd "$(dirname "$0")/.."
sources=()
for source in src/*.c src/dts/*.c; do
  case "$source" in src/main.c|src/ajustes.c) continue;; esac
  sources+=("$source")
done
flags=(-O1 -g -Isrc -Wno-deprecated-declarations -Wno-macro-redefined)
if [ "${TPK_HOME:-0}" = 1 ]; then flags+=(-DNV_TPK_NUVIO_HOME -DNV_TESTE_HOME); fi
if [ "${SANITIZE:-0}" = 1 ]; then flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer); fi
if [ "$(uname -s)" = Darwin ]; then
  libs=(-I/opt/homebrew/include -I/opt/homebrew/include/SDL2 -L/opt/homebrew/lib -lSDL2 -lSDL2_image -lSDL2_ttf -lz -framework OpenGL)
else
  read -r -a libs <<< "$(pkg-config --cflags --libs sdl2 SDL2_image SDL2_ttf gl)"
  libs+=(-lz -lm)
fi
cc "${sources[@]}" tests/ajustes_perfil.c "${flags[@]}" -o "${TMPDIR:-/tmp}/nuvio-ajustes-perfil" "${libs[@]}"
${TMPDIR:-/tmp}/nuvio-ajustes-perfil
