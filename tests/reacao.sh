#!/bin/bash
export TMPDIR="${TMPDIR:-/tmp}"
TMPDIR="${TMPDIR%/}"
# "O que achou?" nos creditos e a fila de atividade do Social.
#
#   bash tests/reacao.sh
#
# Duas builds: COM servico (NV_REC_URL de mentira, ATIV_SEM_FIO para nenhum
# POST sair — a fila fica para o teste ler) e SEM servico (o pacote que o dono
# publica sem URL: nada entra na fila).
#
# NUVIO_DADOS aponta para uma pasta temporaria, e o teste se recusa a rodar se
# dados_dir() nao for ela: ele grava reacoes e a fila de atividade.
set -eu
cd "$(dirname "$0")/.."

sources=()
for source in src/*.c src/dts/*.c; do
  [ "$source" = src/main.c ] && continue
  sources+=("$source")
done

sdlCflags=()
pkg-config --cflags sdl2 SDL2_image SDL2_ttf >/dev/null 2>&1 &&
  read -r -a sdlCflags <<< "$(pkg-config --cflags sdl2 SDL2_image SDL2_ttf)"
# macOS segue com os caminhos do Homebrew e o OpenGL do sistema; no Linux o
# pacote de desenvolvimento do SDL2 e o -lGL do propio sistema (mesma receita
# de home43.sh), para a suíte rodar nas duas bancadas.
sdlLibs=(-lSDL2 -lSDL2_image -lSDL2_ttf -lz)
extra=()
if [[ "$(uname -s)" == Darwin ]]; then
  sdlCflags+=(-I/opt/homebrew/include -I/opt/homebrew/include/SDL2)
  sdlLibs=(-L/opt/homebrew/lib "${sdlLibs[@]}" -framework OpenGL)
else
  extra+=(-DNV_LINUX_DESKTOP)
    sdlLibs+=(-lGL -lm)
fi

san=()
if [ "${SANITIZE:-0}" = 1 ]; then
  san+=(-fsanitize=address,undefined -fno-omit-frame-pointer)
fi

compila() { # binario; defines e link extras vem dos vetores defines/linkExtra
  cc "${sources[@]}" tests/reacao.c -Isrc -o "$1" \
    -O1 -g -DATIV_SEM_FIO "${sdlCflags[@]}" ${defines[@]+"${defines[@]}"} \
    ${extra[@]+"${extra[@]}"} ${linkExtra[@]+"${linkExtra[@]}"} "${sdlLibs[@]}" ${san[@]+"${san[@]}"} \
    -Wno-deprecated-declarations -Wno-macro-redefined
}

roda() { # binario
  NUVIO_DADOS=$(mktemp -d ${TMPDIR:-/tmp}/nuvio-reacao-dados.XXXXXX)
  export NUVIO_DADOS
  "$1"; local r=$?
  rm -rf "$NUVIO_DADOS"
  return $r
}

defines=(-DNV_REC_URL='"http://127.0.0.1:9"'); linkExtra=()
compila ${TMPDIR:-/tmp}/nuvio-reacao-tests
roda ${TMPDIR:-/tmp}/nuvio-reacao-tests
defines=(-DNV_REC_URL='"http://127.0.0.1:9"' -DREACAO_MDBLIST_TESTE)
linkExtra=(-Wl,--wrap=mdblistrede_postar -Wl,--wrap=mdblistauth_escopo -Wl,--wrap=ajustes_ratings_fonte)
compila ${TMPDIR:-/tmp}/nuvio-reacao-tests
roda ${TMPDIR:-/tmp}/nuvio-reacao-tests
defines=(); linkExtra=()
compila ${TMPDIR:-/tmp}/nuvio-reacao-tests-sem-url
roda ${TMPDIR:-/tmp}/nuvio-reacao-tests-sem-url
rm -f ${TMPDIR:-/tmp}/nuvio-reacao-tests ${TMPDIR:-/tmp}/nuvio-reacao-tests-sem-url
rm -rf ${TMPDIR:-/tmp}/nuvio-reacao-tests.dSYM ${TMPDIR:-/tmp}/nuvio-reacao-tests-sem-url.dSYM
