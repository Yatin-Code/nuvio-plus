// Nuvio Plus 1.8.2 offline parity tests for Home rows, focus, gradient, fade,
// hero rotation, and grid columns (R01, T236, T238, T264, T274, T281, T294).
// Uses isolated NUVIO_DADOS and compiles src/home.c directly (same pattern as
// tests/home_classico_nuvio.c). Host-only: no GL calls or live network.
#define NV_TESTE_HOME 1
#include "../src/home.c"
#include "../src/experiencia.h"
#include "../src/dados.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int nearf(float a, float b, float tol) { return fabsf(a - b) <= tol; }

static void fillSolid(unsigned char *buf, int w, int h,
                      unsigned char r, unsigned char g,
                      unsigned char b, unsigned char a) {
  for (int i = 0; i < w * h; i++) {
    buf[i * 4 + 0] = r;
    buf[i * 4 + 1] = g;
    buf[i * 4 + 2] = b;
    buf[i * 4 + 3] = a;
  }
}

static void testCatalogRowTitle(void) {
  char buf[192];
  // T236: suffix already present (ASCII, accented, Cyrillic, standalone).
  assert(!strcmp(homeRotuloFileira("Netflix Top 10 \xE2\x80\x93 Films - Film",
                                   "addon|movie|top10", "top10", 1, buf, sizeof buf),
                 "Netflix Top 10 \xE2\x80\x93 Films"));
  assert(!strcmp(homeRotuloFileira("Netflix Top 10 \xE2\x80\x93 S\xC3\xA9ries - S\xC3\xA9rie",
                                   "addon|series|top10", "top10", 1, buf, sizeof buf),
                 "Netflix Top 10 \xE2\x80\x93 S\xC3\xA9ries"));
  assert(!strcmp(homeRotuloFileira("Netflix Film - Film",
                                   "addon|movie|nf", "nf", 1, buf, sizeof buf),
                 "Netflix Film"));
  assert(!strcmp(homeRotuloFileira("Films - Movie",
                                   "addon|movie|f", "f", 1, buf, sizeof buf),
                 "Films"));
  // Cyrillic word boundary: space allows dedupe; preceding lowercase letter keeps suffix.
  assert(!strcmp(homeRotuloFileira("\xD0\x9D\xD0\xBE\xD0\xB2\xD1\x8B\xD0\xB5 "
                                   "\xD1\x84\xD0\xB8\xD0\xBB\xD1\x8C\xD0\xBC\xD1\x8B - "
                                   "\xD0\xA4\xD0\xB8\xD0\xBB\xD1\x8C\xD0\xBC",
                                   "addon|movie|ru1", "ru1", 1, buf, sizeof buf),
                 "\xD0\x9D\xD0\xBE\xD0\xB2\xD1\x8B\xD0\xB5 "
                 "\xD1\x84\xD0\xB8\xD0\xBB\xD1\x8C\xD0\xBC\xD1\x8B"));
  assert(!strcmp(homeRotuloFileira("\xD0\x9C\xD1\x83\xD0\xBB\xD1\x8C\xD1\x82"
                                   "\xD1\x84\xD0\xB8\xD0\xBB\xD1\x8C\xD0\xBC - "
                                   "\xD0\xA4\xD0\xB8\xD0\xBB\xD1\x8C\xD0\xBC",
                                   "addon|movie|ru2", "ru2", 1, buf, sizeof buf),
                 "\xD0\x9C\xD1\x83\xD0\xBB\xD1\x8C\xD1\x82"
                 "\xD1\x84\xD0\xB8\xD0\xBB\xD1\x8C\xD0\xBC - "
                 "\xD0\xA4\xD0\xB8\xD0\xBB\xD1\x8C\xD0\xBC"));
  // Latin-1 lowercase letter before "films" keeps suffix; mismatched type keeps suffix.
  assert(!strcmp(homeRotuloFileira("T\xC3\xA9l\xC3\xA9" "films - Film",
                                   "addon|movie|tf", "tf", 1, buf, sizeof buf),
                 "T\xC3\xA9l\xC3\xA9" "films - Film"));
  assert(!strcmp(homeRotuloFileira("Films - S\xC3\xA9rie",
                                   "addon|series|fs", "fs", 1, buf, sizeof buf),
                 "Films - S\xC3\xA9rie"));
  assert(!strcmp(homeRotuloFileira("TMDB Addon Popular - Film",
                                   "addon|movie|pop", "pop", 1, buf, sizeof buf),
                 "TMDB Addon Popular - Film"));
  assert(!strcmp(homeRotuloFileira("Extra - NSFW",
                                   "addon|nsfw|ex", "ex", 1, buf, sizeof buf),
                 "Extra - NSFW"));
  // showTypeSuffix == 0 strips suffix and capitalizes leading ASCII letter.
  assert(!strcmp(homeRotuloFileira("populaire - Filme",
                                   "addon|movie|p", "p", 0, buf, sizeof buf),
                 "Populaire"));
  // T281: media-server resume row never shows a type suffix even with showTypeSuffix == 1.
  assert(!strcmp(homeRotuloFileira("Home Emby \xC2\xB7 Continue watching - Movie",
                                   "media-server-emby|movie|resume", "resume", 1, buf, sizeof buf),
                 "Home Emby \xC2\xB7 Continue watching"));
  // Non-media-server resume row keeps suffix when enabled.
  assert(!strcmp(homeRotuloFileira("Other \xC2\xB7 Continue watching - Movie",
                                   "addon|movie|resume", "resume", 1, buf, sizeof buf),
                 "Other \xC2\xB7 Continue watching - Movie"));
  // Built-in row without suffix stays untouched; NULL/empty safety.
  assert(!strcmp(homeRotuloFileira("Continuar assistindo",
                                   "continue_watching", "continue_watching", 0, buf, sizeof buf),
                 "Continuar assistindo"));
  assert(!strcmp(homeRotuloFileira(NULL, NULL, NULL, 1, buf, sizeof buf), ""));
  assert(!strcmp(homeRotuloFileira("Pop - Filme", NULL, NULL, 0, NULL, 0), "Pop - Filme"));
  // Small buffer truncates safely with NUL termination.
  char tiny[6];
  const char *tr = homeRotuloFileira("LongTitle - Filme", "a|m|l", "l", 0, tiny, sizeof tiny);
  assert(strlen(tr) == 5 && !strcmp(tr, "LongT"));
  puts("PASS home182 T236/T281 catalogRowTitle");
}

