#!/bin/bash
# "Tirar de Continuar assistindo" limpa o pausado da conta MDBList quando ela
# e a fonte do "Continuar assistindo" (watchProgressRepository.removeProgress).
# tests/ctxmenu_mdblist.c roda o fio na hora e troca so a borda (fonte, vinculo
# e transporte); os modulos de verdade ficam.
#
#   bash tests/ctxmenu_mdblist.sh   (SANITIZE=1 para a versao com filtros)
set -eu
cd "$(dirname "$0")/.."

read -r -a sdlCflags <<< "$(pkg-config --cflags sdl2 SDL2_image SDL2_ttf)"
san=()
if [ "${SANITIZE:-0}" = 1 ]; then
  san+=(-fsanitize=address,undefined -fno-omit-frame-pointer)
fi
ldflags=(-lSDL2 -lSDL2_image -lSDL2_ttf -lz)
extra=(-DNV_TRAKT_CLIENT_ID='"chave-de-teste"')
if [[ "$(uname -s)" == Darwin ]]; then
  sdlCflags+=(-I/opt/homebrew/include/SDL2)
  ldflags=(-L/opt/homebrew/lib "${ldflags[@]}" -framework OpenGL)
else
  ldflags+=(-lGL -lm)
fi

sources=()
for source in src/*.c src/dts/*.c; do
  case "$source" in src/main.c|src/ctxmenu.c|src/tirarremoto.c) continue;; esac
  sources+=("$source")
done

out="$(mktemp "${TMPDIR:-/tmp}/nuvio-ctxmdblist.XXXXXX")"
trap 'rm -f "$out"' EXIT
cc "${sources[@]}" tests/ctxmenu_mdblist.c -Isrc -o "$out" \
  -O1 -g "${sdlCflags[@]}" "${extra[@]}" ${san[@]+"${san[@]}"} "${ldflags[@]}" \
  -Wl,--wrap=mdblistrede_postar -Wl,--wrap=mdblistauth_escopo \
  -Wl,--wrap=ajustes_cw_fonte -Wl,--wrap=mdblistciclo_invalidar_balde \
  -w
NUVIO_DADOS="$(mktemp -d "${TMPDIR:-/tmp}/nuvio-ctxmdblist-dados.XXXXXX")"
export NUVIO_DADOS
"$out"
rm -rf "$NUVIO_DADOS"
