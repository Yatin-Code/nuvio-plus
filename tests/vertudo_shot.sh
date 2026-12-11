#!/bin/bash
export TMPDIR="${TMPDIR:-/tmp}"
TMPDIR="${TMPDIR%/}"
# Abas da pagina de colecao nos dois estados, em BMP. Nao entra na suite
# (tools/testa-tudo.sh pula *_shot.sh): precisa de janela GL e de olho humano.
#
#   bash tests/vertudo_shot.sh /tmp/nuvio-vertudo
#   NUVIO_FLAG=1 bash tests/vertudo_shot.sh <prefixo>   (branch de paridade)
set -eu
cd "$(dirname "$0")/.."

NUVIO_DADOS=$(mktemp -d ${TMPDIR:-/tmp}/nuvio-vertudo-shot.XXXXXX)
export NUVIO_DADOS
trap 'rm -rf "$NUVIO_DADOS"' EXIT

sources=()
for source in src/*.c src/dts/*.c; do
  case "$source" in src/main.c|src/vertudo.c) continue;; esac
  sources+=("$source")
done
# src/vertudo.c e INCLUIDO pelo teste: desenharCard e a lista de canais sao
# estaticos, e semear por dentro e o unico jeito de fotografar sem addon no ar.
extra=()
if [ -n "${NUVIO_FLAG:-}" ]; then extra+=(-DNV_TPK_NUVIO_HOME -DNV_TESTE_HOME); fi
if [ "$(uname -s)" = Linux ]; then
  # Linux host, offscreen como tests/busca_shot.sh / colecoesui_shot.sh.
  export SDL_VIDEODRIVER="${SDL_VIDEODRIVER:-offscreen}" LIBGL_ALWAYS_SOFTWARE="${LIBGL_ALWAYS_SOFTWARE:-1}"
  bin="${NUVIO_SHOT_BIN:-$NUVIO_DADOS/shot}"
  cc "${sources[@]}" tests/vertudo_shot.c -Isrc -o "$bin" \
    -O1 -g -DNV_LINUX_DESKTOP -DNV_SHOT_HOOKS "${extra[@]}" \
    $(pkg-config --cflags sdl2 SDL2_image SDL2_ttf) \
    -lGLESv2 $(pkg-config --libs sdl2 SDL2_image SDL2_ttf) -lz -pthread -lm \
    -Wall -Wextra -Wno-deprecated-declarations -Wno-macro-redefined
  "$bin" "$@"
else
  cc "${sources[@]}" tests/vertudo_shot.c -Isrc -o "${NUVIO_SHOT_BIN:-${TMPDIR:-/tmp}/nuvio-vertudo-shot}" \
    -O1 -g -DNV_SHOT_HOOKS "${extra[@]}" \
    -I/opt/homebrew/include -I/opt/homebrew/include/SDL2 \
    -L/opt/homebrew/lib -lSDL2 -lSDL2_image -lSDL2_ttf -lz -framework OpenGL \
    -Wall -Wextra -Wno-deprecated-declarations -Wno-macro-redefined
  "${NUVIO_SHOT_BIN:-${TMPDIR:-/tmp}/nuvio-vertudo-shot}" "$@"
fi
