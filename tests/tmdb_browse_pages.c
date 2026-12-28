#include "tmdb_browse.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

const char *i18n(const char *s) { return s; }
int salvos_tem(const char *s) { (void)s; return 0; }
int ajustes_animacoes_reduzidas(void) { return 1; }
static unsigned now;
Uint32 SDL_GetTicks(void) { return now; }

static void key(Uint32 type, SDL_Keycode code) {
  SDL_Event ev = {0};
  ev.type = type;
  ev.key.keysym.sym = code;
  tmdb_browse_evento(&ev);
}

int main(void) {
  TmdbBrowseParams params = { .idEntidade = "8", .fonte = "movie" };
  TmdbBrowseFileira first = { .chave = "movie:popular", .pagina = 1,
    .n = 5, .temMais = 1 };
  for (int i = 0; i < first.n; i++)
    snprintf(first.itens[i].id, sizeof first.itens[i].id, "tmdb:%d", 100 + i);
  tmdb_browse_abrir(&params);
  tmdb_browse_receber_dados(NULL, &first, 1);
  for (int i = 0; i < 4; i++) key(SDL_KEYDOWN, SDLK_RIGHT);
  char rail[48];
  int page;
  assert(tmdb_browse_pediu_pagina(rail, sizeof rail, &page));
  assert(page == 2 && !strcmp(rail, first.chave));
  key(SDL_KEYDOWN, SDLK_LEFT);
  TmdbBrowseFileira next = { .chave = "movie:popular", .pagina = 2, .n = 4 };
  next.itens[0] = first.itens[4];
  next.itens[1] = (TmdbBrowseItem){ .id = "tmdb:105", .titulo = "Next film", .visto = 1 };
  next.itens[2] = next.itens[1];
  tmdb_browse_receber_pagina(rail, &next);
  assert(tmdb_browse_foco_fileira() == 0 && tmdb_browse_foco_coluna() == 3);
  assert(tmdb_browse_fileira_n(0) == 6);
  assert(!strcmp(tmdb_browse_item_titulo(0, 5), "Next film"));
  key(SDL_KEYDOWN, SDLK_RIGHT);
  key(SDL_KEYDOWN, SDLK_RIGHT);
  key(SDL_KEYDOWN, SDLK_RETURN);
  now += NV_TMB_HOLD_MS;
  tmdb_browse_atualizar(0.016f, now);
  assert(!strcmp(tmdb_browse_menu_rotulo(2), "Mark as unwatched"));
  key(SDL_KEYDOWN, SDLK_ESCAPE);
  TmdbBrowseFileira large = { .pagina = 3, .n = NV_TMB_ITENS_MAX, .temMais = 1 };
  for (int i = 0; i < large.n; i++)
    snprintf(large.itens[i].id, sizeof large.itens[i].id, "tmdb:%d", 200 + i);
  tmdb_browse_receber_pagina(rail, &large);
  assert(tmdb_browse_fileira_n(0) == NV_TMB_ITENS_MAX);
  for (int i = 0; i < NV_TMB_ITENS_MAX; i++) key(SDL_KEYDOWN, SDLK_RIGHT);
  assert(!tmdb_browse_pediu_pagina(rail, sizeof rail, &page));
  puts("TMDB page merge, current focus, watched mark and capacity passed");
}
