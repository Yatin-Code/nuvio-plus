#!/bin/bash
# Capturas do painel de pausa (05.2). Nao entra na suite (*_shot.sh): janela GL.
#   bash tests/player_pausa_shot.sh /tmp/nv-player-live-shots/pausa
# Variaveis: NUVIO_SHOT_VIDRO=1 (vidro), NUVIO_SHOT_4K=1 (FBO 3840x2160).
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-pausa-shot.XXXXXX")
trap 'rm -rf "$work"' EXIT
read -r -a sdlCflags <<< "$(pkg-config --cflags sdl2 SDL2_image SDL2_ttf)"
read -r -a sdlLibs <<< "$(pkg-config --libs sdl2 SDL2_image SDL2_ttf)"
# Mesma receita do harness r10: objetos sem main.c, flag so no teste, GLES2
# visivel (a janela oculta + GL 2.1 compat segfaulta no llvmpipe deste host).
base=(-O1 -g -Isrc -Itests -DNV_SHOT_HOOKS -DNV_LINUX_DESKTOP -DNV_TESTE_HOME
      "${sdlCflags[@]}" -Wno-deprecated-declarations -Wno-macro-redefined)
objects=()
for source in src/*.c src/dts/*.c; do
  case "$source" in src/main.c|src/pausao.c) continue;; esac
  object="$work/$(basename "$source" .c).o"
  cc "${base[@]}" -c "$source" -o "$object"
  objects+=("$object")
done
modo=${PAUSA_MODO:-on}
modos=("$modo")
ambos=0
if [ "$modo" = both ]; then ambos=1; modos=(off on); fi
prefix=${1:-/tmp/nv-player-live-shots/pausa}
for modo in "${modos[@]}"; do
  opt=(); [ "$modo" = on ] && opt=(-DNV_TPK_NUVIO_HOME)
  cc "${base[@]}" "${opt[@]}" -c src/pausao.c -o "$work/pausao-$modo.o"
  cc "${base[@]}" "${opt[@]}" -c tests/player_pausa_shot.c -o "$work/shot-$modo.o"
  cc "${objects[@]}" "$work/pausao-$modo.o" "$work/shot-$modo.o" -o "$work/shot-$modo" -lm -lz -lGL "${sdlLibs[@]}"
  dados="$work/dados-$modo"; mkdir -p "$dados"
  saida=$prefix
  if [ "$ambos" = 1 ]; then saida="$prefix-$modo"; fi
  NUVIO_DADOS="$dados" NUVIO_TESTE_DIR="$dados" "$work/shot-$modo" "$saida"
done
