#!/bin/bash
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-home43.XXXXXX")
NUVIO_DADOS=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-home43-dados.XXXXXX")
trap 'rm -rf "$work" "$NUVIO_DADOS"' EXIT
export NUVIO_DADOS

read -r -a sdlCflags <<< "$(pkg-config --cflags sdl2 SDL2_image SDL2_ttf)"
san=()
if [ "${SANITIZE:-0}" = 1 ]; then
  san+=(-fsanitize=address,undefined -fno-omit-frame-pointer)
fi

ldflags=(-Wl,-dead_strip)
extra=(-O1 -g -Isrc -DCURADORIA_TESTE "${sdlCflags[@]}" -ffunction-sections -fdata-sections -Wno-deprecated-declarations -Wno-format-truncation)
if [[ "$(uname -s)" == Linux ]]; then
  ldflags=(-Wl,--gc-sections)
  extra+=(-DNV_LINUX_DESKTOP)
fi

srcs=(
  src/catalogo.c
  src/progresso.c
  src/focus.c
  src/experiencia.c
  src/posterprov.c
  src/redeurl.c
  src/colecoes.c
  src/js.c
  src/catordem.c
  src/fileiras.c
  src/artehero.c
  src/corviva.c
  src/cwordem.c
  src/cwretido.c
  src/curadoria.c
  src/dados.c
  tests/amigosfil_stub.c
  tests/home43.c
)

rc=0
for modo in off on; do
  opt=()
  [ "$modo" = on ] && opt=(-DNV_TPK_NUVIO_HOME -DNV_TESTE_HOME)
  echo "== build home43 flag=$modo sanitize=${SANITIZE:-0}"
  cc "${extra[@]}" "${san[@]}" "${opt[@]}" "${srcs[@]}" \
    -o "$work/home43-$modo" "${ldflags[@]}" -lm -lz -pthread
  echo "== run home43 flag=$modo sanitize=${SANITIZE:-0}"
  if ! "$work/home43-$modo"; then
    rc=1
  fi
done
exit "$rc"
