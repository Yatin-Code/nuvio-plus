#!/bin/bash
# CHECKPOINT 12.1 — host checks para a rota `plugin` oficial de Add-ons: o
# painel, o overlay do QR, o refresh e as teclas, nos dois modos da flag.
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-addonsmgr.XXXXXX")
# Ambas as pastas temporarias saem com o teste, com sucesso ou com falha.
NUVIO_DADOS=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-addonsmgr-dados.XXXXXX")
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
  # addonsui.c e experiencia.c entram PELO TESTE (as estaticas of* e o modo);
  # ajustes.c e recompilado POR MODO (o desenho oficial da rota vive no
  # ajustes_ux_ilha.inc, codigo guardado). catalogos.c fica no laco e compila
  # VAZIO sem a flag — a prova de que o modulo novo nao preprocessa nada fora
  # do Nuvio Home.
  case "$source" in src/main.c|src/experiencia.c|src/addonsui.c|src/ajustes.c|src/jellyfin.c|src/registro.c|src/sync.c) continue;; esac
  object="$work/$(basename "$source" .c).o"
  cc "${base[@]}" -c "$source" -o "$object"
  objects+=("$object")
done
for modo in off on; do
  opt=()
  [ "$modo" = on ] && opt=(-DNV_TPK_NUVIO_HOME -DNV_TESTE_HOME)
  cc "${base[@]}" "${opt[@]}" -c src/ajustes.c -o "$work/ajustes-$modo.o"
  cc "${base[@]}" "${opt[@]}" -c tests/addons_manager_nuvio.c -o "$work/test-$modo.o"
  # jellyfin_media_* live under the flag (clone02Media in ajustes.c calls them
  # in the on build), so jellyfin.c is also recompiled per mode.
  cc "${base[@]}" "${opt[@]}" -c src/jellyfin.c -o "$work/jellyfin-$modo.o"
  cc "${base[@]}" "${opt[@]}" -c src/registro.c -o "$work/registro-$modo.o"
  # sync.c is per-mode too: ajustes.c calls the flag-only sync_visao_* in
  # the on build (same fix as source_nuvio.sh).
  cc "${base[@]}" "${opt[@]}" -c src/sync.c -o "$work/sync-$modo.o"
  cc "${objects[@]}" "$work/jellyfin-$modo.o" "$work/registro-$modo.o" "$work/sync-$modo.o" "$work/ajustes-$modo.o" "$work/test-$modo.o" \
    -o "$work/test-$modo" -lm -lz -lGL "${sdlLibs[@]}"
  echo "== addons_manager flag=$modo"
  "$work/test-$modo"
done
