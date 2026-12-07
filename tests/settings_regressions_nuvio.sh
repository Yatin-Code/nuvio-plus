#!/bin/bash
# Build one fresh, flag-matched host object cache, then run Settings regressions sequentially.
set -euo pipefail
unset LD_LIBRARY_PATH
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-settings-regressions.XXXXXX")
trap 'rm -rf "$work"' EXIT
read -r -a sdlCflags <<< "$(pkg-config --cflags sdl2 SDL2_image SDL2_ttf)"
flags=(-O1 -g -Isrc "${sdlCflags[@]}" -DNV_LINUX_DESKTOP -DNV_TESTE_HOME -Wno-deprecated-declarations -Wno-macro-redefined)

for mode in off on; do
  mode_flags=()
  [ "$mode" = on ] && mode_flags=(-DNV_TPK_NUVIO_HOME)
  mode_dir="$work/$mode"
  mkdir -p "$mode_dir"
  for source in src/*.c src/dts/*.c; do
    case "$source" in src/main.c|src/ajustes.c) continue;; esac
    object="$mode_dir/$(basename "$source" .c).o"
    cc "${flags[@]}" "${mode_flags[@]}" -c "$source" -o "$object"
  done
done

export NUVIO_SETTINGS_OBJECT_DIR_OFF="$work/off"
export NUVIO_SETTINGS_OBJECT_DIR_ON="$work/on"
for suite in custom media_servers shell addons_entry; do
  printf '== Settings %s regression (fresh off/on object cache) ==\n' "$suite"
  env -u LD_LIBRARY_PATH bash "tests/settings_${suite}_nuvio.sh"
done