static void testModernRowFade(void) {
  // T294: Android 160dp (320px at 1080p) quadratic alpha curve.
  assert(nearf(homeModernRowFadeAlpha(-40.0f, -40.0f, 0.0f, 0, 320.0f), 0.0f, 1e-6f));
  assert(nearf(homeModernRowFadeAlpha(-400.0f, 0.0f, 0.0f, 0, 320.0f), 0.0f, 1e-6f));
  assert(nearf(homeModernRowFadeAlpha(-320.0f, 80.0f, 0.0f, 0, 320.0f), 0.0625f, 1e-6f));
  assert(nearf(homeModernRowFadeAlpha(-240.0f, 160.0f, 0.0f, 0, 320.0f), 0.25f, 1e-6f));
  assert(nearf(homeModernRowFadeAlpha(-144.0f, 256.0f, 0.0f, 0, 320.0f), 0.64f, 1e-5f));
  assert(nearf(homeModernRowFadeAlpha(-80.0f, 320.0f, 0.0f, 0, 320.0f), 1.0f, 1e-6f));
  assert(nearf(homeModernRowFadeAlpha(240.0f, 640.0f, 0.0f, 0, 320.0f), 1.0f, 1e-6f));
  // Invalid distance or NaN falls back to opaque.
  assert(nearf(homeModernRowFadeAlpha(0.0f, 160.0f, 0.0f, 0, 0.0f), 1.0f, 1e-6f));
  assert(nearf(homeModernRowFadeAlpha(0.0f, NAN, 0.0f, 0, 320.0f), 1.0f, 1e-6f));
  // Focused row stays opaque while top >= edge, fades once scrolled above edge.
  assert(nearf(homeModernRowFadeAlpha(10.0f, 160.0f, 0.0f, 1, 320.0f), 1.0f, 1e-6f));
  assert(nearf(homeModernRowFadeAlpha(-50.0f, 150.0f, 0.0f, 1, 320.0f),
               (150.0f / 320.0f) * (150.0f / 320.0f), 1e-5f));
  puts("PASS home182 T294 homeRowFade");
}

#ifdef NV_TPK_NUVIO_HOME
static int gResolveCalls;
static int gResolveReady;
static float gResolveColor[3];
static int stubResolver(const char *url, float out[3]) {
  (void)url;
  gResolveCalls++;
  if (!gResolveReady) return 0;
  out[0] = gResolveColor[0];
  out[1] = gResolveColor[1];
  out[2] = gResolveColor[2];
  return 1;
}

