#!/bin/bash
# Acoes reais do menu do cartaz no catalogo local da home (02.12), com fixture
# no catalogo e sem tela. Ver tests/ctxhome.c.
#
#   bash tests/ctxhome.sh
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-ctxhome.XXXXXX")
trap 'rm -rf "$work"' EXIT
read -r -a sdlCflags <<< "$(pkg-config --cflags sdl2 SDL2_image SDL2_ttf)"
read -r -a sdlLibs <<< "$(pkg-config --libs sdl2 SDL2_image SDL2_ttf)"
# MESMO define em TODOS os objetos: NV_TPK_NUVIO_HOME muda campos de struct em
# cabecalhos (perfis.h, ctxmenu.h), e misturar modos entre o teste e o resto
# seria um layout divergente — nao um teste.
base=(-O1 -g -Isrc -DNV_TRAKT_CLIENT_ID='"chave-de-teste"' -DNV_TPK_NUVIO_HOME
      -DNV_TESTE_HOME "${sdlCflags[@]}" -Wno-deprecated-declarations -Wno-macro-redefined)
objects=()
for source in src/*.c src/dts/*.c; do
  case "$source" in src/main.c|src/ctxmenu.c|src/tirarremoto.c) continue;; esac
  object="$work/$(basename "$source" .c).o"
  cc "${base[@]}" -c "$source" -o "$object"
  objects+=("$object")
done
cc "${base[@]}" -c tests/ctxhome.c -o "$work/test.o"
cc "${objects[@]}" "$work/test.o" -o "$work/test" -lm -lz -lGL "${sdlLibs[@]}"
NUVIO_DADOS="$work/dados" "$work/test"
