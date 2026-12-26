// Offline Nuvio Plus 1.8.2 detail parity checks (T226, T228, T229, T235, R11).
// Compiled with and without -DNV_TPK_NUVIO_HOME by tests/detail182.sh.
#define main detail_layout_base_main
#include "detail_layout.c"
#undef main
#include <assert.h>
#include <stdio.h>
#include <string.h>

static int falhas = 0;
#define VERIFY(cond, msg) do { \
  if (!(cond)) { printf("FAIL: %s\n", (msg)); falhas++; } \
  else { printf("PASS: %s\n", (msg)); } \
} while (0)

static void enviarTecla(SDL_Keycode sym, int repeat) {
  SDL_Event e = {0};
  e.type = SDL_KEYDOWN;
  e.key.keysym.sym = sym;
  e.key.repeat = (Uint8)repeat;
  detail_evento(&e);
}

int main(void) {
  assert(SDL_Init(SDL_INIT_TIMER) == 0);

  // --- T235: canonical season tab order (regular ascending, specials 0 last)
  //           and held Left/Right edge repeat guard ---
  {
    CatItem ser = {0};
    CatEp eps[5] = {0};
    HomeItem hi = {0};
    snprintf(ser.titulo, sizeof ser.titulo, "Edge Nav Series");
    snprintf(ser.tipo, sizeof ser.tipo, "series");
    snprintf(ser.imdb, sizeof ser.imdb, "tt1820001");
    // Deliberately unsorted, with duplicate and negative season numbers
    ser.nTemporadas = 5;
    ser.temporadas[0] = -1;
    ser.temporadas[1] = 2;
    ser.temporadas[2] = 0;
    ser.temporadas[3] = 2;
    ser.temporadas[4] = 1;
    eps[0].temporada = 1; eps[0].episodio = 1;
    eps[1].temporada = 1; eps[1].episodio = 2;
    eps[2].temporada = 2; eps[2].episodio = 1;
    eps[3].temporada = 2; eps[3].episodio = 2;
    eps[4].temporada = 0; eps[4].episodio = 1;
    cat_definir_tudo(&ser, 1, NULL, 0);
    cat_definir_episodios(0, eps, 5);
    hi.indice = 0;
    detail_abrir(&hi);
    aberto = 1; saindo = 0; t = 1.0f; pg = 0.0f; nivel = 1;

    VERIFY(nTemps() == 3, "T235: unique non-negative season count == 3");
    VERIFY(temporadaEm(0) == 1 && temporadaEm(1) == 2 && temporadaEm(2) == 0,
           "T235: season tab order is [1, 2, 0] (specials last)");
    VERIFY(temporada == 0 && epAncora == 0,
           "T235: abrirInterno lands on regular season 1 E1 when specials exist");

    // Put focus on last episode of Season 1 (col 1)
    foco.fileira = SEC_EPISODIOS;
    foco.nColunas[SEC_EPISODIOS] = epVisiveis();
    foco.coluna = 1;

    // Held Right repeat at edge must be consumed without skipping to Season 2
    enviarTecla(SDLK_RIGHT, 1);
    VERIFY(temporadaEm(temporada) == 1 && foco.coluna == 1,
           "T235: held Right repeat at S1 edge stays in S1");

    // Fresh Right tap crosses from S1 last ep to S2 first ep
    enviarTecla(SDLK_RIGHT, 0);
    VERIFY(temporadaEm(temporada) == 2 && foco.coluna == 0,
           "T235: fresh Right at S1 edge opens S2 E1");

    // Held Left repeat at S2 E1 must be consumed without jumping back to S1
    enviarTecla(SDLK_LEFT, 1);
    VERIFY(temporadaEm(temporada) == 2 && foco.coluna == 0,
           "T235: held Left repeat at S2 edge stays in S2");

    // Fresh Right to S2 E2, then fresh Right crosses into Specials (0) E1
    enviarTecla(SDLK_RIGHT, 0);
    enviarTecla(SDLK_RIGHT, 0);
    VERIFY(temporadaEm(temporada) == 0 && foco.coluna == 0,
           "T235: fresh Right at S2 edge opens Specials E1");

    // Fresh Right at end of Specials does not wrap or change season
    enviarTecla(SDLK_RIGHT, 0);
    VERIFY(temporadaEm(temporada) == 0 && foco.coluna == 0,
           "T235: Right past Specials stays in Specials");

    // Held Left repeat on S1 E1 must be consumed without requesting sidebar menu
    temporada = 0;
    foco.fileira = SEC_EPISODIOS;
    foco.nColunas[SEC_EPISODIOS] = epVisiveis();
    foco.coluna = 0;
    pediuMenu = 0;
    enviarTecla(SDLK_LEFT, 1);
    VERIFY(temporadaEm(temporada) == 1 && !pediuMenu,
           "T235: held Left repeat at S1 E1 stays and does not open menu");

    // Direct Left edge from Specials E1 returns to S2 last episode
    temporada = 2;
    foco.fileira = SEC_EPISODIOS;
    foco.nColunas[SEC_EPISODIOS] = epVisiveis();
    foco.coluna = 0;
    enviarTecla(SDLK_LEFT, 0);
    VERIFY(temporadaEm(temporada) == 2 && foco.coluna == 1,
           "T235: fresh Left at Specials E1 opens S2 last episode");

    // In-progress special opens canonical tab index 2 (Specials last)
    ser.progresso = 45;
    ser.temporada = 0;
    ser.episodio = 1;
    cat_definir_tudo(&ser, 1, NULL, 0);
    cat_definir_episodios(0, eps, 5);
    detail_abrir(&hi);
    VERIFY(temporadaEm(temporada) == 0 && temporada == 2 && epAncora == 0,
           "T235: in-progress special selects canonical last tab index 2");

    // Empty target season edge navigation does not crash or leave stale comEpT/E
    {
      CatItem serE = {0};
      CatEp epsE[1] = {0};
      snprintf(serE.titulo, sizeof serE.titulo, "Empty Next Season");
      snprintf(serE.tipo, sizeof serE.tipo, "series");
      snprintf(serE.imdb, sizeof serE.imdb, "tt1820002");
      serE.nTemporadas = 2;
      serE.temporadas[0] = 0;
      serE.temporadas[1] = 1;
      epsE[0].temporada = 1; epsE[0].episodio = 1;
      cat_definir_tudo(&serE, 1, NULL, 0);
      cat_definir_episodios(0, epsE, 1);
      detail_abrir(&hi);
      temporada = 0;
      foco.fileira = SEC_EPISODIOS;
      foco.nColunas[SEC_EPISODIOS] = 1;
      foco.coluna = 0;
      comEpT = 1; comEpE = 1;
      int moved = detail_ep_borda(1);
      VERIFY(moved == 1 && temporadaEm(temporada) == 0 && comEpT == 0 && comEpE == 0,
             "T235: crossing into empty Specials clears stale comEpT/E safely");
    }
  }

  // --- T228: series-like types (native C reserves "tv" for live TV) ---
  {
    const char *seriesTypes[] = { "series", "show", "tvshow", " TVShow ", "anime", " ANIME " };
    const char *nonSeriesTypes[] = { "movie", "youtube", "tv", "" };
    int i;
    CatItem item = {0};
    for (i = 0; i < (int)(sizeof seriesTypes / sizeof seriesTypes[0]); i++) {
      memset(&item, 0, sizeof item);
      snprintf(item.tipo, sizeof item.tipo, "%s", seriesTypes[i]);
      snprintf(item.imdb, sizeof item.imdb, "tt182001%d", i);
      snprintf(item.titulo, sizeof item.titulo, "Show %d", i);
      cat_definir_tudo(&item, 1, NULL, 0);
      idx = 0;
      char msg[96];
      snprintf(msg, sizeof msg, "T228: ehSerie('%s') == 1", seriesTypes[i]);
      VERIFY(ehSerie() == 1, msg);
      snprintf(msg, sizeof msg, "T228: temExplorar('%s') == 1", seriesTypes[i]);
      VERIFY(temExplorar() == 1, msg);
    }
    for (i = 0; i < (int)(sizeof nonSeriesTypes / sizeof nonSeriesTypes[0]); i++) {
      memset(&item, 0, sizeof item);
      snprintf(item.tipo, sizeof item.tipo, "%s", nonSeriesTypes[i]);
      snprintf(item.imdb, sizeof item.imdb, "tt182002%d", i);
      snprintf(item.titulo, sizeof item.titulo, "NonSeries %d", i);
      cat_definir_tudo(&item, 1, NULL, 0);
      idx = 0;
      char msg[96];
      snprintf(msg, sizeof msg, "T228: ehSerie('%s') == 0 (native 'tv'=live)", nonSeriesTypes[i]);
      VERIFY(ehSerie() == 0, msg);
    }
    // Whitespace-only tipo with episodes falls back to episode count
    {
      CatEp ep = {0};
      memset(&item, 0, sizeof item);
      snprintf(item.tipo, sizeof item.tipo, "   ");
      snprintf(item.imdb, sizeof item.imdb, "tt1820030");
      ep.temporada = 1; ep.episodio = 1;
      cat_definir_tudo(&item, 1, NULL, 0);
      cat_definir_episodios(0, &ep, 1);
      idx = 0;
      VERIFY(ehSerie() == 1, "T228: whitespace-only tipo with episodes falls back to series");
    }
  }

  // --- T229: synopsis modal suppresses trailer autoplay (topo guard) ---
  {
    CatItem mv = {0};
    HomeItem hi = {0};
    snprintf(mv.titulo, sizeof mv.titulo, "Synopsis Movie");
    snprintf(mv.tipo, sizeof mv.tipo, "movie");
    snprintf(mv.imdb, sizeof mv.imdb, "tt1820040");
    snprintf(mv.sinopse, sizeof mv.sinopse, "Long synopsis text for modal guard test.");
    cat_definir_tudo(&mv, 1, NULL, 0);
    hi.indice = 0;
    detail_abrir(&hi);
    aberto = 1; saindo = 0; t = 1.0f; pg = 0.0f; scrollY = 0.0f; nivel = 0;
    trailer_teste_falso(0);
    trailerDesde = 12345u;
    sinopse_abrir(mv.titulo, mv.sinopse);
    VERIFY(sinopse_aberta() == 1, "T229: synopsis modal opens");
    VERIFY(detail_relogio_navegavel() == 0, "T229: clock nav blocked while synopsis open");
    detail_atualizar(1.0f / 60.0f, 99999u);
    VERIFY(trailerDesde == 0, "T229: synopsis modal resets trailerDesde (suppresses autoplay)");
    sinopse_fechar();
    VERIFY(sinopse_aberta() == 0, "T229: synopsis modal closes");

    // More options modal also suppresses trailer autoplay
    {
      int d[DMAIS_N] = {0};
      d[DMAIS_SINOPSE] = 1;
      detmais_abrir(d);
      trailerDesde = 22345u;
      detail_atualizar(1.0f / 60.0f, 100000u);
      VERIFY(trailerDesde == 0, "T229: detmais modal resets trailerDesde (suppresses autoplay)");
      detmais_fechar();
    }

    // T223: background trailer lets Back leave the page
    trailer_abrir("https://example.invalid/t.mp4", (GfxRect){0, 0, 1920, 1080}, 0, 0);
    VERIFY(trailer_aberto() && !trailer_cheia(), "T223: background trailer opened (not fullscreen)");
    saindo = 0;
    enviarTecla(SDLK_ESCAPE, 0);
    VERIFY(saindo == 1, "T223: Back on background trailer leaves detail page");
    trailer_fechar();
    trailer_teste_falso(-1);
  }

#ifdef NV_TPK_NUVIO_HOME
  // --- T226: series hero label distinguishes Play S# E# from Next S#E# ---
  {
    char rot[48];
    VERIFY(ajustes_idioma() == IDIOMA_EN, "T226: test runs under default EN locale");
    nuvioRotuloSerie(rot, sizeof rot, 0, 1, 1, 0, 0, 0);
    VERIFY(!strcmp(rot, "Play S1 E1"), "T226: unwatched first episode label is 'Play S1 E1'");
    nuvioRotuloSerie(rot, sizeof rot, 0, 0, 0, 0, 0, 0);
    VERIFY(!strcmp(rot, "Play"), "T226: missing episode fallback label stays 'Play'");
    nuvioRotuloSerie(rot, sizeof rot, 3, 1, 2, 0, 0, 0);
    VERIFY(!strcmp(rot, "Next S1E2"), "T226: next unwatched episode label is 'Next S1E2'");
    nuvioRotuloSerie(rot, sizeof rot, 2, 1, 3, 1, 1, 3);
    VERIFY(!strcmp(rot, "Resume S1E3"), "T226: resume episode label is 'Resume S1E3'");
  }
#endif

  printf("detail182: %d failures\n", falhas);
  return falhas ? 1 : 0;
}
