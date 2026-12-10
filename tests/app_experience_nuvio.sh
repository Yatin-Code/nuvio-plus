#!/bin/bash
# CHECKPOINT 11.2 — host checks for the profile-scoped experience/layout state,
# the official first-run route, and both blob edges in ajustes.c, both modes.
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-appexp.XXXXXX")
# Ambas as pastas temporarias saem com o teste, com sucesso ou com falha.
NUVIO_DADOS=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-appexp-dados.XXXXXX")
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
  # addonsui.c tambem e recompilado POR MODO (o desenho oficial da rota de
  # addons, no ajustes_ux_ilha.inc do 12.1, referencia os acessores dele sob a
  # flag — o padrao do addons_manager): o objeto flag-less nao resolve o link
  # do modo ligado.
  # registro.c e text.c tambem sao POR MODO: ajustes.c ligado chama
  # registro_abrir_console e os estilos EXP_* (tabela sob a flag no text.c)
  # vem pelo experiencia.c incluido pelo teste.
  case "$source" in src/main.c|src/experiencia.c|src/ajustes.c|src/addonsui.c|src/registro.c|src/text.c|src/jellyfin.c|src/sync.c) continue;; esac
  object="$work/$(basename "$source" .c).o"
  cc "${base[@]}" -c "$source" -o "$object"
  objects+=("$object")
done
for modo in off on; do
  opt=()
  [ "$modo" = on ] && opt=(-DNV_TPK_NUVIO_HOME -DNV_TESTE_HOME)
  # ajustes.c e recompilado POR MODO: as bordas do blob da experiencia sao
  # codigo guardado, e o teste tem de exercitar o do modo (o padrao do
  # clone01 — incluir o modulo — nao serve para o modulo da tabela inteira
  # de opcoes).
  cc "${base[@]}" "${opt[@]}" -c src/ajustes.c -o "$work/ajustes-$modo.o"
  cc "${base[@]}" "${opt[@]}" -c src/addonsui.c -o "$work/addonsui-$modo.o"
  cc "${base[@]}" "${opt[@]}" -c src/registro.c -o "$work/registro-$modo.o"
  cc "${base[@]}" "${opt[@]}" -c src/text.c -o "$work/text-$modo.o"
  # jellyfin_media_* e sync_visao_* so existem com a flag (o ajuste do
  # addons_manager): sem recompilar por modo o link ligado nao resolve.
  cc "${base[@]}" "${opt[@]}" -c src/jellyfin.c -o "$work/jellyfin-$modo.o"
  cc "${base[@]}" "${opt[@]}" -c src/sync.c -o "$work/sync-$modo.o"
  cc "${base[@]}" "${opt[@]}" -c tests/app_experience_nuvio.c -o "$work/test-$modo.o"
  cc "${objects[@]}" "$work/ajustes-$modo.o" "$work/addonsui-$modo.o" "$work/registro-$modo.o" "$work/text-$modo.o" "$work/jellyfin-$modo.o" "$work/sync-$modo.o" "$work/test-$modo.o" \
    -o "$work/test-$modo" -lm -lz -lGL "${sdlLibs[@]}"
  echo "== app_experience flag=$modo"
  "$work/test-$modo"
done
