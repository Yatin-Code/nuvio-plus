#!/bin/bash
export TMPDIR="${TMPDIR:-/tmp}"
TMPDIR="${TMPDIR%/}"
# Capturas da tela de descanso (vitrine e relogio). Precisa de janela GL; nao
# entra na suite. Ver tests/descanso_shot.c.
#   bash tests/descanso_shot.sh [prefixo]
set -eu
cd "$(dirname "$0")/.."
fontes=()
for f in src/*.c src/dts/*.c; do [ "$f" != src/main.c ] && fontes+=("$f"); done
extra=()
[ -n "${NUVIO_FLAG:-}" ] && extra+=(-DNV_TPK_NUVIO_HOME -DNV_TESTE_HOME)
if [ "$(uname -s)" = Darwin ]; then
  cc "${fontes[@]}" tests/descanso_shot.c "${extra[@]}" -Isrc -o ${TMPDIR:-/tmp}/nuvio-descanso-shot \
    -O1 -g -I/opt/homebrew/include -I/opt/homebrew/include/SDL2 \
    -L/opt/homebrew/lib -lSDL2 -lSDL2_image -lSDL2_ttf -lz -framework OpenGL \
    -Wno-deprecated-declarations -Wno-macro-redefined
else
  read -r -a sdlCflags <<< "$(pkg-config --cflags sdl2 SDL2_image SDL2_ttf)"
  read -r -a sdlLibs <<< "$(pkg-config --libs sdl2 SDL2_image SDL2_ttf)"
  cc "${fontes[@]}" tests/descanso_shot.c -DNV_LINUX_DESKTOP "${extra[@]}" -Isrc -o ${TMPDIR:-/tmp}/nuvio-descanso-shot \
    -O1 -g "${sdlCflags[@]}" -lm -lz -lGLESv2 "${sdlLibs[@]}" -pthread -ldl \
    -Wno-deprecated-declarations -Wno-macro-redefined
fi
D=$(mktemp -d); trap 'rm -rf "$D"' EXIT
NUVIO_DADOS="$D" NUVIO_TESTE_DIR="$D" NUVIO_SHOT_FONTE="${NUVIO_SHOT_FONTE:-3}" \
  ${TMPDIR:-/tmp}/nuvio-descanso-shot "${1:-${TMPDIR:-/tmp}/nuvio-descanso}"
