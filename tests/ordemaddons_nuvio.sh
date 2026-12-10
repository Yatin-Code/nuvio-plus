#!/bin/bash
# CHECKPOINT 15 — host checks para a tela "Add-on order" (addonOrderScreen.js):
# a copia official, o modelo dos addons ligados na ordem do fontefalha, o foco
# singleton, a sessao do TvReorderList com confirmacao e cancelamento exatos, e
# a persistencia que sobrevive ao remount, nos dois modos.
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-ordemaddons.XXXXXX")
# Ambas as pastas temporarias saem com o teste, com sucesso ou com falha.
NUVIO_DADOS=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-ordemaddons-dados.XXXXXX")
trap 'rm -rf "$work" "$NUVIO_DADOS"' EXIT
# Os dados do teste ficam numa pasta temporaria (a regra de agenda.sh: um
# teste deste repositorio ja escreveu por cima dos dados reais do dono), e o
# teste aborta se dados_dir() nao for exatamente ela.
export NUVIO_DADOS
read -r -a sdlCflags <<< "$(pkg-config --cflags sdl2 SDL2_image SDL2_ttf)"
read -r -a sdlLibs <<< "$(pkg-config --libs sdl2 SDL2_image SDL2_ttf)"
base=(-O1 -g -Isrc "${sdlCflags[@]}"
      -Wno-deprecated-declarations -Wno-macro-redefined)
objects=()
for source in src/*.c src/dts/*.c; do
  # ordemaddons.c entra PELO TESTE (o modulo inteiro); experiencia.c, ajustes.c
  # e addonsui.c sao recompilados POR MODO (o estado do perfil, a tabela de
  # opcoes e a rota oficial de addons sao codigo guardado — o padrao do
  # essencial, do addons_manager e dos catalogos). jellyfin.c e registro.c
  # tambem: ajustes.c no modo Home chama as pontes de media e o console de
  # registro, que so existem sob NV_TPK_NUVIO_HOME. main.c nao roda em teste.
  # sync.c tambem: ajustes.c ligado chama os sync_visao_* (padrao do
  # addons_manager).
  case "$source" in src/main.c|src/experiencia.c|src/ordemaddons.c|src/ajustes.c|src/addonsui.c|src/jellyfin.c|src/registro.c|src/sync.c) continue;; esac
  object="$work/$(basename "$source" .c).o"
  cc "${base[@]}" -c "$source" -o "$object"
  objects+=("$object")
done
for modo in off on; do
  opt=()
  [ "$modo" = on ] && opt=(-DNV_TPK_NUVIO_HOME -DNV_TESTE_HOME)
  cc "${base[@]}" "${opt[@]}" -c src/ajustes.c -o "$work/ajustes-$modo.o"
  cc "${base[@]}" "${opt[@]}" -c src/experiencia.c -o "$work/experiencia-$modo.o"
  cc "${base[@]}" "${opt[@]}" -c src/addonsui.c -o "$work/addonsui-$modo.o"
  cc "${base[@]}" "${opt[@]}" -c src/jellyfin.c -o "$work/jellyfin-$modo.o"
  cc "${base[@]}" "${opt[@]}" -c src/registro.c -o "$work/registro-$modo.o"
  cc "${base[@]}" "${opt[@]}" -c src/sync.c -o "$work/sync-$modo.o"
  cc "${base[@]}" "${opt[@]}" -c tests/ordemaddons_nuvio.c -o "$work/test-$modo.o"
  cc "${objects[@]}" "$work/ajustes-$modo.o" "$work/experiencia-$modo.o" \
    "$work/addonsui-$modo.o" "$work/jellyfin-$modo.o" "$work/registro-$modo.o" "$work/sync-$modo.o" \
    "$work/test-$modo.o" \
    -o "$work/test-$modo" -lm -lz -lGL "${sdlLibs[@]}"
  echo "== ordemaddons flag=$modo"
  "$work/test-$modo"
done
