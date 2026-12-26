#!/bin/bash
# Coverage-17 R14 / T350 / T352 native C regressions (offline, Linux).
#   bash tests/search182.sh
set -euo pipefail
cd "$(dirname "$0")/.."
work="$(mktemp -d "${TMPDIR:-/tmp}/nuvio-search182.XXXXXX")"
trap 'rm -rf "$work"' EXIT

flags=(-O0 -Isrc -DNV_TRAKT_CLIENT_ID='"chave-de-teste"'
  -Wno-deprecated-declarations -Wno-macro-redefined)
libs=()
if [ "$(uname -s)" = Darwin ]; then
  flags+=(-I/opt/homebrew/include -I/opt/homebrew/include/SDL2 -L/opt/homebrew/lib)
  libs=(-lSDL2 -lSDL2_image -lSDL2_ttf -lz -framework OpenGL)
else
  flags+=(-ffunction-sections -fdata-sections)
  read -r -a sdk_flags <<< "$(pkg-config --cflags sdl2 SDL2_image SDL2_ttf)"
  read -r -a sdk_libs <<< "$(pkg-config --libs sdl2 SDL2_image SDL2_ttf)"
  flags+=("${sdk_flags[@]}")
  libs=("${sdk_libs[@]}" -lz -lGL -Wl,--gc-sections -pthread -lm -ldl)
fi

# 1) buscasrec + buscanorm against reference-js/data/local/searchHistoryStore.js
mkdir -p "$work/rec" "$work/app"
cc "${flags[@]}" -DNV_TESTE tests/search182_recentes.c \
  src/buscasrec.c src/buscanorm.c src/dados.c -o "$work/search182_recentes" -pthread -lm
NUVIO_DADOS="$work/rec" "$work/search182_recentes"

# 2) busca.c state machine with discovery redirected to test stubs
redir=()
for f in desc_buscar desc_busca_n_alvos desc_busca_alvo_n desc_busca_alvo_item \
         desc_busca_alvo_titulo desc_busca_alvo_addon desc_busca_alvo_nuvio \
         desc_busca_n_fontes desc_busca_base_oculta desc_busca_n desc_busca_chegou \
         desc_buscando; do
  redir+=("-D$f=teste_$f")
done

mkdir -p "$work/obj"
cc -c src/busca.c -DNV_TESTE -DNV_BUSCA_TESTE "${redir[@]}" "${flags[@]}" -o "$work/busca.o"
for source in src/*.c src/dts/*.c; do
  case "$source" in src/main.c|src/busca.c) continue;; esac
  cc -c "$source" "${flags[@]}" -o "$work/obj/$(echo "$source" | tr / _).o" &
  while [ "$(jobs -rp | wc -l)" -ge 3 ]; do wait -n; done
done
wait

cc "${flags[@]}" -DNV_TESTE tests/search182_busca.c "$work"/obj/*.o "$work/busca.o" \
  -o "$work/search182_busca" "${libs[@]}"
NUVIO_DADOS="$work/app" SDL_AUDIODRIVER=dummy "$work/search182_busca"
