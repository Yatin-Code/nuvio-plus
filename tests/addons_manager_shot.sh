#!/bin/bash
# CAPTURA 1080p da rota oficial de Add-ons (passo 12.1), flag NV_TPK_NUVIO_HOME.
#   NUVIO_ADD_MODE=qr bash tests/addons_manager_shot.sh <prefixo>
# O cenario padrao e o Advanced com o foco na primeira linha.
set -eu
cd "$(dirname "$0")/.."
TMPDIR="${TMPDIR:-/tmp}"
NUVIO_DADOS=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-addons-shot.XXXXXX")
export NUVIO_DADOS
trap 'rm -rf "$NUVIO_DADOS"' EXIT
sources=()
for source in src/*.c src/dts/*.c; do
  case "$source" in src/main.c|src/addonsui.c|src/experiencia.c) continue;; esac
  sources+=("$source")
done
bin="$NUVIO_DADOS/shot"
if [ "$(uname -s)" = Linux ]; then
  export SDL_VIDEODRIVER="${SDL_VIDEODRIVER:-offscreen}" LIBGL_ALWAYS_SOFTWARE="${LIBGL_ALWAYS_SOFTWARE:-1}"
  cc "${sources[@]}" tests/addons_manager_shot.c -Isrc -o "$bin" \
    -O1 -g -DNV_LINUX_DESKTOP -DNV_TPK_NUVIO_HOME -DNV_TESTE_HOME \
    $(pkg-config --cflags sdl2 SDL2_image SDL2_ttf) \
    -lGLESv2 $(pkg-config --libs sdl2 SDL2_image SDL2_ttf) -lz -pthread -lm \
    -Wall -Wextra -Wno-deprecated-declarations -Wno-macro-redefined
else
  cc "${sources[@]}" tests/addons_manager_shot.c -Isrc -o "$bin" \
    -O1 -g -DNV_TPK_NUVIO_HOME -DNV_TESTE_HOME \
    -I/opt/homebrew/include -I/opt/homebrew/include/SDL2 \
    -L/opt/homebrew/lib -lSDL2 -lSDL2_image -lSDL2_ttf -lz -framework OpenGL \
    -Wall -Wextra -Wno-deprecated-declarations -Wno-macro-redefined
fi
"$bin" "$@"
