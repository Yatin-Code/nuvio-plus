#!/bin/bash
# Real ctxmenu.c List Picker (T184) integration test on Linux.
#   bash tests/listpicker_ctx.sh
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-listpicker-ctx.XXXXXX")
trap 'rm -rf "$work"' EXIT
read -r -a sdlCflags <<< "$(pkg-config --cflags sdl2 SDL2_image SDL2_ttf)"
read -r -a sdlLibs <<< "$(pkg-config --libs sdl2 SDL2_image SDL2_ttf)"
base=(-O1 -g -Isrc -DNV_TRAKT_CLIENT_ID='"chave-de-teste"' -DNV_TPK_NUVIO_HOME
      -DNV_TESTE_HOME "${sdlCflags[@]}" -Wno-deprecated-declarations -Wno-macro-redefined)
sanFlags=()
[ "${SANITIZE:-0}" = 0 ] || sanFlags+=(-fsanitize=address,undefined -fno-omit-frame-pointer)
base+=(-O1 -g)
base+=("${sanFlags[@]}")
objects=()
sources=()
for source in src/*.c src/dts/*.c; do
  case "$source" in src/main.c|src/ctxmenu.c|src/tirarremoto.c) continue;; esac
  sources+=("$source")
  objects+=("$work/$(basename "$source" .c).o")
done
export work
printf '%s\0' "${sources[@]}" | xargs -0 -P4 -I{} sh -c '
  src="$1"; shift
  cc "$@" -c "$src" -o "$work/$(basename "$src" .c).o"
' _ {} "${base[@]}"
cc "${base[@]}" -c tests/listpicker_ctx.c -o "$work/test.o"
cc "${sanFlags[@]}" "${objects[@]}" "$work/test.o" -o "$work/test" \
  -Wl,--wrap=ajustes_idioma \
  -Wl,--wrap=trakt_ativo -Wl,--wrap=trakt_credencial_geracao \
  -Wl,--wrap=lst_membros_copiar -Wl,--wrap=lst_membro_aplicar_escopo \
  -Wl,--wrap=simkl_ativo -Wl,--wrap=simkl_na_plantowatch -Wl,--wrap=simkl_lista_tipo \
  -lm -lz -lGL -lpthread "${sdlLibs[@]}"
NUVIO_DADOS="$work/dados" "$work/test"
