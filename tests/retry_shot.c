// Flag-on captures of the per-screen error/retry frames (PARITY-PLAN:969).
//   bash tests/retry_shot.sh <output-directory>
// Screens driven through their public entry points with the network stubbed
// to fail where the screen allows it:
//   tmdb-browse-erro  tmdb_browse_abrir + tmdb_browse_erro_carregar
//   pessoa-erro       detail_abrir + detail_mostrar_pessoa, pessoa.c compiled
//                     with rede_baixar -> fx_rede_null (always NULL)
//   pessoa-filmo + pessoa-bio-expandida  same entry, fxPessoaBio answers a
//                     long biography; collapsed frame (count badge), then
//                     Up/Up/OK expands it (step 20 hint frame)
//   home-vazio        homevazio_desenhar (the no-catalog Home panel)
// The streams failed-request panel is captured by fontes_cabecalho_shot.
// Not in the suite (*_shot.sh): needs a GL window and a human eye.
#include "catalogo.h"
#include "nvtmp.h"
#include "gfx.h"
#include "text.h"
#include "tex_cache.h"
#include "ajustes.h"
#include "tmdb_browse.h"
#include "detail.h"
#include "descoberta.h"
#include "pessoa.h"
#include "homevazio.h"
#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Stub for pessoa.c only (renamed at compile time by retry_shot.sh):
// every TMDB answer fails, so pessoa_falhou() rises like on a dead network,
// unless fxPessoaBio is set (expanded-biography scene), when the person
// request answers with a long biography and movie+tv credits.
static int fxPessoaBio;
char *fx_rede_null(const char *url, int segundos) {
  (void)segundos;
  if (fxPessoaBio && strstr(url, "/person/")) {
    static const char frase[] =
      "Sample Actor built a long career across stage and screen, "
      "collecting memorable roles in drama and comedy alike. ";
    static char json[4096];
    char *p = json;
    p += sprintf(p, "{\"name\":\"Sample Actor\",\"birthday\":\"1980-01-01\","
                    "\"place_of_birth\":\"Sample City\","
                    "\"known_for_department\":\"Acting\",\"biography\":\"");
    for (int i = 0; i < 9; i++) p += sprintf(p, "%s", frase);
    // poster_path present: the official credit mapper drops poster-less
    // credits (personCredits.js). The paths do not resolve in the harness
    // (stub rede answers only /person/), so both sides draw grey cards.
    p += sprintf(p, "\",\"combined_credits\":{\"cast\":["
                    "{\"id\":11,\"title\":\"Sample Film\",\"media_type\":\"movie\","
                    "\"release_date\":\"2001-01-01\",\"popularity\":9,"
                    "\"poster_path\":\"/p11.jpg\",\"backdrop_path\":\"/b11.jpg\"},"
                    "{\"id\":22,\"name\":\"Sample Series\",\"media_type\":\"tv\","
                    "\"first_air_date\":\"2002-01-01\",\"popularity\":8,"
                    "\"poster_path\":\"/p22.jpg\",\"backdrop_path\":\"/b22.jpg\"}"
                    "]}}");
    (void)p;
    return strdup(json);
  }
  (void)url;
  return NULL;
}

static SDL_Window *janela;

static void salvar(const char *nome) {
  unsigned char *pix = malloc(1920 * 1080 * 4);
  SDL_Surface *s;
  int y;
  assert(pix);
  glReadPixels(0, 0, 1920, 1080, GL_RGBA, GL_UNSIGNED_BYTE, pix);
  s = SDL_CreateRGBSurfaceWithFormat(0, 1920, 1080, 32, SDL_PIXELFORMAT_RGBA32);
  assert(s);
  for (y = 0; y < 1080; y++)
    memcpy((char *)s->pixels + y * s->pitch, pix + (1079 - y) * 1920 * 4, 1920 * 4);
  assert(IMG_SavePNG(s, nome) == 0);
  SDL_FreeSurface(s); free(pix);
  printf("captura: %s\n", nome);
}

static void fundo(void) {
  glClearColor(0.051f, 0.051f, 0.051f, 1.0f);   // official --bg-color #0d0d0d
  glClear(GL_COLOR_BUFFER_BIT);
  gfx_cor((GfxRect){0, 0, 1920, 1080}, 0, 0.051f, 0.051f, 0.051f, 1.0f);
}

