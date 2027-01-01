#!/bin/bash
export TMPDIR="${TMPDIR:-/tmp}"
TMPDIR="${TMPDIR%/}"
# S010: o "Limpar cache do Continuar assistindo" pelo caminho de verdade
# (foco + OK reais, descoberta de verdade, zero rede).
#   bash tests/ajustes_limpar_cw.sh        (SANITIZE=1 para ASan/UBSan)
set -eu
cd "$(dirname "$0")/.."
sources=()
for source in src/*.c src/dts/*.c; do
  case "$source" in src/main.c|src/ajustes.c) continue;; esac
  sources+=("$source")
done
flags=(-DAJUSTES_TESTE -O1 -g -Isrc -Wno-deprecated-declarations -Wno-format-truncation)
if [ "${SANITIZE:-0}" = 1 ]; then flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer); fi
if [[ "$(uname -s)" == Darwin ]]; then
  link=(-I/opt/homebrew/include -I/opt/homebrew/include/SDL2 -L/opt/homebrew/lib
        -lSDL2 -lSDL2_image -lSDL2_ttf -lz -framework OpenGL)
else
  pkg-config --exists sdl2 SDL2_image SDL2_ttf
  read -r -a sdk_flags <<< "$(pkg-config --cflags sdl2 SDL2_image SDL2_ttf)"
  read -r -a sdk_libs <<< "$(pkg-config --libs sdl2 SDL2_image SDL2_ttf)"
  flags+=("${sdk_flags[@]}")
  link=("${sdk_libs[@]}" -lz -lGLESv2 -pthread -lm -ldl)
fi
binary="$(mktemp ${TMPDIR:-/tmp}/nuvio-ajustes-limpar-cw.XXXXXX)"
dados="$(mktemp -d ${TMPDIR:-/tmp}/nuvio-limpar-cw.XXXXXX)"
trap 'rm -f "$binary"; rm -rf "$dados"' EXIT
cc "${flags[@]}" "${sources[@]}" tests/ajustes_limpar_cw.c -o "$binary" "${link[@]}"
NUVIO_DADOS="$dados" "$binary" "$dados"
