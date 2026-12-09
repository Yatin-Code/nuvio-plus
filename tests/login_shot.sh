#!/bin/bash
# Capturas Row 6/7: login QR/email, servidor, sync code, Watch Party.
# Nao entra na suite (*_shot.sh): janela GL. Ver tests/login_shot.c.
#   NUVIO_FLAG=1 bash tests/login_shot.sh <dir>
set -eu
cd "$(dirname "$0")/.."
export TMPDIR="${TMPDIR:-/tmp}"
TMPDIR="${TMPDIR%/}"
fontes=()
for f in src/*.c src/dts/*.c; do [ "$f" != src/main.c ] && fontes+=("$f"); done
bin="${TMPDIR:-/tmp}/nuvio-login-shot"
extra=(-DNV_TPK_NUVIO_HOME -DNV_TESTE_HOME)
if [ "$(uname -s)" = Darwin ]; then
  cc -DNV_SHOT_HOOKS "${extra[@]}" "${fontes[@]}" tests/login_shot.c -Isrc -o "$bin" \
    -O1 -g -I/opt/homebrew/include -I/opt/homebrew/include/SDL2 \
    -L/opt/homebrew/lib -lSDL2 -lSDL2_image -lSDL2_ttf -lz -framework OpenGL \
    -Wno-deprecated-declarations -Wno-macro-redefined
else
  read -r -a sdlCflags <<< "$(pkg-config --cflags sdl2 SDL2_image SDL2_ttf)"
  read -r -a sdlLibs <<< "$(pkg-config --libs sdl2 SDL2_image SDL2_ttf)"
  cc -DNV_SHOT_HOOKS -DNV_LINUX_DESKTOP "${extra[@]}" "${fontes[@]}" tests/login_shot.c -Isrc -o "$bin" \
    -O1 -g "${sdlCflags[@]}" -lm -lz -lGLESv2 "${sdlLibs[@]}" -pthread -ldl \
    -Wno-deprecated-declarations -Wno-macro-redefined -Wno-unused-function
fi
D=$(mktemp -d); trap 'rm -rf "$D" "$bin"' EXIT
mkdir -p "$1"
NUVIO_DADOS="$D" NUVIO_TESTE_DIR="$D" "$bin" "$1"
