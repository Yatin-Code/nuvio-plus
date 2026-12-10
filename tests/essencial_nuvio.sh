#!/bin/bash
# CHECKPOINT 13 — host checks para a tela de setup inicial de addons do
# Essential (essentialAddonSetupScreen.js): a copia official, as teclas e os
# dois destinos do finish, nos dois modos da flag.
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-essencial.XXXXXX")
# Ambas as pastas temporarias saem com o teste, com sucesso ou com falha.
NUVIO_DADOS=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-essencial-dados.XXXXXX")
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
  # essencial.c entra PELO TESTE (o modulo inteiro); experiencia.c, ajustes.c,
  # addonsui.c e registro.c sao recompilados POR MODO (o estado do perfil, a
  # tabela de opcoes, a rota oficial de addons e o painel de registro sao codigo
  # guardado — o padrao do app_experience e do addons_manager: o desenho oficial
  # da ilha referencia os acessores do addonsui); main.c nao roda em teste.
  # text.c tambem e POR MODO: os estilos EXP_* moram sob a flag na tabela.
  case "$source" in src/main.c|src/experiencia.c|src/essencial.c|src/ajustes.c|src/addonsui.c|src/registro.c|src/jellyfin.c|src/text.c|src/sync.c) continue;; esac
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
  cc "${base[@]}" "${opt[@]}" -c src/registro.c -o "$work/registro-$modo.o"
  cc "${base[@]}" "${opt[@]}" -c src/jellyfin.c -o "$work/jellyfin-$modo.o"
  cc "${base[@]}" "${opt[@]}" -c src/text.c -o "$work/text-$modo.o"
  cc "${base[@]}" "${opt[@]}" -c src/sync.c -o "$work/sync-$modo.o"
  cc "${base[@]}" "${opt[@]}" -c tests/essencial_nuvio.c -o "$work/test-$modo.o"
  cc "${objects[@]}" "$work/ajustes-$modo.o" "$work/experiencia-$modo.o" \
    "$work/addonsui-$modo.o" "$work/registro-$modo.o" \
    "$work/jellyfin-$modo.o" "$work/text-$modo.o" "$work/sync-$modo.o" "$work/test-$modo.o" \
    -o "$work/test-$modo" -lm -lz -lGL "${sdlLibs[@]}"
  echo "== essencial flag=$modo"
  "$work/test-$modo"
done
