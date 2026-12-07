#!/bin/bash
# Focused host route test for the Settings Addons row (flag off/on).
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-settings-addons.XXXXXX")
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/data"
export NUVIO_DADOS="$work/data"
read -r -a sdlCflags <<< "$(pkg-config --cflags sdl2 SDL2_image SDL2_ttf)"
read -r -a sdlLibs <<< "$(pkg-config --libs sdl2 SDL2_image SDL2_ttf)"
flags=(-O1 -g -Isrc "${sdlCflags[@]}" -DNV_LINUX_DESKTOP -DNV_TESTE_HOME -Wno-deprecated-declarations -Wno-macro-redefined)

# The existing app.c route is the production adapter for this one-shot signal.
grep -Fq 'if (tela == TELA_AJUSTES && ajustes_pediu_addons()) {' src/app.c
grep -Fq 'addonsui_abrir();' src/app.c
grep -Fq 'trocarTela(TELA_ADDONS);' src/app.c
grep -Fq 'ajustes_voltar_de_lista(0);' src/app.c

for mode in off on; do
  mode_flags=()
  [ "$mode" = on ] && mode_flags=(-DNV_TPK_NUVIO_HOME)
  mode_dir="$work/$mode"
  mkdir -p "$mode_dir"
  objects=()
  cache_var="NUVIO_SETTINGS_OBJECT_DIR_${mode^^}"
  cache_dir="${!cache_var:-}"
  if [ -n "$cache_dir" ]; then
    if [ ! -d "$cache_dir" ]; then
      echo "$cache_var must name a fresh same-flag object directory" >&2
      exit 2
    fi
    for object in "$cache_dir"/*.o "$cache_dir"/dts/*.o; do
      [ -e "$object" ] || continue
      case "$(basename "$object")" in ajustes.o|main.o|test*.o) continue ;; esac
      objects+=("$object")
    done
  else
    for source in src/*.c src/dts/*.c; do
      case "$source" in src/main.c|src/ajustes.c) continue;; esac
      object="$mode_dir/$(basename "$source" .c).o"
      cc "${flags[@]}" "${mode_flags[@]}" -c "$source" -o "$object"
      objects+=("$object")
    done
  fi
  cc "${flags[@]}" "${mode_flags[@]}" -DNV_TESTE_HOME tests/settings_addons_entry_nuvio.c -o "$mode_dir/test.o" -c
  cc "${objects[@]}" "$mode_dir/test.o" -o "$mode_dir/test" -lm -lz -lGL "${sdlLibs[@]}"
  echo "== settings Addons entry flag=$mode"
  "$mode_dir/test"
done
