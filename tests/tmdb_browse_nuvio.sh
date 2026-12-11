#!/bin/bash
# Checkpoint 21: a rota "TMDB Entity Browse" pelo ponto de entrada normal.
#   bash tests/tmdb_browse_nuvio.sh
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-tmdb-browse.XXXXXX")
trap 'rm -rf "$work"' EXIT
if [ "$(uname -s)" = Linux ]; then
  read -r -a sdlFlags <<< "$(pkg-config --cflags --libs sdl2 SDL2_image SDL2_ttf)"
  glFlags=(-lGL)
else
  sdlFlags=(-I/opt/homebrew/include -I/opt/homebrew/include/SDL2 -L/opt/homebrew/lib -lSDL2 -lSDL2_image -lSDL2_ttf)
  glFlags=(-framework OpenGL)
fi
flags=(-O1 -g -Isrc "${sdlFlags[@]}" -Wno-deprecated-declarations -Wno-macro-redefined -DNV_LINUX_DESKTOP)
# Same offline descoberta stub the existing detail tests use.
cc "${flags[@]}" -Drede_baixar=buscar_fixture -c src/descoberta.c -o "$work/descoberta.o"
objects=("$work/descoberta.o")
for source in src/*.c src/dts/*.c; do
  # tex_cache.c: tex_obter_ajustada (poster chain) e so da flag; compilar por
  # modo como pessoa/tmdb_browse, senao o objeto comum nao tem o simbolo.
  case "$source" in src/main.c|src/detail.c|src/descoberta.c|src/pessoa.c|src/tmdb_browse.c|src/tmdb_browse_router.c|src/tex_cache.c) continue;; esac
  object="$work/$(basename "$source" .c).o"
  cc "${flags[@]}" -c "$source" -o "$object"
  objects+=("$object")
done
for modo in off on; do
  opt=()
  [ "$modo" = on ] && opt=(-DNV_TPK_NUVIO_HOME)
  cc "${flags[@]}" "${opt[@]}" -c src/tex_cache.c -o "$work/tex-$modo.o"
  cc "${flags[@]}" "${opt[@]}" -c src/pessoa.c -o "$work/pessoa-$modo.o"
  # A tela inteira vive sob a flag: compilar por modo, nao no lote comum.
  if [ "$modo" = on ]; then
    cc "${flags[@]}" "${opt[@]}" -Dsalvos_tem=fx_salvos_tem -c src/tmdb_browse.c -o "$work/tmdb-$modo.o"
  else
    cc "${flags[@]}" "${opt[@]}" -c src/tmdb_browse.c -o "$work/tmdb-$modo.o"
  fi
  cc "${flags[@]}" "${opt[@]}" -c tests/tmdb_browse_nuvio.c -o "$work/test-$modo.o"
  if [ "$modo" = on ]; then
    # O roteador fala com a rede e com o funil do TMDB: na compilacao dele os
    # tres viram fixtures, e o pedido de detalhe e capturado.
    cc "${flags[@]}" "${opt[@]}" \
      -Drede_baixar=fx_rede -Ddesc_chave_tmdb=fx_chave -Ddesc_tmdb_idioma=fx_idioma \
      -Ddesc_pedir_titulo_tmdb=fx_cap_tmdb -Dsalvos_definir=fx_salvos_definir \
      -Dsalvos_tem=fx_salvos_tem -Dvisto_destinos=fx_visto_destinos \
      -Dcontapend_gesto=fx_contapend_gesto -Dcontapend_chutar=fx_contapend_chutar \
      -Dcat_historico_definir_id=fx_cat_historico_definir_id \
      -Dcat_historico_estado_id=fx_cat_historico_estado_id \
      -c src/tmdb_browse_router.c -o "$work/router-$modo.o"
  else
    cc "${flags[@]}" -c src/tmdb_browse_router.c -o "$work/router-$modo.o"
  fi
  cc "${objects[@]}" "$work/tex-$modo.o" "$work/tmdb-$modo.o" "$work/pessoa-$modo.o" "$work/router-$modo.o" "$work/test-$modo.o" \
    -o "$work/test-$modo" -lm -lz "${glFlags[@]}" "${sdlFlags[@]}"
  echo "== tmdb_browse flag=$modo"
  "$work/test-$modo"
done