static void testClassicFocusGradient(void) {
  unsigned char px[14 * 14 * 4];
  float rgb[3], rgb2[3];

  // Solid vivid color matches.
  fillSolid(px, 14, 14, 200, 120, 60, 255);
  assert(classicGradSamplePixels(px, 14, 14, 14 * 4, rgb));
  assert(nearf(rgb[0], 200.0f / 255.0f, 0.01f));
  assert(nearf(rgb[1], 120.0f / 255.0f, 0.01f));
  assert(nearf(rgb[2], 60.0f / 255.0f, 0.01f));

  // Dark and transparent skipped.
  fillSolid(px, 14, 14, 5, 5, 5, 255);
  assert(!classicGradSamplePixels(px, 14, 14, 14 * 4, rgb));
  fillSolid(px, 14, 14, 200, 0, 0, 20);
  assert(!classicGradSamplePixels(px, 14, 14, 14 * 4, rgb));

  // Vivid pixels outweigh neutral gray.
  fillSolid(px, 14, 14, 128, 128, 128, 255);
  for (int i = 0; i < (14 * 14) / 2; i++) {
    px[i * 4 + 0] = 230; px[i * 4 + 1] = 60; px[i * 4 + 2] = 60; px[i * 4 + 3] = 255;
  }
  assert(classicGradSamplePixels(px, 14, 14, 14 * 4, rgb));
  assert(rgb[0] - rgb[1] > 0.35f);

  // Stabilization pulls too-dark and too-bright colors back.
  fillSolid(px, 14, 14, 0, 0, 160, 255);
  assert(classicGradSamplePixels(px, 14, 14, 14 * 4, rgb));
  assert(rgb[0] > 0.2f && rgb[2] > 160.0f / 255.0f);
  fillSolid(px, 14, 14, 255, 255, 255, 255);
  assert(classicGradSamplePixels(px, 14, 14, 14 * 4, rgb));
  assert(rgb[0] < 0.75f && fabsf(rgb[0] - rgb[2]) < 0.01f);

  // Deterministic seed fallback color.
  const float fb[3] = { 0.19f, 0.19f, 0.19f };
  classicGradSeedColor("tt1|Film|movie", fb, rgb);
  classicGradSeedColor("tt1|Film|movie", fb, rgb2);
  assert(rgb[0] == rgb2[0] && rgb[1] == rgb2[1] && rgb[2] == rgb2[2]);
  classicGradSeedColor("tt2|Film|movie", fb, rgb2);
  assert(fabsf(rgb[0] - rgb2[0]) + fabsf(rgb[1] - rgb2[1]) + fabsf(rgb[2] - rgb2[2]) > 0.01f);
  classicGradSeedColor("||", fb, rgb);
  assert(fabsf(rgb[0] - rgb[1]) < 0.01f);

  // 117.66 deg line passes Android's (0.12W, 0) -> (W, 0.82H) stops and mirrors in RTL.
  const float stopsExpected[4] = { 45.65f, 66.44f, 82.04f, 95.90f };
  const float offsets[4] = { 0.42f, 0.66f, 0.84f, 1.0f };
  for (int i = 0; i < 4; i++) {
    float x = 1920.0f * 0.12f + (1920.0f - 1920.0f * 0.12f) * offsets[i];
    float y = 1080.0f * 0.82f * offsets[i];
    float pctLtr = classicGradProjPct(x, y, 1920.0f, 1080.0f, 0);
    float pctRtl = classicGradProjPct(1920.0f - x, y, 1920.0f, 1080.0f, 1);
    assert(nearf(pctLtr, stopsExpected[i], 0.05f));
    assert(nearf(pctRtl, stopsExpected[i], 0.05f));
  }
  assert(nearf(classicGradStopAlpha(45.65f), 0.0f, 1e-5f));
  assert(nearf(classicGradStopAlpha(66.44f), 0.16f, 1e-5f));
  assert(nearf(classicGradStopAlpha(82.04f), 0.30f, 1e-5f));
  assert(nearf(classicGradStopAlpha(95.90f), 0.44f, 1e-5f));

  // Artwork choice order matches classicFocusArtwork().
  assert(!strcmp(classicGradArtworkPick(0, 0, 0, 0, "p", "", "b", "l", "", ""), "p"));
  assert(!strcmp(classicGradArtworkPick(0, 0, 0, 1, "p", "", "b", "l", "", ""), "b"));
  assert(!strcmp(classicGradArtworkPick(1, 0, 0, 1, "p", "e", "d", "", "", ""), "e"));
  assert(!strcmp(classicGradArtworkPick(1, 1, 0, 1, "p", "t", "d", "", "", ""), "d"));
  assert(!strcmp(classicGradArtworkPick(1, 1, 0, 0, "", "t", "d", "", "", ""), "t"));
  assert(!strcmp(classicGradArtworkPick(0, 0, 1, 0, "", "", "", "", "c", "h"), "c"));
  assert(!strcmp(classicGradArtworkPick(0, 0, 1, 1, "", "", "", "", "c", "h"), "h"));

  // State machine: 140 ms debounce, 360 ms single retry, two alternating layers,
  // hero clear, reduced motion snap, and disabled clear.
  ClassicGradEstado st;
  memset(&st, 0, sizeof st);
  st.atual = -1;
  gResolveCalls = 0; gResolveReady = 0;
  gResolveColor[0] = 0.8f; gResolveColor[1] = 0.2f; gResolveColor[2] = 0.3f;

  // Superseded focus before 140 ms only resolves the latest card.
  classicGradAgendar(&st, 0, "https://example/0.jpg", "tt0|Zero|movie", 0, 100);
  classicGradAgendar(&st, 0, "https://example/1.jpg", "tt1|One|movie", 0, 150);
  classicGradAvancar(&st, 1, 289, 0.016f, 0, stubResolver);
  assert(gResolveCalls == 0 && st.atual == -1);
  // First attempt at 140 ms fails -> arms single 360 ms retry (does not fall back yet).
  classicGradAvancar(&st, 1, 290, 0.016f, 0, stubResolver);
  assert(gResolveCalls == 1 && st.retryPend == 1 && st.hasPend == 1 && st.atual == -1);
  // Before retry deadline: no second call.
  classicGradAvancar(&st, 1, 649, 0.016f, 0, stubResolver);
  assert(gResolveCalls == 1);
  // Retry succeeds at +360 ms -> activates first layer.
  gResolveReady = 1;
  classicGradAvancar(&st, 1, 650, 0.05f, 0, stubResolver);
  assert(gResolveCalls == 2 && !st.hasPend && st.atual == 0);
  assert(nearf(st.cor[0][0], 0.8f, 1e-5f));
  assert(st.alfa[0] > 0.0f && st.alfa[0] < 1.0f);

  // Next distinct color flips to the second layer (1) and snaps on reduced motion.
  gResolveColor[0] = 0.2f; gResolveColor[1] = 0.6f; gResolveColor[2] = 0.9f;
  classicGradAgendar(&st, 0, "https://example/2.jpg", "tt2|Two|movie", 1, 700);
  classicGradAvancar(&st, 1, 840, 0.016f, 1, stubResolver);
  assert(st.atual == 1 && st.rtl[1] == 1);
  assert(nearf(st.alfa[1], 1.0f, 1e-5f) && nearf(st.alfa[0], 0.0f, 1e-5f));

  // Failed retry falls back deterministically to seed color.
  gResolveReady = 0;
  classicGradAgendar(&st, 0, "https://example/miss.jpg", "tt3|Miss|movie", 0, 900);
  classicGradAvancar(&st, 1, 1040, 0.016f, 1, stubResolver);
  assert(st.retryPend == 1);
  classicGradAvancar(&st, 1, 1400, 0.016f, 1, stubResolver);
  assert(!st.hasPend && st.atual == 0);
  classicGradSeedColor("tt3|Miss|movie", fb, rgb);
  assert(nearf(st.cor[0][0], rgb[0], 0.01f));

  // Hero and disabled clear layers immediately.
  classicGradAgendar(&st, 0, "https://example/miss.jpg", "tt3|Miss|movie", 0, 1410);
  assert(!st.hasPend);
  char longPoster[1200];
  memset(longPoster, 'a', sizeof longPoster - 1);
  longPoster[sizeof longPoster - 1] = 0;
  classicGradAgendar(&st, 0, longPoster, "long", 0, 1420);
  classicGradAgendar(&st, 0, longPoster, "long", 0, 1430);
  assert(st.pendEm == 1420 && !strcmp(st.urlPend, longPoster));
  classicGradAgendar(&st, 1, "", "", 0, 1500);
  assert(!st.ativo && st.atual == -1 && st.alfa[0] == 0.0f && st.alfa[1] == 0.0f);
  classicGradAgendar(&st, 0, "", "tt4|Four|movie", 0, 1600);
  classicGradAvancar(&st, 1, 1740, 0.016f, 1, stubResolver);
  assert(st.ativo && st.atual == 0);
  classicGradAvancar(&st, 0, 1750, 0.016f, 1, stubResolver);
  assert(!st.ativo && st.atual == -1 && st.alfa[0] == 0.0f);
  puts("PASS home182 T238/R01 classicFocusGradient");
}