static void tecla(void (*evento)(const SDL_Event *), SDL_Keycode k) {
  SDL_Event e = {0};
  e.type = SDL_KEYDOWN; e.key.keysym.sym = k;
  evento(&e);
  e.type = SDL_KEYUP; e.key.keysym.sym = k;
  evento(&e);
}

static void capturaTmdb(const char *saida) {
  TmdbBrowseParams p;
  char nome[600];
  int i;
  memset(&p, 0, sizeof p);
  snprintf(p.tipoEntidade, sizeof p.tipoEntidade, "%s", "company");
  snprintf(p.idEntidade, sizeof p.idEntidade, "%s", "123");
  snprintf(p.fonte, sizeof p.fonte, "%s", "movie");
  snprintf(p.nome, sizeof p.nome, "%s", "Sample Studio");
  tmdb_browse_abrir(&p); tmdb_browse_erro_carregar("Could not load Sample Studio"); assert(tmdb_browse_estado() == TMB_ERRO);
  for (i = 0; i < 30; i++) {
    SDL_PumpEvents(); txt_novo_quadro(); tex_novo_quadro(); tex_bombear(6);
    tmdb_browse_atualizar(1.0f / 60.0f, SDL_GetTicks());
    gfx_novo_quadro(); fundo();
    tmdb_browse_desenhar(SDL_GetTicks()); SDL_GL_SwapWindow(janela);
  }
  snprintf(nome, sizeof nome, "%s/tmdb-browse-erro.png", saida);
  salvar(nome);
  // Key contract: OK on the error screen re-issues the load (action "retry").
  tecla(tmdb_browse_evento, SDLK_RETURN);
  printf("tmdb-browse-erro: retry pedido pelo OK = %d (esperado 1)\n",
         tmdb_browse_pediu_retry());
}

// Populated browse (step 21): same fixture as tests/tmdb_reference.html
// (official render). Local art only, no network.
static void capturaTmdbCheio(const char *saida) {
  TmdbBrowseParams p;
  TmdbBrowseCabeca cab;
  static TmdbBrowseFileira fs[2];
  char nome[600];
  int i, f;
  memset(&p, 0, sizeof p);
  snprintf(p.tipoEntidade, sizeof p.tipoEntidade, "%s", "company");
  snprintf(p.idEntidade, sizeof p.idEntidade, "%s", "123");
  snprintf(p.fonte, sizeof p.fonte, "%s", "movie");
  snprintf(p.nome, sizeof p.nome, "%s", "Sample Studio");
  memset(&cab, 0, sizeof cab);
  snprintf(cab.tipo, sizeof cab.tipo, "%s", "company");
  snprintf(cab.nome, sizeof cab.nome, "%s", "Sample Studio");
  snprintf(cab.pais, sizeof cab.pais, "%s", "US");
  snprintf(cab.secundario, sizeof cab.secundario, "%s", "Los Angeles");
  snprintf(cab.descricao, sizeof cab.descricao, "%s",
           "Sample description of the studio.");
  memset(fs, 0, sizeof fs);
  snprintf(fs[0].chave, sizeof fs[0].chave, "%s", "movie:popular");
  snprintf(fs[0].tipo, sizeof fs[0].tipo, "%s", "movie");
  snprintf(fs[0].fileiraTipo, sizeof fs[0].fileiraTipo, "%s", "popular");
  fs[0].n = 8; fs[0].pagina = 1;
  for (i = 0; i < 8; i++) {
    TmdbBrowseItem *it = &fs[0].itens[i];
    snprintf(it->id, sizeof it->id, "tmdb:%d", 100 + i);
    snprintf(it->tipo, sizeof it->tipo, "%s", "movie");
    snprintf(it->titulo, sizeof it->titulo, "Sample Film %02d", i + 1);
    snprintf(it->ano, sizeof it->ano, "%d", 2001 + i);
    snprintf(it->poster, sizeof it->poster, "deploy/app/art/poster/%02d.jpg", i);
    snprintf(it->fundo, sizeof it->fundo, "deploy/app/art/%02d.jpg", i);
  }
  snprintf(fs[1].chave, sizeof fs[1].chave, "%s", "tv:popular");
  snprintf(fs[1].tipo, sizeof fs[1].tipo, "%s", "tv");
  snprintf(fs[1].fileiraTipo, sizeof fs[1].fileiraTipo, "%s", "popular");
  fs[1].n = 6; fs[1].pagina = 1;
  for (i = 0; i < 6; i++) {
    TmdbBrowseItem *it = &fs[1].itens[i];
    snprintf(it->id, sizeof it->id, "tmdb:%d", 200 + i);
    snprintf(it->tipo, sizeof it->tipo, "%s", "series");
    snprintf(it->titulo, sizeof it->titulo, "Sample Series %02d", i + 1);
    snprintf(it->ano, sizeof it->ano, "%d", 2011 + i);
    snprintf(it->poster, sizeof it->poster, "deploy/app/art/poster/%02d.jpg", 8 + i);
    snprintf(it->fundo, sizeof it->fundo, "deploy/app/art/%02d.jpg", 8 + i);
  }
  tmdb_browse_abrir(&p);
  tmdb_browse_receber_dados(&cab, fs, 2);
  assert(tmdb_browse_estado() == TMB_PRONTO);
  for (f = 0; f < 90; f++) {
    SDL_PumpEvents(); txt_novo_quadro(); tex_novo_quadro(); tex_bombear(6);
    tmdb_browse_atualizar(1.0f / 60.0f, SDL_GetTicks());
    gfx_novo_quadro(); fundo();
    tmdb_browse_desenhar(SDL_GetTicks()); SDL_GL_SwapWindow(janela);
  }
  (void)i;
  snprintf(nome, sizeof nome, "%s/tmdb-browse-cheio.png", saida);
  salvar(nome);
}

