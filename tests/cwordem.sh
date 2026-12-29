#!/bin/bash
export TMPDIR="${TMPDIR:-/tmp}"
TMPDIR="${TMPDIR%/}"
# A Ordenacao de "Continuar assistindo" faz efeito (issue #127).
#
#   bash tests/cwordem.sh
#
# Tres binarios, pelo mesmo motivo de tests/cwremover.sh (descoberta.c e home.c
# nao cabem no mesmo #include):
#   tests/cwordem.c       — a regra pura (src/cwordem.c): ordem por modo,
#                           estreias, conjunto de futuros;
#   tests/cwordem_desc.c  — montarContinuar com um "Trakt" falso: a ordem que
#                           sai em cada modo e o showUnairedNextUp;
#   tests/cwordem_home.c tests/amigosfil_stub.c  — a HOME parte a retomada e poe "Proximos episodios"
#                           logo abaixo dela so em "Separar futuros".
set -eu
cd "$(dirname "$0")/.."
flags=()
if [ "${SANITIZE:-0}" = 1 ]; then flags+=(-fsanitize=address,undefined -fno-omit-frame-pointer); fi
# O -dead_strip e de macOS; o Linux usa --gc-sections com as mesmas secoes.
# Os caminhos do SDL2 vem do pkg-config no Linux e do Homebrew no macOS.
ldflags=()
if [ "$(uname -s)" = Linux ]; then
  sdlInc=$(pkg-config --cflags sdl2 SDL2_image SDL2_ttf 2>/dev/null || true)
  sdlLib="$(pkg-config --libs sdl2 SDL2_image SDL2_ttf 2>/dev/null || true) -lm"
  ldflags+=(-Wl,--gc-sections)
else
  sdlInc="-I/opt/homebrew/include -I/opt/homebrew/include/SDL2"
  sdlLib="-L/opt/homebrew/lib -lSDL2"
  ldflags+=(-Wl,-dead_strip)
fi
out=${TMPDIR:-/tmp}
cc ${flags[@]+"${flags[@]}"} src/cwordem.c src/cwretido.c tests/cwordem.c -Isrc \
  -o "$out/nuvio-cwordem-tests" -O1 -g -Wall -Wextra
"$out/nuvio-cwordem-tests"
cc ${flags[@]+"${flags[@]}"} src/catalogo.c src/progresso.c src/cwordem.c src/cwretido.c tests/cwordem_desc.c \
  src/cotacat.c src/js.c src/metaprov.c src/colecoes.c src/redeurl.c src/catordem.c \
  -Isrc ${sdlInc} \
  -o "$out/nuvio-cwordem-desc-tests" -O1 -g -lpthread \
  -Wall -Wno-deprecated-declarations -Wno-macro-redefined -Wno-unused-function
"$out/nuvio-cwordem-desc-tests"
if [ "$(uname -s)" = Darwin ]; then
  cc ${flags[@]+"${flags[@]}"} ${ldflags[@]+"${ldflags[@]}"} src/catalogo.c src/progresso.c src/focus.c src/ajustes.c src/ajlog.c src/posterprov.c src/redeurl.c src/colecoes.c \
    src/js.c src/metaprov.c src/catordem.c src/fileiras.c src/artehero.c src/cwordem.c src/cwretido.c src/fonteregra.c src/regexjs.c src/curadoria.c tests/cwordem_home.c tests/amigosfil_stub.c \
    -Isrc -DCURADORIA_TESTE -o "$out/nuvio-cwordem-home-tests" -O1 -g -ffunction-sections -fdata-sections \
    ${sdlInc} ${sdlLib} -Wno-deprecated-declarations -Wno-macro-redefined
  "$out/nuvio-cwordem-home-tests"
else
  # A HOME parte a fileira no Mac; no Linux o link do home.c puxa dezenas de
  # modulos que este harness nao traz (dados, gfx, player, debrid...).
  echo "cwordem: home split pulado no Linux (harness macOS)"
fi
echo "cwordem: tudo ok"