static void testClassicHeroAndGrid(void) {
  // T274: Classic hero stays auto-rotating even after Left key (manual change).
  experiencia_escolher_layout(EXP_ESCOLHA_CLASSICO);
  assert(classicoOficial());
  heroAutoDesligado = 0;
  heroAtual = 1;
  heroDesejado = -1;
  heroSetN = 2; heroSet[0] = 0; heroSet[1] = 1;
  heroSetFilRev = fil_revisao();
  heroSetCat = cat_n();
  heroSetNFil = nFileiras;
  heroSetOcultaVistos = ajustes_ocultar_filmes_vistos();
  heroSetItensRev = heroSetOcultaVistos ? cat_revisao_itens() : 0;
  heroSetRev = 1;
  SDL_Event e = {0};
  e.type = SDL_KEYDOWN;
  e.key.keysym.sym = SDLK_LEFT;
  focoHero = 1;
  Uint32 before = SDL_GetTicks();
  home_evento_(&e);
  assert((Uint32)(heroTrocaEm - before) >= 10000u);
  assert((Uint32)(heroTrocaEm - SDL_GetTicks()) <= 10000u);
  assert(heroAutoDesligado == 0);
  assert(heroDesejado == 0);

  // Non-classic layout still pauses auto-rotation on Left key.
  experiencia_escolher_layout(EXP_ESCOLHA_MODERNO);
  assert(!classicoOficial());
  heroAutoDesligado = 0;
  heroAtual = 1;
  heroDesejado = -1;
  focoHero = 1;
  home_evento_(&e);
  assert(heroAutoDesligado == 1);

  // T264: Grid column bounds and row count helper.
  experiencia_escolher_layout(EXP_ESCOLHA_GRADE);
  assert(gridOficial());
  int cols = gridColunas();
  assert(cols >= 1 && cols <= 8);
  assert(gridMaxLinhas() == 2 || gridMaxLinhas() == 3);
  puts("PASS home182 T274/T264 classicHeroAndGrid");
}
#endif