static void capturaPessoa(const char *saida) {
  CatItem c;
  HomeItem it;
  char nome[600];
  int i, frames = 0;
  memset(&c, 0, sizeof c);
  memset(&it, 0, sizeof it);
  snprintf(c.titulo, sizeof c.titulo, "%s", "Sample title 01");
  snprintf(c.tipo, sizeof c.tipo, "%s", "movie");
  snprintf(c.origem, sizeof c.origem, "%s", "home-test-preview");
  snprintf(c.meta, sizeof c.meta, "%s", "2026 · 1m");
  snprintf(c.sinopse, sizeof c.sinopse, "%s", "Select Play to try the bundled test clip.");
  c.progresso = 30; c.restanteMin = 1;
  cat_definir_tudo(&c, 1, NULL, 0);
  it.indice = 0;
  it.rect = (GfxRect){96, 720, 212, 318};
  detail_abrir(&it);
  detail_mostrar_pessoa(77, "Sample Actor", "");
  while (!pessoa_falhou() && frames < 600) {
    detail_atualizar(1.0f / 60.0f, SDL_GetTicks());
    SDL_Delay(2);
    frames++;
  }
  printf("pessoa-erro: falhou=%d apos %d quadros de espera\n", pessoa_falhou(), frames);
  assert(pessoa_falhou());
  for (i = 0; i < 15; i++) {
    SDL_PumpEvents(); txt_novo_quadro(); tex_novo_quadro(); tex_bombear(6);
    detail_atualizar(1.0f / 60.0f, SDL_GetTicks());
    gfx_novo_quadro(); fundo();
    detail_desenhar(SDL_GetTicks());
    SDL_GL_SwapWindow(janela);
  }
  snprintf(nome, sizeof nome, "%s/pessoa-erro.png", saida);
  salvar(nome);
  // Key contract: OK on the error screen re-issues the request (retryLoad).
  tecla(detail_evento, SDLK_RETURN);
  detail_atualizar(1.0f / 60.0f, SDL_GetTicks());
  printf("pessoa-erro: carregando apos OK (retry) = %d (esperado 1)\n",
         pessoa_carregando());
}

