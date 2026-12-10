#!/bin/bash
# CHECKPOINT 16.1 — host checks para a Home Classica oficial
# (homeScreenMethods-23-render.js, .home-layout-classic): a escolha oficial do
# primeiro uso comanda o layout enquanto existe (MODERNO/CLASSICO mapeiam,
# GRADE espera o 16.2), as medidas macros de src/home.c caem nos numeros do
# CSS oficial (hero 400, poster 228x342, margem 64, gap 16) e o bloco de copia
# do hero fica sem a pilula de acao — nos dois modos da flag.
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-home-classico.XXXXXX")
# Ambas as pastas temporarias saem com o teste, com sucesso ou com falha.
NUVIO_DADOS=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-home-classico-dados.XXXXXX")
trap 'rm -rf "$work" "$NUVIO_DADOS"' EXIT
# Os dados do teste ficam numa pasta temporaria (a regra de agenda.sh: um
# teste deste repositorio ja escreveu por cima dos dados reais do dono), e o
# teste aborta se dados_dir() nao for exatamente ela.
export NUVIO_DADOS
read -r -a sdlCflags <<< "$(pkg-config --cflags sdl2 SDL2_image SDL2_ttf)"
read -r -a sdlLibs <<< "$(pkg-config --libs sdl2 SDL2_image SDL2_ttf)"
base=(-O0 -Isrc "${sdlCflags[@]}"
      -Wno-deprecated-declarations -Wno-macro-redefined)
gl=(-lGL)
if [[ "$(uname -s)" == Linux ]]; then
  base+=(-DNV_LINUX_DESKTOP)
  gl=(-lGLESv2)
fi
sources=()
for source in src/*.c src/dts/*.c; do
  # home.c entra pelo teste para exercitar as medidas usadas no desenho.
  case "$source" in src/main.c|src/home.c) continue;; esac
  sources+=("$source")
done
for modo in off on; do
  opt=()
  [ "$modo" = on ] && opt=(-DNV_TPK_NUVIO_HOME -DNV_TESTE_HOME)
  cc "${base[@]}" "${opt[@]}" "${sources[@]}" tests/home_classico_nuvio.c \
    -o "$work/test-$modo" -lm -lz -pthread "${gl[@]}" "${sdlLibs[@]}"
  echo "== home_classico flag=$modo"
  "$work/test-$modo"
done
