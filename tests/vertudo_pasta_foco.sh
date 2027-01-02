#!/bin/bash
export TMPDIR="${TMPDIR:-/tmp}"
TMPDIR="${TMPDIR%/}"
# Foco e rolagem da pasta de colecao (vertudo.c, exibicao Grade): entrada nova,
# foco por chave na chegada de dados, snap/margem do scroll e pagina pelo fim.
#   bash tests/vertudo_pasta_foco.sh        (SANITIZE=1 para ASan/UBSan)
set -eu
cd "$(dirname "$0")/.."
sources=()
for source in src/*.c src/dts/*.c; do
  case "$source" in src/main.c|src/vertudo.c) continue;; esac
  sources+=("$source")
done
flags=(-O1 -g -Isrc -Wno-deprecated-declarations -Wno-macro-redefined -Wno-format-truncation)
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
binary="$(mktemp ${TMPDIR:-/tmp}/nuvio-vertudo-pasta-foco.XXXXXX)"
trap 'rm -f "$binary"' EXIT
cc "${flags[@]}" "${sources[@]}" tests/vertudo_pasta_foco.c -o "$binary" "${link[@]}" 2>&1 \
  | { grep -E "vertudo_pasta_foco|error" || true; }
"$binary"