// Expanded biography (step 20): long-bio fixture loads, Up/Up focuses the
// portrait zone and OK expands; the official hint line must draw at the
// hero bottom (components-51.css:419-425 under the flex bio-wrap).
static void capturaPessoaBio(const char *saida) {
  char nome[600];
  int i, frames = 0;
  fxPessoaBio = 1;
  detail_mostrar_pessoa(88, "Sample Actor", "");
  while ((pessoa_carregando() || !pessoa_bio()[0]) && frames < 600) {
    detail_atualizar(1.0f / 60.0f, SDL_GetTicks());
    SDL_Delay(2);
    frames++;
  }
  printf("pessoa-bio: carregando=%d bio=%zu apos %d quadros\n",
         pessoa_carregando(), strlen(pessoa_bio()), frames);
  assert(!pessoa_carregando() && strlen(pessoa_bio()) > 400);
  // Collapsed frame first: filmography header + count badge (step 20).
  for (i = 0; i < 15; i++) {
    SDL_PumpEvents(); txt_novo_quadro(); tex_novo_quadro(); tex_bombear(6);
    detail_atualizar(1.0f / 60.0f, SDL_GetTicks());
    gfx_novo_quadro(); fundo();
    detail_desenhar(SDL_GetTicks());
    SDL_GL_SwapWindow(janela);
  }
  snprintf(nome, sizeof nome, "%s/pessoa-filmo.png", saida);
  salvar(nome);
  tecla(detail_evento, SDLK_UP);
  tecla(detail_evento, SDLK_UP);
  tecla(detail_evento, SDLK_RETURN);
  for (i = 0; i < 15; i++) {
    SDL_PumpEvents(); txt_novo_quadro(); tex_novo_quadro(); tex_bombear(6);
    detail_atualizar(1.0f / 60.0f, SDL_GetTicks());
    gfx_novo_quadro(); fundo();
    detail_desenhar(SDL_GetTicks());
    SDL_GL_SwapWindow(janela);
  }
  snprintf(nome, sizeof nome, "%s/pessoa-bio-expandida.png", saida);
  salvar(nome);
  fxPessoaBio = 0;
}

static void capturaHomeVazio(const char *saida) {
  char nome[600];
  int i;
  for (i = 0; i < 15; i++) {
    SDL_PumpEvents(); txt_novo_quadro(); tex_novo_quadro(); tex_bombear(6);
    gfx_novo_quadro(); fundo();
    homevazio_desenhar(1.0f);
    SDL_GL_SwapWindow(janela);
  }
  snprintf(nome, sizeof nome, "%s/home-vazio.png", saida);
  salvar(nome);
}

int main(int argc, char **argv) {
  const char *saida = argc > 1 ? argv[1] : ".";
  setbuf(stdout, NULL);
  SDL_GLContext gl;
  { const char *dir = getenv("NUVIO_DADOS");
    if (dir && *dir) {
      char caminho[700]; FILE *f;
      const char *li = getenv("NUVIO_SHOT_IDIOMA");
      snprintf(caminho, sizeof caminho, "%s/ajustes.txt", dir);
      f = fopen(caminho, "w"); assert(f);
      fprintf(f, "idioma %d\n", li && *li ? atoi(li) : 1);
      fclose(f);
      ajustes_dir(dir);
      // pessoa.c fetches only with a TMDB key (desc_chave_tmdb gate); the
      // stub answers every /person/ request itself, so a fixture key in
      // tmdb.txt is enough and no network is touched.
      snprintf(caminho, sizeof caminho, "%s/tmdb.txt", dir);
      f = fopen(caminho, "w"); assert(f);
      fprintf(f, "fixture-key\n");
      fclose(f);
      desc_tmdb(dir);
    } }
  assert(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) == 0); IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
#ifdef NV_LINUX_DESKTOP
  // GLES2 dialect like the TV; desktop 2.1 compat segfaults llvmpipe here
  // (same note as fontes_cabecalho_shot.c).
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
#else
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_COMPATIBILITY);
#endif
  janela = SDL_CreateWindow("Nuvio: retry frames", SDL_WINDOWPOS_CENTERED,
                            SDL_WINDOWPOS_CENTERED, 1920, 1080,
                            SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN);
  assert(janela);
  gl = SDL_GL_CreateContext(janela); assert(gl); SDL_GL_SetSwapInterval(0);
  glViewport(0, 0, 1920, 1080);
  gfx_tamanho_alvo(1920, 1080);
  assert(gfx_iniciar());
  assert(txt_iniciar("deploy/app", 1)); tex_iniciar(64); gfx_icones_dir("deploy/app/art"); capturaTmdb(saida);
  capturaTmdbCheio(saida);
  capturaHomeVazio(saida);
  capturaPessoa(saida);
  capturaPessoaBio(saida);
  return 0;
}
