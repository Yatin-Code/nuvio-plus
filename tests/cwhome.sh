#!/bin/bash
export TMPDIR="${TMPDIR:-/tmp}"
TMPDIR="${TMPDIR%/}"
# O menu de Continuar Assistindo / A seguir na Home (plano 02.12), sem tela.
#
#   bash tests/cwhome.sh
#
# Inclui src/home.c direto (como tests/cwremover_home.c) para exercitar o
# aperto longo do cartao e as acoes sem abrir janela. Com NV_TPK_NUVIO_HOME os
# caminhos do menu so existem nesse modo, e o MESMO par de defines vale para
# todos os objetos (ver tests/ctxhome.sh); por isso os modulos de dados,
# ajustes e servicos entram de verdade e so a plataforma (servidores, player,
# textura) fica no duple tests/cwhome_platform_stub.c.
set -eu
cd "$(dirname "$0")/.."
flags=()
if [ "${SANITIZE:-0}" = 1 ]; then flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer); fi
read -r -a sdlCflags <<< "$(pkg-config --cflags sdl2 SDL2_image SDL2_ttf)"
read -r -a sdlLibs <<< "$(pkg-config --libs sdl2 SDL2_image SDL2_ttf)"
ldflags=(-Wl,--gc-sections)
if [ "$(uname -s)" != Linux ]; then ldflags=(-Wl,-dead_strip); fi
dados=$(mktemp -d "${TMPDIR}/nuvio-cwhome.XXXXXX")
trap 'rm -rf "$dados"' EXIT
cc ${flags[@]+"${flags[@]}"} \
  src/catalogo.c src/progresso.c src/focus.c src/ajustes.c src/posterprov.c \
  src/redeurl.c src/colecoes.c src/js.c src/jsw.c src/metaprov.c src/catordem.c \
  src/fileiras.c src/artehero.c src/cwordem.c src/cwretido.c src/fonteregra.c \
  src/regexjs.c src/ajlog.c src/curadoria.c src/artereserva.c src/audiomemoria.c \
  src/dados.c src/debrid.c src/discord.c src/experiencia.c src/fontefalha.c \
  src/fontepref.c src/legmemoria.c src/linguas.c src/notasfontes.c src/p2p.c \
  src/seekr.c src/selospacote.c src/sessao.c \
  tests/cwhome.c tests/amigosfil_stub.c tests/home_boundary_stub.c \
  tests/cwhome_platform_stub.c \
  -Isrc -DNV_TPK_NUVIO_HOME -DNV_TESTE_HOME -DCURADORIA_TESTE \
  -o "${TMPDIR:-/tmp}/nuvio-cwhome-tests" -O1 -g \
  -ffunction-sections -fdata-sections "${ldflags[@]}" \
  -Wno-deprecated-declarations -Wno-macro-redefined -Wno-unused-function \
  "${sdlCflags[@]}" "${sdlLibs[@]}" -lm
NUVIO_DADOS="$dados" "${TMPDIR:-/tmp}/nuvio-cwhome-tests"
