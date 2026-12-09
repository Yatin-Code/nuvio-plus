#!/bin/bash
export TMPDIR="${TMPDIR:-/tmp}"
TMPDIR="${TMPDIR%/}"
# Regra da tela de escolha de perfil. NAO precisa de rede nem de SDL: o teste
# alimenta perfis.c com as respostas que o servidor manda, transcritas do
# contrato (PLANO-CONTA-SYNC, secao 1.5).
#
# Duas ETAPAS em dois processos: "o segundo arranque" e um estado que so o
# disco atravessa, e fabrica-lo dentro do primeiro processo provaria outra
# coisa.
#
#   bash tests/perfilsel.sh              regra (entra na suite)
#   bash tests/perfilsel.sh --capturas       variante A (216x324)
#   bash tests/perfilsel.sh --capturas-b     variante B (240x360)
#   bash tests/perfilsel.sh --capturas-compacto  fallback de pressão 20+18
set -eu
cd "$(dirname "$0")/.."

# AS CAPTURAS SAO OUTRO TESTE, e nao entram na suite: precisam de janela GL e de
# olho humano para julgar. Mesma regra de tests/episodios_shot.sh.
if [ "${1:-}" = --capturas ] || [ "${1:-}" = --capturas-b ] ||
   [ "${1:-}" = --capturas-compacto ]; then
  variante=${NUVIO_PERFILSEL_VARIANTE:-A}
  efeitos=${NUVIO_PERFILSEL_EFEITOS:-normal}
  [ "${1:-}" = --capturas-b ] && variante=B
  [ "${1:-}" = --capturas-compacto ] && efeitos=compacto
  fontes=()
  for f in src/*.c src/dts/*.c; do [ "$f" != src/main.c ] && fontes+=("$f"); done
  extra=()
  [ -n "${NUVIO_FLAG:-}" ] && extra+=(-DNV_TPK_NUVIO_HOME -DNV_TESTE_HOME)
  if [ "$(uname -s)" = Darwin ]; then
    cc "${fontes[@]}" tests/perfilsel_visual.c -DNV_PERFILSEL_TEST "${extra[@]}" -Isrc -o ${TMPDIR:-/tmp}/nuvio-perfilsel-shot \
      -O1 -g -I/opt/homebrew/include -I/opt/homebrew/include/SDL2 \
      -L/opt/homebrew/lib -lSDL2 -lSDL2_image -lSDL2_ttf -lz -framework OpenGL \
      -Wno-deprecated-declarations -Wno-macro-redefined
  else
    read -r -a sdlCflags <<< "$(pkg-config --cflags sdl2 SDL2_image SDL2_ttf)"
    read -r -a sdlLibs <<< "$(pkg-config --libs sdl2 SDL2_image SDL2_ttf)"
    cc "${fontes[@]}" tests/perfilsel_visual.c -DNV_PERFILSEL_TEST -DNV_LINUX_DESKTOP "${extra[@]}" -Isrc -o ${TMPDIR:-/tmp}/nuvio-perfilsel-shot \
      -O1 -g "${sdlCflags[@]}" -lm -lz -lGLESv2 "${sdlLibs[@]}" -pthread -ldl \
      -Wno-deprecated-declarations -Wno-macro-redefined
  fi
  D=$(mktemp -d); trap 'rm -rf "$D"' EXIT
  # NUVIO_DADOS, e NAO uma variavel inventada: e a unica que dados_iniciar()
  # respeita. O argumento de dados_iniciar e a pasta de ARTE, ultimo candidato
  # da fila — passar a pasta temporaria por ali nao desvia nada, e a escrita
  # cai em ~/.nuvio, os dados REAIS de quem roda o teste. Aconteceu.
  NUVIO_DADOS="$D" NUVIO_TESTE_DIR="$D" \
    NUVIO_PERFILSEL_VARIANTE="$variante" NUVIO_PERFILSEL_EFEITOS="$efeitos" \
    ${TMPDIR:-/tmp}/nuvio-perfilsel-shot
  exit 0
fi
flags=()
if [ "${SANITIZE:-0}" = 1 ]; then flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer); fi
# So perfis.c, js.c e jsw.c: a regra nao depende de SDL, de rede nem da tela, e
# linkar o app inteiro aqui tornaria o teste lento e fragil.
cc ${flags[@]+"${flags[@]}"} src/perfis.c src/js.c src/jsw.c tests/perfilsel.c \
  -Isrc -o ${TMPDIR:-/tmp}/nuvio-perfilsel-tests -O1 -g \
  -Wall -Wno-deprecated-declarations -Wno-macro-redefined
cc ${flags[@]+"${flags[@]}"} src/perfis.c src/js.c src/jsw.c tests/perfilsel.c \
  -DNV_TPK_NUVIO_HOME -Isrc -o ${TMPDIR:-/tmp}/nuvio-perfilsel-tests-clone -O1 -g \
  -Wall -Wno-deprecated-declarations -Wno-macro-redefined

DIR=$(mktemp -d); trap 'rm -rf "$DIR"' EXIT
NUVIO_TESTE_DIR="$DIR" ${TMPDIR:-/tmp}/nuvio-perfilsel-tests
NUVIO_TESTE_DIR="$DIR" ${TMPDIR:-/tmp}/nuvio-perfilsel-tests dois
NUVIO_TESTE_DIR="$DIR" ${TMPDIR:-/tmp}/nuvio-perfilsel-tests-clone
NUVIO_TESTE_DIR="$DIR" ${TMPDIR:-/tmp}/nuvio-perfilsel-tests-clone dois
# A rota de criar DEPOIS do "segundo arranque": ela grava no cache de disco e
# a etapa 2 le esse cache com 3 perfis fixos — na frente dela, o create
# estragaria a prova do cache (e um create e persistencia por natureza).
NUVIO_TESTE_DIR="$DIR" ${TMPDIR:-/tmp}/nuvio-perfilsel-tests-clone criar
echo "perfilsel: tudo ok"
