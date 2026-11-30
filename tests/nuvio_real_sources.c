// Real-data capture: loads the account's addons and renders the Sources sheet
// with the streams those addons actually answer for an IMDb id.
//   bash tests/nuvio_real_sources.sh <outdir> <resources-dir> <imdb> [title]
#include "catalogo.h"
#include "nvtmp.h"
#include "ajustes.h"
#include "gfx.h"
#include "text.h"
#include "tex_cache.h"
#include "streams.h"
#include "addons.h"
#include "ilha.h"
#include "badges.h"
#include "detail.h"
#include "layout.h"
#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { LW = 1920, LH = 1080 };
static Uint32 relogio = 100000;

static void salvar(const char *caminho) {
  unsigned char *q = malloc((size_t)LW * LH * 4);
  SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, LW, LH, 32, SDL_PIXELFORMAT_RGBA32);
  assert(q && s);
  glFinish();
  glReadPixels(0, 0, LW, LH, GL_RGBA, GL_UNSIGNED_BYTE, q);
  assert(glGetError() == GL_NO_ERROR);
  for (int y = 0; y < LH; y++)
    memcpy((unsigned char *)s->pixels + (size_t)y * s->pitch,
           q + (size_t)(LH - 1 - y) * LW * 4, (size_t)LW * 4);
  assert(IMG_SavePNG(s, caminho) == 0);
  SDL_FreeSurface(s); free(q);
  printf("capture: %s\n", caminho);
}

static void quadro(void) {
  relogio += 16;
  SDL_PumpEvents(); txt_novo_quadro(); tex_novo_quadro(); tex_bombear(16);
  if (detail_aberto()) detail_atualizar(1.f / 60, relogio);
  stream_folha_atualizar(1.f / 60, relogio);
  glViewport(0, 0, LW, LH);
  glClearColor(0.02f, 0.02f, 0.025f, 1); glClear(GL_COLOR_BUFFER_BIT);
  gfx_novo_quadro();
  gfx_cor((GfxRect){ 0, 0, LW, LH }, 0, .07f, .05f, .05f, 1);
  gfx_cor((GfxRect){ 0, 0, LW, 400 }, 0, .22f, .12f, .10f, 1);
  if (detail_aberto()) detail_desenhar(relogio);
  stream_folha_desenhar(relogio);
  ilha_relogio_visivel(!stream_folha_aberta());
  ilha_posicionar(1);
  ilha_desenhar(relogio);
}

int main(int argc, char **argv) {
  const char *pre = argc > 1 ? argv[1] : "/tmp/nuvio-real";
  const char *res = argc > 2 ? argv[2] : "deploy/app";
  const char *imdb = argc > 3 ? argv[3] : "tt0111161";
  const char *titulo = argc > 4 ? argv[4] : "The Shawshank Redemption";

  SDL_SetHint("SDL_MAC_BACKGROUND_APP", "1");
  assert(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) == 0);
  IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
  SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8);
  SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8);
  SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);
  SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 8);
  SDL_Window *win = SDL_CreateWindow("Nuvio: real sources", 0, 0, LW, LH,
                                     SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
  assert(win);
  SDL_GLContext gl = SDL_GL_CreateContext(win); assert(gl); SDL_GL_SetSwapInterval(0);
  glViewport(0, 0, LW, LH); gfx_tamanho_alvo(LW, LH); assert(gfx_iniciar());
  assert(txt_iniciar(res, 1)); tex_iniciar(64);
  gfx_icones_dir(res);
  badges_carregar(res);
  { char caminho[700]; FILE *f;
    snprintf(caminho, sizeof caminho, "%s/ajustes.txt", getenv("NUVIO_DADOS"));
    f = fopen(caminho, "w"); assert(f);
    fprintf(f, "idioma 1\nselected_theme 2\nrelogioTelaLocal 0\n");
    fclose(f);
    ajustes_dir(getenv("NUVIO_DADOS")); }
  ajustes_iniciar();

  { char art[800]; snprintf(art, sizeof art, "%s/art", res);
    printf("addons: %d carregados de %s\n", addons_carregar(art), art); }
  printf("addons na lista: %d\n", addons_n());

  { CatItem c = {0};
    snprintf(c.titulo, sizeof c.titulo, "%s", titulo);
    snprintf(c.tipo, sizeof c.tipo, "movie");
    snprintf(c.meta, sizeof c.meta, "1994 · Drama");
    snprintf(c.sinopse, sizeof c.sinopse,
             "Two imprisoned men bond over a number of years, finding solace and eventual redemption.");
    snprintf(c.backdrop, sizeof c.backdrop, "%s/poster/00.jpg", res);
    cat_definir(&c, 1);
    HomeItem hi = { .indice = 0, .rect = {0, 0, LW, LH}, .titulo = c.titulo,
                    .genero = c.genero, .meta = c.meta };
    detail_abrir(&hi);
  }

  stream_definir_alvo(imdb);
  printf("buscando fontes de %s...\n", imdb); fflush(stdout);
  addons_buscar(imdb, "movie");
  for (int t = 0; t < 1200; t++) {           // ate 120 s
    if (addons_estado() != ADD_BUSCANDO) break;
    SDL_Delay(100);
  }
  printf("estado %d, fontes %d\n", (int)addons_estado(), stream_n());
  for (int i = 0; i < stream_n() && i < 12; i++) {
    const Stream *s = stream_item(i);
    printf("  [%02d] %-22s | %-52.52s | %s\n", i, s->provedor, s->rotulo, s->descricao);
  }
  fflush(stdout);
  assert(stream_n() > 0);

  stream_folha_nome(titulo);
  stream_folha_contexto("The Shawshank Redemption");
  stream_folha_abrir();
  printf("folha aberta=%d entradas=%d\n", stream_folha_aberta(), stream_n());
  for (int i = 0; i < 90; i++) quadro();
  { char caminho[800]; snprintf(caminho, sizeof caminho, "%s-real-sources.png", pre);
    salvar(caminho); }
  printf("PASS: real sources sheet, %d entries\n", stream_n());
  addons_encerrar();
  return 0;
}
