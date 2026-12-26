#!/bin/bash
export TMPDIR="${TMPDIR:-/tmp}"
TMPDIR="${TMPDIR%/}"
# META 1.8.2: paridade do calendario (identidade da serie e ordem da montagem)
# e do payload de colecoes (fontes legadas), sem rede e sem tela.
#
#   bash tests/meta182_parity.sh            # rapido
#   SANITIZE=1 bash tests/meta182_parity.sh # ASan/UBSan
#
# NUVIO_DADOS APONTA PARA UMA PASTA TEMPORARIA, e o teste ABORTA se dados_dir()
# nao for exatamente ela — o mesmo guarda-corpo de tests/agenda.sh.
set -eu
cd "$(dirname "$0")/.."

NUVIO_DADOS=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-meta182-dados.XXXXXX")
export NUVIO_DADOS
trap 'rm -rf "$NUVIO_DADOS"' EXIT

flags=()
if [ "${SANITIZE:-0}" = 1 ]; then
  flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer)
fi

sources=()
for source in src/*.c src/dts/*.c; do
  case "$source" in src/main.c|src/agenda.c) continue;; esac
  sources+=("$source")
done
# src/agenda.c e INCLUIDO pelo teste: `serieDe` e estatica e e a regra de
# identidade sob teste, a mesma que progresso.c executa via idbase.h.
gcc "${flags[@]}" "${sources[@]}" tests/meta182_parity.c -Isrc \
  -o "$NUVIO_DADOS/check" -O1 -g \
  $(pkg-config --cflags --libs sdl2 SDL2_image SDL2_ttf) \
  -lGL -lz -lm -lpthread -Wall -Wextra -Wno-deprecated-declarations
"$NUVIO_DADOS/check" "$@"
