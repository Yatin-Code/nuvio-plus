// 05.5 — in-player episode panel: the official 1.4.9 geometry and the focus
// zones / Back / OK of playerScreenMethods-66 (219-320) and components-45/46.
// Includes episodios.c so the panel statics (grupo, foco, temporada) are read
// directly; no GL window and no network. Built with and without the flag.
#include "../src/episodios.c"
#include <assert.h>
#include <stdio.h>
#include <string.h>

// A remote always sends the pair: the sheet decides OK on the key-up because
// only the release knows the hold duration (long press = watched menu).
static void tecla(SDL_Keycode k) {
  SDL_Event e = {0};
  e.type = SDL_KEYDOWN; e.key.keysym.sym = k; episodios_evento(&e);
  e.type = SDL_KEYUP;   e.key.keysym.sym = k; episodios_evento(&e);
}

static CatEp eps[40];

// `nTemp` seasons of 20 episodes each. Season 2 starts at index 20, so E4 of
// S2 is line 23 — the opening focus the panel locates from the resume target.
static void cena(int nTemp) {
  CatItem c = {0};
  snprintf(c.tipo, sizeof c.tipo, "series");
  snprintf(c.titulo, sizeof c.titulo, "Fixture");
  snprintf(c.imdb, sizeof c.imdb, "tt9900550");
  c.nTemporadas = nTemp;
  for (int i = 0; i < nTemp; i++) c.temporadas[i] = i + 1;
  cat_definir(&c, 1);
  for (int i = 0; i < 40; i++) {
    memset(&eps[i], 0, sizeof eps[i]);
    eps[i].temporada = i / 20 + 1;
    eps[i].episodio = i % 20 + 1;
    snprintf(eps[i].nome, sizeof eps[i].nome, "Episodio %d", i % 20 + 1);
  }
  cat_definir_episodios(0, eps, nTemp > 1 ? 40 : 20);
}

int main(void) {
#ifdef NV_TPK_NUVIO_HOME
  // Panel metrics, components-45.css:407-473 and components-46.css:1-120.
  assert(EP_W == 520.0f && EP_PAD_X == 24.0f && EP_PAD_Y == 24.0f);
  assert(EP_TIT_H == 40.0f && EP_SEG_H == 48.0f && EP_ROW == 122.0f);
  assert(EP_THUMB_W == 130.0f && EP_THUMB_H == 90.0f);
  assert(EP_ITEM_PAD == 10.0f && EP_ITEM_GAP == 14.0f && EP_ITEM_RAIO == 16.0f);
  assert(epNuvioItemH() == 110.0f && epNuvioRaio() == 16.0f);
  assert(epNuvioAcaoH() == 40.0f && epNuvioAcaoRaio() == 12.0f);
  assert(epNuvioAbaH() == 40.0f && epNuvioAbaGap() == 12.0f && epNuvioAbaPad() == 20.0f);

  // Two seasons: seasons zone exists; opening lands on S2E4 (line 23).
  cena(2);
  assert(epNuvioTemAbas() == 1);
  episodios_abrir(0, 2, 4);
  episodios_atualizar(0.016f);
  assert(aberto && grupo == 1 && temporada == 1 && foco == 3);

  // Up walks the list, then the tabs, then Close — no wrap.
  tecla(SDLK_UP); assert(grupo == 1 && foco == 2);
  tecla(SDLK_UP); tecla(SDLK_UP); assert(grupo == 1 && foco == 0);
  tecla(SDLK_UP); assert(grupo == 0);
  tecla(SDLK_UP); assert(grupo == -1);
  tecla(SDLK_UP); assert(grupo == -1);
  // Down comes back through the tabs into the list.
  tecla(SDLK_DOWN); assert(grupo == 0);
  tecla(SDLK_DOWN); assert(grupo == 1 && foco == 0);
  tecla(SDLK_DOWN); assert(grupo == 1 && foco == 1);

  // Left on the first episode of season 2 switches season; left on the first
  // season goes up to the tabs (playerScreenMethods-66:283-300).
  tecla(SDLK_UP); assert(grupo == 1 && foco == 0);
  tecla(SDLK_LEFT); assert(grupo == 1 && temporada == 0 && foco == 0);
  tecla(SDLK_LEFT); assert(grupo == 0 && temporada == 0);
  // Right from the tabs switches season and stays on the tabs.
  tecla(SDLK_RIGHT); assert(grupo == 0 && temporada == 1);
  // Down to the list and clamp at the last episode.
  tecla(SDLK_DOWN); assert(grupo == 1 && foco == 0);
  for (int i = 0; i < 40; i++) tecla(SDLK_DOWN);
  assert(grupo == 1 && foco == nLinhas() - 1);

  // OK on an episode picks it and closes; OK on Close just closes.
  episodios_abrir(0, 2, 4);
  episodios_atualizar(0.016f);
  tecla(SDLK_DOWN);
  tecla(SDLK_RETURN);
  { int t = 0, e = 0;
    assert(!aberto && episodios_escolheu(&t, &e) && t == 2 && e == 5); }
  episodios_abrir(0, 2, 4);
  episodios_atualizar(0.016f);
  tecla(SDLK_UP); tecla(SDLK_UP); tecla(SDLK_UP); tecla(SDLK_UP); tecla(SDLK_UP);
  assert(grupo == -1);
  tecla(SDLK_RETURN);
  assert(!aberto);
  // Back closes the panel from the list.
  episodios_abrir(0, 2, 4);
  episodios_atualizar(0.016f);
  tecla(SDLK_ESCAPE);
  assert(!aberto);

  // One season: no tabs, so Up from the first episode goes straight to Close
  // and Down from Close returns to the list; Left stays on the list.
  cena(1);
  assert(epNuvioTemAbas() == 0);
  episodios_abrir(0, 1, 1);
  episodios_atualizar(0.016f);
  assert(aberto && grupo == 1 && foco == 0);
  tecla(SDLK_UP); assert(grupo == -1);
  tecla(SDLK_DOWN); assert(grupo == 1 && foco == 0);
  tecla(SDLK_LEFT); assert(grupo == 1 && temporada == 0);
  puts("PASS 05.5 episode panel: 520/24/16, 40px tabs and Close, 130x90 row, "
       "zone order close/tabs/list, no wrap, Back and OK");
#else
  // Flag off: the approved Glass island keeps its own numbers and the legacy
  // zone order (the tab row always exists, even with one season).
  assert(EP_W == 820.0f && EP_PAD_X == 18.0f && EP_PAD_Y == 22.0f);
  assert(EP_TIT_H == 42.0f && EP_SEG_H == 54.0f && EP_ROW == 160.0f);
  cena(2);
  episodios_abrir(0, 2, 4);
  episodios_atualizar(0.016f);
  assert(aberto && grupo == 1 && foco == 3);
  tecla(SDLK_UP); tecla(SDLK_UP); tecla(SDLK_UP);
  assert(grupo == 1 && foco == 0);
  tecla(SDLK_UP); assert(grupo == 0);
  tecla(SDLK_UP); assert(grupo == -1);
  tecla(SDLK_DOWN); assert(grupo == 0);
  tecla(SDLK_DOWN); assert(grupo == 1);
  cena(1);
  episodios_abrir(0, 1, 1);
  episodios_atualizar(0.016f);
  tecla(SDLK_UP); assert(grupo == 0);   // legacy keeps the tab row
  tecla(SDLK_ESCAPE); assert(!aberto);
  puts("PASS legacy episode sheet smoke (flag off)");
#endif
  return 0;
}
