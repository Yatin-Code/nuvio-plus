#!/bin/bash
# 05.5 — real SDL app dispatch for the player E/C panel shortcuts, flag off/on.
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-player-keys.XXXXXX")
trap 'rm -rf "$work"' EXIT
read -r -a sdlCflags <<< "$(pkg-config --cflags sdl2 SDL2_image SDL2_ttf)"
read -r -a sdlLibs <<< "$(pkg-config --libs sdl2 SDL2_image SDL2_ttf)"
base=(-O1 -g -Isrc -DNV_SHOT_HOOKS -DNV_LINUX_DESKTOP -DNV_TESTE_HOME
      "${sdlCflags[@]}" -Wno-deprecated-declarations -Wno-format-truncation)
objects=()
for source in src/*.c src/dts/*.c; do
  case "$source" in src/main.c|src/player.c|src/app.c|src/plrui.c) continue;; esac
  object="$work/$(basename "$source" .c).o"
  cc "${base[@]}" -c "$source" -o "$object"
  objects+=("$object")
done
for mode in off on; do
  opt=()
  [ "$mode" = on ] && opt=(-DNV_TPK_NUVIO_HOME)
  cc "${base[@]}" "${opt[@]}" -c src/plrui.c -o "$work/plrui-$mode.o"
  appopt=()
  [ "$mode" = on ] && appopt=(-DNV_TEST_PLAYER_PANEL_ROUTING)
  cc "${base[@]}" "${appopt[@]}" -c src/app.c -o "$work/app-$mode.o"
  cc "${base[@]}" "${opt[@]}" -c tests/player_episodes_streams_nuvio.c -o "$work/test-$mode.o"
  cc "${objects[@]}" "$work/plrui-$mode.o" "$work/app-$mode.o" "$work/test-$mode.o" -o "$work/test-$mode" \
    -lm -lz -lGL "${sdlLibs[@]}"
  echo "== player_episodes_streams_nuvio flag=$mode"
  NUVIO_DADOS="$work/dados-$mode" "$work/test-$mode"
done
