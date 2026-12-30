#!/bin/bash
# One offline app-profile integration test; other providers are link-wrapped.
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-mdb-perfil.XXXXXX")
trap 'rm -rf "$work"' EXIT
read -r -a sdlCflags <<< "$(pkg-config --cflags sdl2 SDL2_image SDL2_ttf)"
read -r -a sdlLibs <<< "$(pkg-config --libs sdl2 SDL2_image SDL2_ttf)"
base=(-O1 -g -Isrc -DNV_TPK_NUVIO_HOME -DNV_TESTE_HOME "${sdlCflags[@]}" -Wno-deprecated-declarations -Wno-macro-redefined)
if [ "${SANITIZE:-0}" = 1 ]; then base+=(-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all); fi
objects=()
for source in src/*.c src/dts/*.c; do
  case "$source" in src/main.c|src/app.c) continue;; esac
  object="$work/$(basename "$source" .c).o"
  cc "${base[@]}" -c "$source" -o "$object"
  objects+=("$object")
done
wraps=(perfis_ativo salvos_n addons_abrir_sessao trakt_abrir_sessao simkl_abrir_sessao traktauth_trocar_perfil simklauth_trocar_perfil col_esquecer_perfil desc_esperar_conta sync_abrir_sessao cat_cache_substituido cat_ler_cache debrid_abrir_sessao ajustes_provedores_abrir_sessao salvos_perfil salvos_aplicar_catalogo lst_abrir_sessao agenda_iniciar atividade_iniciar experiencia_perfil_carregar recomenda_abrir_sessao biblioteca_abrir_sessao guia_abrir_sessao avisos_abrir_sessao home_abrir_sessao menu_definir_destino ilhasinais_perfil_trocado enquete_perfil_trocado)
link=(); for name in "${wraps[@]}"; do link+=("-Wl,--wrap=$name"); done
cc "${base[@]}" tests/mdblist_perfil_app.c -o "$work/teste-perfil" "${objects[@]}" "${link[@]}" -lm -lz -lGL "${sdlLibs[@]}"
"$work/teste-perfil"