static void testCwLive(void) {
  static CatItem seed[] = {
    {.imdb="tt001", .tipo="channel"},
    {.imdb="tt002", .tipo="tv", .temporada=0, .episodio=1},
    {.imdb="tt003", .tipo="TV"},
    {.imdb="tt004", .tipo="movie"},
    {.imdb="tt005", .tipo="stream"},
    {.imdb="tt006", .tipo="series", .temporada=1, .episodio=2},
  };
  CatFileira rows[] = {
    {.chave="continue_watching", .titulo="Continue Watching", .ini=0, .n=4},
    {.chave="upcoming_section", .titulo="Next Up", .ini=4, .n=2}
  };
  cat_definir_tudo(seed, 6, rows, 2);
  sincronizarFileiras();
  int seen = 0;
  for (int r=0; r<nFileiras; ++r) {
    Fileira *row = &fileiras[r];
    if (!strcmp(row->chave, "continue_watching")) {
      assert(row->n == 2 && fileiraItemIndice(row, 0) == 1 && fileiraItemIndice(row, 1) == 3);
      seen |= 1;
    } else if (!strcmp(row->chave, "upcoming_section")) {
      assert(row->n == 1 && fileiraItemIndice(row, 0) == 5);
      seen |= 2;
    }
  }
  assert(seen == 3);
  puts("PASS home182 T304 live Continue Watching and Next Up");
}

int main(void) {
  const char *esperado = getenv("NUVIO_DADOS");
  assert(esperado && esperado[0]);
  dados_iniciar(".");
  if (strcmp(dados_dir(), esperado)) {
    fprintf(stderr, "ABORT: dados_dir()=%s != NUVIO_DADOS=%s\n", dados_dir(), esperado);
    return 1;
  }
  testCwLive();
  testCatalogRowTitle();
  testModernRowFade();
#ifdef NV_TPK_NUVIO_HOME
  experiencia_perfil_carregar(1);
  testClassicFocusGradient();
  testClassicHeroAndGrid();
#else
  puts("PASS home182 flag=off smoke");
#endif
  return 0;
}
