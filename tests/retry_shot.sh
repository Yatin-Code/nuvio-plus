#!/bin/bash
# Flag-on captures of the per-screen error/retry frames (see retry_shot.c).
#   bash tests/retry_shot.sh <output-directory>
# pessoa.c is compiled apart with rede_baixar stubbed to fail (fx_rede_null in
# the harness), so the cast screen reaches pessoa_falhou() without network.
# Objects build in parallel (the one-shot cc of ~560 files is minutes long).
set -eu
cd "$(dirname "$0")/.."
mkdir -p "$1"
D=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-retry-shot.XXXXXX")
trap 'rm -rf "$D"' EXIT
export NUVIO_DADOS="$D/dados"
mkdir -p "$D/dados" "$D/obj"
jobs="${NV_JOBS:-$(nproc 2>/dev/null || echo 4)}"
if [ "$(uname -s)" = Darwin ]; then
  cc -DNV_TPK_NUVIO_HOME -Isrc -O1 -g -w \
    -I/opt/homebrew/include -I/opt/homebrew/include/SDL2 \
    -c src/pessoa.c -o "$D/pessoa.o" -Drede_baixar=fx_rede_null
  sources=()
  for source in src/*.c src/dts/*.c; do
    case "$source" in src/main.c|src/pessoa.c) continue;; esac
    sources+=("$source")
  done
  cc -DNV_TPK_NUVIO_HOME "${sources[@]}" tests/retry_shot.c "$D/pessoa.o" -Isrc -o "$D/shot" \
    -O1 -g -w -I/opt/homebrew/include -I/opt/homebrew/include/SDL2 \
    -L/opt/homebrew/lib -lSDL2 -lSDL2_image -lSDL2_ttf -lz -framework OpenGL
else
  read -r -a sdlCflags <<< "$(pkg-config --cflags sdl2 SDL2_image SDL2_ttf)"
  read -r -a sdlLibs <<< "$(pkg-config --libs sdl2 SDL2_image SDL2_ttf)"
  export retryObj="$D/obj" retryCflags="-DNV_TPK_NUVIO_HOME -DNV_TESTE_HOME -DNV_LINUX_DESKTOP -Isrc -O1 -g -w ${sdlCflags[*]}"
  build_one() {
    o="$retryObj/$(basename "$1" .c).o"
    [ -f "$o" ] || cc $retryCflags -c "$1" -o "$o"
  }
  export -f build_one
  for source in src/*.c src/dts/*.c; do
    case "$source" in src/main.c|src/pessoa.c) continue;; esac
    printf '%s\n' "$source"
  done | xargs -P "$jobs" -I {} bash -c 'build_one "$@"' _ {}
  cc -DNV_TPK_NUVIO_HOME -DNV_TESTE_HOME -DNV_LINUX_DESKTOP -Isrc -O1 -g -w "${sdlCflags[@]}" \
    -c src/pessoa.c -o "$D/obj/pessoa.o" -Drede_baixar=fx_rede_null
  cc -DNV_TPK_NUVIO_HOME -DNV_TESTE_HOME -DNV_LINUX_DESKTOP -Isrc -O1 -g -w "${sdlCflags[@]}" \
    -c tests/retry_shot.c -o "$D/obj/retry_shot.o"
  cc "$D"/obj/*.o -o "$D/shot" -lm -lz -lGLESv2 "${sdlLibs[@]}" -pthread -ldl
fi
"$D/shot" "$1"
