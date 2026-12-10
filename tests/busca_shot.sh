#!/bin/bash
export TMPDIR="${TMPDIR:-/tmp}"
TMPDIR="${TMPDIR%/}"
# Capturas da Busca para revisao visual. A compilacao exclui novidades1312.c
# porque o pacote de trabalho atual tem esse arquivo em edicao por outro agente;
# os simbolos da tela ficam neutros neste harness e nenhuma fonte e revertida.
set -eu
cd "$(dirname "$0")/.."
saida="${1:-${TMPDIR:-/tmp}/nuvio-busca}"
tmp="$(mktemp -d "${TMPDIR:-/tmp}/nuvio-busca-shot-XXXXXX")"
trap 'rm -rf "$tmp"' EXIT
sources=()
for source in src/*.c src/dts/*.c; do
  [ "$source" = "src/main.c" ] && continue
  [ "$source" = "src/novidades1312.c" ] && continue
  sources+=("$source")
done
extra=()
if [ -n "${NUVIO_FLAG:-}" ]; then extra+=(-DNV_TPK_NUVIO_HOME -DNV_TESTE_HOME); fi
if [ "$(uname -s)" = Linux ]; then
  # Linux host, offscreen como tests/colecoesui_shot.sh; NUVIO_FLAG=1 liga a
  # branch de paridade (mesmo nome que tests/detalhe_glass_shot.sh).
  export SDL_VIDEODRIVER="${SDL_VIDEODRIVER:-offscreen}" LIBGL_ALWAYS_SOFTWARE="${LIBGL_ALWAYS_SOFTWARE:-1}"
  cc "${sources[@]}" tests/busca_shot.c -x c - -Isrc -o "$tmp/shot" \
    -DNV_TRAKT_CLIENT_ID='"chave-de-teste"' -O1 -g -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=0 -DNV_LINUX_DESKTOP "${extra[@]}" \
    $(pkg-config --cflags sdl2 SDL2_image SDL2_ttf) \
    -lGLESv2 $(pkg-config --libs sdl2 SDL2_image SDL2_ttf) -lz -pthread -lm \
    -Wno-deprecated-declarations -Wno-macro-redefined <<'EOF'
int novidades1312_aberto(void) { return 0; }
int novidades1312_primeira_vez(void) { return 0; }
void novidades1312_atualizar(float dt, unsigned int agora) { (void)dt; (void)agora; }
void novidades1312_desenhar(unsigned int agora) { (void)agora; }
void novidades1312_evento(const void *e) { (void)e; }
EOF
else
cc "${sources[@]}" tests/busca_shot.c -x c - -Isrc -o "$tmp/shot" \
  -DNV_TRAKT_CLIENT_ID='"chave-de-teste"' -O1 -g "${extra[@]}" \
  -I/opt/homebrew/include -I/opt/homebrew/include/SDL2 -L/opt/homebrew/lib \
  -lSDL2 -lSDL2_image -lSDL2_ttf -lz -framework OpenGL \
  -Wno-deprecated-declarations -Wno-macro-redefined <<'EOF'
int novidades1312_aberto(void) { return 0; }
int novidades1312_primeira_vez(void) { return 0; }
void novidades1312_atualizar(float dt, unsigned int agora) { (void)dt; (void)agora; }
void novidades1312_desenhar(unsigned int agora) { (void)agora; }
void novidades1312_evento(const void *e) { (void)e; }
EOF
fi
dados="$(mktemp -d "${TMPDIR:-/tmp}/nuvio-busca-dados-XXXXXX")"
status=0
NUVIO_DADOS="$dados" "$tmp/shot" "$saida" || status=$?
# JPEG de 1400 px para olhar: o BMP de 1920x1080 tem 8 MB e nao abre em todo
# visualizador. So no Mac (sips).
if command -v sips >/dev/null 2>&1; then
  for b in "$saida"-*.bmp; do
    sips -s format jpeg -Z 1400 "$b" --out "${b%.bmp}.jpg" >/dev/null
  done
fi
# Linux: PNG ao lado do BMP (mesma leitura lado a lado), se ffmpeg existir.
if [ "$(uname -s)" = Linux ] && command -v ffmpeg >/dev/null 2>&1; then
  for b in "$saida"-*.bmp; do
    ffmpeg -y -v error -i "$b" "${b%.bmp}.png"
  done
fi
exit "$status"
