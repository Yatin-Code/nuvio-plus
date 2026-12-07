// 05.5 — exercise the real app SDL router for E/C panel switching, alongside
// the ordinary remote OK route through player_evento(). This is a host-only
// fixture: catalog and episode data are local; no playback or account is used.
#include "../src/player.c"
#include "app.h"
#include "catalogo.h"
#include "ajustes.h"
#include "episodios.h"
#include "streams.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static CatEp fixtureEpisodes[2];

static void fixture(int withEpisodes) {
  CatItem c = {0};
  snprintf(c.imdb, sizeof c.imdb, "tt9900550");
  snprintf(c.tipo, sizeof c.tipo, "series");
  snprintf(c.titulo, sizeof c.titulo, "Fixture Series");
  c.temporada = 1; c.episodio = 1;
  cat_definir(&c, 1);
  memset(fixtureEpisodes, 0, sizeof fixtureEpisodes);
  for (int i = 0; i < 2; i++) {
    fixtureEpisodes[i].temporada = 1;
    fixtureEpisodes[i].episodio = i + 1;
    snprintf(fixtureEpisodes[i].nome, sizeof fixtureEpisodes[i].nome,
             "Episode %d", i + 1);
  }
  cat_definir_episodios(0, fixtureEpisodes, withEpisodes ? 2 : 0);
  itemFixo = c; temFixo = 1; idx = 0; idxVivo = 0;
  epT = 1; epE = 1; aberto = 1; saindo = 0; mini = 0; canalSessao = 0;
  visivel = 1; anim = 1.0f; tocando = 1; scrubbing = 0; erroFonte = 0;
  botao = PLR_PLAY; barraFoco = 0; pausao_fechar();
  episodios_fechar();
  if (stream_folha_aberta()) {
    SDL_Event back = {0}; back.type = SDL_KEYDOWN; back.key.keysym.sym = SDLK_ESCAPE;
    stream_folha_evento(&back);
  }
}

static void send(SDL_Keycode key) {
  SDL_Event e = {0}; e.type = SDL_KEYDOWN; e.key.keysym.sym = key;
  app_evento(&e);
}

int main(void) {
  assert(SDL_Init(SDL_INIT_TIMER) == 0);
  assert(ajustes_shot_valor("pauseOverlayEnabled", 0));
#ifdef NV_TPK_NUVIO_HOME
  fixture(1);
  // Keyboard E opens Episodes through the same player key route.
  send(SDLK_e); assert(episodios_aberto());
  fixture(1); send(SDLK_c);
  assert(player_pediu_fontes() == 1); // no-sheet C uses the ordinary OSD request path
  fixture(1); send(SDLK_e); assert(episodios_aberto());
  // C while Episodes owns SDL input switches to Sources through pedFontes,
  // so app_atualizar will populate current episode/preference/header context.
  send(SDLK_c);
  assert(!episodios_aberto());
  assert(player_pediu_fontes() == 1);
#endif

  // Ordinary remote route: focused OSD item + center/OK opens Episodes.
  fixture(1); botao = PLR_EPISODIOS;
  send(SDLK_RETURN); assert(episodios_aberto());
  // Same route for Sources; the request is consumed by app_atualizar later.
  fixture(1); botao = PLR_FONTES;
  send(SDLK_RETURN); assert(player_pediu_fontes() == 1);

#ifdef NV_TPK_NUVIO_HOME
  // Open sources and use E to switch only when an episode list exists.
  fixture(1); stream_folha_abrir(); assert(stream_folha_aberta());
  send(SDLK_e); assert(!stream_folha_aberta() && episodios_aberto());
  // C toggles the active source sheet closed.
  fixture(1); stream_folha_abrir(); assert(stream_folha_aberta());
  send(SDLK_c); assert(!stream_folha_aberta());
  // With no episodes the official E shortcut does nothing; Sources remains.
  fixture(0); stream_folha_abrir(); assert(stream_folha_aberta());
  send(SDLK_e); assert(stream_folha_aberta() && !episodios_aberto());
  // A nested stream details dialog owns E/C and remains open; the app-level
  // switch must not close it underneath another sheet.
  { Stream s = {0}; SDL_Event info = {0}, back = {0};
    snprintf(s.rotulo, sizeof s.rotulo, "Fixture source");
    snprintf(s.provedor, sizeof s.provedor, "Fixture addon");
    snprintf(s.url, sizeof s.url, "https://fixture.invalid/stream.m3u8");
    stream_definir_alvo("tt9900550"); stream_definir_lista(&s, 1);
    stream_definir_atual(0); stream_folha_abrir();
    info.type = SDL_KEYDOWN; info.key.keysym.sym = SDLK_i;
    stream_folha_evento(&info);
    assert(stream_detalhe_aberto() && stream_folha_modal_aberta());
    send(SDLK_e);
    assert(stream_detalhe_aberto() && stream_folha_aberta() && !episodios_aberto());
    back.type = SDL_KEYDOWN; back.key.keysym.sym = SDLK_ESCAPE;
    stream_folha_evento(&back);
    assert(!stream_detalhe_aberto());
    stream_folha_evento(&back); stream_definir_lista(NULL, 0);
  }
  puts("PASS 05.5 E/C panel routing, both directions, no-episode guard, remote OK route");
#else
  // Flag off: keyboard shortcuts remain inactive; the OSD remote route above
  // remains the same as Legacy.
  fixture(1); send(SDLK_e); assert(!episodios_aberto());
  puts("PASS legacy E/C routing unchanged; OSD remote route remains available");
#endif
  SDL_Quit();
  return 0;
}
