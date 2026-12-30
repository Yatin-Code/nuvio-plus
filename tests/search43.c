// Reuse the two deterministic providers with identical names from T353.
#define main search182_regressions
#include "search182_busca.c"
#undef main
#include "vertudo.h"
#include "descoberta.h"

int main(void) {
  CatItem seed = {.imdb="tt001", .titulo="Base", .tipo="movie"};
  cat_definir(&seed, 1);
  st_teste_ligar(0);
  resetar();
  assert(busca_iniciar());
  digitar("dune");
  quadro(400);
  responder("dune",2,24,1);
  respondeu[0]=0;
  quadro(600);
  tecla(SDLK_TAB);
  tecla(SDLK_DOWN);
  for (int i=0; i<15; ++i) tecla(SDLK_RIGHT);
  assert(estado().linha == 1 && estado().col == 15);
  respondeu[0]=1;
  quadro(800);
  assert(estado().linha == 2 && estado().col == 15);
  vertudo_busca(1, "wrong", desc_busca_geracao());
  assert(!vertudo_aberta());
  vertudo_busca(1, "dune", desc_busca_geracao()+1);
  assert(!vertudo_aberta());
  tecla(SDLK_RETURN);
  assert(vertudo_aberta());
  assert(!busca_pediu_abrir(NULL));
  SDL_Event e = {.type=SDL_KEYDOWN};
  e.key.keysym.sym = SDLK_RIGHT;
  vertudo_evento(&e);
  assert(vertudo_foco()==1);
  // The first response has 24 posters, including the Best Result.
  for (int i = 0; i < 30; ++i) vertudo_evento(&e);
  assert(vertudo_foco()==23);
  e.key.keysym.sym = SDLK_RETURN;
  vertudo_evento(&e);
  e.type = SDL_KEYUP; vertudo_evento(&e); e.type = SDL_KEYDOWN;
  const CatItem *last = cat_item(vertudo_pediu_abrir());
  assert(last && !strcmp(last->imdb, "tt0123dune"));
  e.key.keysym.sym = SDLK_AC_BACK;
  vertudo_evento(&e);
  assert(!vertudo_aberta());
  assert(!strcmp(busca_consulta(), "dune") && estado().linha==2 && estado().col==15);
  tecla(SDLK_RETURN);
  assert(vertudo_aberta());
  e.key.keysym.sym = SDLK_RETURN;
  vertudo_evento(&e);
  e.type=SDL_KEYUP;
  vertudo_evento(&e);
  const CatItem *it = cat_item(vertudo_pediu_abrir());
  assert(it && !strcmp(it->imdb,"tt0100dune"));
  puts("PASS T355 reordered search provider opens its own grid and restores focus");
  return 0;
}
