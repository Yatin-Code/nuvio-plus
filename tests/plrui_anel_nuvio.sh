#!/bin/bash
# Fase do arco oficial 1.4.9 (loadingIndicator.js) sem tela. Ver
# tests/plrui_anel_nuvio.c.
#
#   bash tests/plrui_anel_nuvio.sh
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d "${TMPDIR:-/tmp}/nuvio-giro.XXXXXX")
trap 'rm -rf "$work"' EXIT
read -r -a sdlCflags <<< "$(pkg-config --cflags sdl2 SDL2_image SDL2_ttf)"
# --gc-sections: so a fase sobrevive. plrui.c tambem tem o desenho (gfx, texto,
# ajustes); este teste e a conta, sem abrir tela nem ligar GL.
base=(-O1 -g -Isrc -DNV_TPK_NUVIO_HOME -ffunction-sections -fdata-sections "${sdlCflags[@]}")
cc "${base[@]}" -c src/plrui.c -o "$work/plrui.o"
cc "${base[@]}" -c tests/plrui_anel_nuvio.c -o "$work/test.o"
cc -Wl,--gc-sections "$work/plrui.o" "$work/test.o" -o "$work/test" -lm
"$work/test"
