#!/bin/bash
# CHECKPOINT 14 — host checks para a tela "Reorder Home Catalogs"
# (catalogOrderScreen.js): a copia official, o modelo (colecoes com "N folders",
# catalogos com "Nome - Tipo", ocultas sem a coluna de reordenar), a sessao de
# reordenar com confirmacao e cancelamento exatos, o Enable/Disable pelo store
# nativo (fil_remover/fil_alternar) e a porta do Essential, nos dois modos.
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-catalogos.XXXXXX")
# Ambas as pastas temporarias saem com o teste, com sucesso ou com falha.
NUVIO_DADOS=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-catalogos-dados.XXXXXX")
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
  # catalogos.c entra PELO TESTE (o modulo inteiro); experiencia.c, ajustes.c
  # e addonsui.c sao recompilados POR MODO (o estado do perfil, a tabela de
  # opcoes e a rota oficial de addons sao codigo guardado — o padrao do
  # essencial e do addons_manager). main.c nao roda em teste.
  # jellyfin.c/sync.c/registro.c idem: as definicoes media_* / sync_visao_* /
  # registro_abrir_console que o clone02 de ajustes.c chama vivem sob
  # NV_TPK_NUVIO_HOME — compilados sem a flag, o link do modo on quebrava
  # (pre-existente em ca353eb). Por modo, como ajustes.c.
  case "$source" in src/main.c|src/experiencia.c|src/catalogos.c|src/ajustes.c|src/addonsui.c|src/jellyfin.c|src/sync.c|src/registro.c) continue;; esac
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
  cc "${base[@]}" "${opt[@]}" -c src/sync.c -o "$work/sync-$modo.o"
  cc "${base[@]}" "${opt[@]}" -c src/registro.c -o "$work/registro-$modo.o"
  cc "${base[@]}" "${opt[@]}" -c tests/catalogos_nuvio.c -o "$work/test-$modo.o"
  cc "${objects[@]}" "$work/ajustes-$modo.o" "$work/experiencia-$modo.o" \
    "$work/addonsui-$modo.o" "$work/jellyfin-$modo.o" "$work/sync-$modo.o" \
    "$work/registro-$modo.o" "$work/test-$modo.o" \
    -o "$work/test-$modo" -lm -lz -lGL "${sdlLibs[@]}"
  echo "== catalogos flag=$modo"
  "$work/test-$modo"
done
