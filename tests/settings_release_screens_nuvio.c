// Normal Settings entry, D-pad focus, scroll reveal, and Back restoration for
// the two release-information screens. The flag-off build keeps its baseline.
#define SDL_MAIN_HANDLED
#define SDL_OpenURL capturar_url
#ifdef NV_TPK_NUVIO_HOME
#define trakt_ativo tracking_trakt_fixture
#define traktauth_comecar tracking_connect_fixture
#define traktauth_desconectar tracking_disconnect_fixture
#define desc_repetir tracking_refresh_fixture
#define desc_refazer_continuar tracking_refresh_fixture
#endif
#include "../src/ajustes.c"
#undef SDL_OpenURL
#undef trakt_ativo
#undef traktauth_comecar
#undef traktauth_desconectar
#undef desc_repetir
#undef desc_refazer_continuar
#include <assert.h>
#include <stdio.h>

#ifdef NV_TPK_NUVIO_HOME
void registro_teste_texto(const char *texto);
int registro_teste_achar(const char *trecho, int ultima);

static int tracking_connected, tracking_connect, tracking_disconnect;
int tracking_trakt_fixture(void) { return tracking_connected; }
void tracking_connect_fixture(void) { tracking_connect++; }
void tracking_disconnect_fixture(void) { tracking_disconnect++; }
void tracking_refresh_fixture(void) {}
static const char *url_aberta;
static int url_resultado;
int SDLCALL capturar_url(const char *url) {
  url_aberta = url;
  return url_resultado;
}

static void key(SDL_Keycode k) {
  SDL_Event e = {0};
  e.type = SDL_KEYDOWN;
  e.key.keysym.sym = k;
  ajustes_evento(&e);
}

#endif

int main(void) {
  assert(SDL_Init(SDL_INIT_TIMER) == 0);
#ifdef NV_TPK_NUVIO_HOME
  const char *data = getenv("NUVIO_TRACKING_TEST_DATA");
  assert(data && *data);
  assert(setenv("NUVIO_DADOS", data, 1) == 0);
  dados_iniciar(data);
  ajustes_dir(data);
  int i;
  clone02Reiniciar();
  for (i = 0; i < clone02SecoesN(); i++) key(SDLK_DOWN);
  assert(clone02EhAbout() && clone02Zona == 0);
  key(SDLK_RIGHT);
  assert(clone02Zona == 1);
  assert(clone02AboutFoco == CLONE02_ABOUT_UPDATE);
  key(SDLK_RETURN);
  if (!strncmp(NV_NUVIO_RELEASE_PAGE, "https://", 8)) {
    assert(url_aberta && !strcmp(url_aberta, NV_NUVIO_RELEASE_PAGE));
  } else assert(!url_aberta);
  key(SDLK_DOWN);
  url_resultado = -1;
  key(SDLK_RETURN);
  assert(url_aberta && !strcmp(url_aberta, "https://nuvio.tv/privacy-policy"));
  assert(clone02AboutLinkFalhou == CLONE02_ABOUT_PRIVACY + 1);
  url_resultado = 0;
  key(SDLK_RETURN);
  assert(!clone02AboutLinkFalhou);
  key(SDLK_DOWN);
  key(SDLK_RETURN);
  assert(clone02ReleaseTela == CLONE02_RELEASE_SUPPORTERS);
  assert(!ajustes_relogio_cabe());
  assert(clone02SupportTab == 2 && clone02SupportEmTab);
  key(SDLK_LEFT); assert(clone02SupportTab == 1);
  key(SDLK_RIGHT); assert(clone02SupportTab == 2);
  /* Retry zone (official focus key retry:<tab>): DOWN from the tabs enters
     it, OK re-attempts the current tab only, UP returns to the tabs. With
     no API client compiled in, the error state stays on screen. */
  assert(!clone02SupportTentativas[0] && !clone02SupportTentativas[1] &&
         !clone02SupportTentativas[2]);
  key(SDLK_DOWN); assert(clone02SupportEmTab == 2 && clone02SupportTab == 2);
  key(SDLK_RETURN); assert(clone02SupportTentativas[2] == 1);
  assert(clone02ReleaseTela == CLONE02_RELEASE_SUPPORTERS && clone02SupportEmTab == 2);
  key(SDLK_RETURN); assert(clone02SupportTentativas[2] == 2);
  assert(!clone02SupportTentativas[0] && !clone02SupportTentativas[1]);
  key(SDLK_UP); assert(clone02SupportEmTab == 1 && clone02SupportTab == 2);
  key(SDLK_LEFT); assert(clone02SupportTab == 1);
  key(SDLK_DOWN); assert(clone02SupportEmTab == 2);
  key(SDLK_RETURN); assert(clone02SupportTentativas[1] == 1 && clone02SupportTentativas[2] == 2);
  key(SDLK_UP); assert(clone02SupportEmTab == 1 && clone02SupportTab == 1);
  key(SDLK_RIGHT); assert(clone02SupportTab == 2);
  /* List/empty states (methods-01 renderTabBody + components-20.css):
     stubbed rows enter the list state, focus moves through the cards and
     clamps, the frame keeps the focused card visible, UP at the first card
     returns to the tabs, and zero rows switch to the official empty copy. */
  key(SDLK_LEFT); key(SDLK_LEFT); assert(clone02SupportTab == 0);
  {
    static const char *const nomes[] = { "Ana", "Bruno", "Carla", "Diego" };
    static const char *const dets[] = { "Apoiador", "Apoiador+", "Apoiador", "" };
    static const char *const det2s[] = { "", "Apoiando o Nuvio desde 2025", "", "" };
    clone02SupportInjetar(0, 4, nomes, dets, det2s);
    assert(clone02SupportEstado[0] == 3 && clone02SupportItem == 0);
    key(SDLK_DOWN); assert(clone02SupportEmTab == 3 && clone02SupportItem == 0);
    key(SDLK_DOWN); assert(clone02SupportItem == 1);
    key(SDLK_DOWN); key(SDLK_DOWN); key(SDLK_DOWN);
    assert(clone02SupportItem == 3);
    key(SDLK_DOWN); assert(clone02SupportItem == 3);
    /* Card tops 0/192/408/600, heights 168/192/168/168; the visible band is
       660px, so the focused bottom card scrolls the frame to exactly 108. */
    assert(clone02SupportScroll == 108);
    key(SDLK_UP); key(SDLK_UP); key(SDLK_UP);
    assert(clone02SupportItem == 0 && clone02SupportScroll == 0);
    key(SDLK_UP); assert(clone02SupportEmTab == 1);
    key(SDLK_RIGHT); assert(clone02SupportEmTab == 1);
    clone02SupportInjetar(1, 0, NULL, NULL, NULL);
    assert(clone02SupportEstado[1] == 2);
    key(SDLK_DOWN); assert(clone02SupportEmTab == 1 && clone02SupportEstado[1] == 2);
  }
  key(SDLK_LEFT); key(SDLK_LEFT); key(SDLK_LEFT);
  assert(!clone02SupportEmTab);
  key(SDLK_RETURN); assert(apoioAberto);
  key(SDLK_AC_BACK); assert(!apoioAberto);
  assert(clone02ReleaseTela == CLONE02_RELEASE_SUPPORTERS);
  key(SDLK_AC_BACK);
  assert(clone02ReleaseTela == CLONE02_RELEASE_NONE);
  assert(clone02EhAbout() && clone02Zona == 1 && clone02AboutFoco == CLONE02_ABOUT_SUPPORT);

  key(SDLK_DOWN); assert(clone02AboutFoco == CLONE02_ABOUT_LICENSES);
  key(SDLK_UP); assert(clone02AboutFoco == CLONE02_ABOUT_SUPPORT);
  key(SDLK_DOWN); assert(clone02AboutFoco == CLONE02_ABOUT_LICENSES);
  key(SDLK_RETURN);
  assert(clone02ReleaseTela == CLONE02_RELEASE_LICENSES && clone02LicencaFoco == 0);
  assert(!ajustes_relogio_cabe());
  key(SDLK_RETURN);
  assert(url_aberta && !strcmp(url_aberta, "https://github.com/NuvioMedia/NuvioTVSmart"));
  key(SDLK_DOWN); key(SDLK_RETURN);
  assert(!strcmp(url_aberta, "https://www.themoviedb.org"));
  for (i = 0; i < CLONE02_LICENCA_N; i++) key(SDLK_DOWN);
  assert(clone02LicencaFoco == CLONE02_LICENCA_N - 1 && clone02LicencaScroll > 0.0f);
  url_aberta = NULL;
  key(SDLK_RETURN); assert(!url_aberta);
  for (i = 0; i < CLONE02_LICENCA_N; i++) key(SDLK_UP);
  assert(clone02LicencaFoco == 0 && clone02LicencaScroll == 0.0f);
  key(SDLK_AC_BACK);
  assert(clone02ReleaseTela == CLONE02_RELEASE_NONE);
  assert(clone02EhAbout() && clone02Zona == 1 && clone02AboutFoco == CLONE02_ABOUT_LICENSES);

  key(SDLK_DOWN);
  assert(clone02AboutFoco == CLONE02_ABOUT_DEBUG);
  registro_teste_texto("[video] playback started\n[video] erro https://example.invalid/sample-path\n");
  key(SDLK_RETURN);
  assert(registro_aberto());
  assert(registro_teste_achar("playback started", 0) == -1);
  assert(registro_teste_achar("example.invalid/…", 0) == 0);
  assert(registro_teste_achar("sample-path", 0) == -1);
  SDL_Event back = {0};
  back.type = SDL_KEYDOWN;
  back.key.keysym.sym = SDLK_AC_BACK;
  assert(registro_evento(&back) && !registro_aberto());
  back.type = SDL_KEYUP;
  assert(registro_evento(&back));
  assert(clone02AboutFoco == CLONE02_ABOUT_DEBUG);
  key(SDLK_RETURN);
  assert(registro_aberto());
  SDL_Event up = {0};
  up.type = SDL_KEYDOWN;
  up.key.keysym.sym = SDLK_UP;
  assert(registro_evento(&up));
  up.key.keysym.sym = SDLK_RETURN;
  assert(registro_evento(&up) && !registro_aberto());
  key(SDLK_AC_BACK);
  assert(sair && ajustes_clone03_quer_sidebar());

  clone02Reiniciar();
  for (i = 0; i < clone02SecoesN() && !clone02EhTracking(); i++) key(SDLK_DOWN);
  assert(clone02EhTracking());
  key(SDLK_RIGHT); key(SDLK_RETURN);
  assert(clone02ReleaseTela == CLONE02_RELEASE_TRACKING && !ajustes_relogio_cabe());
  if (clone02TraktFoco == TRACK_MDBLIST) key(SDLK_DOWN);
  assert(clone02TraktFoco == TRACK_TRAKT);
  key(SDLK_RETURN);
  assert(clone02TraktDialog == TRACK_TRAKT && clone02TraktDialogFoco == 1);
  key(SDLK_RETURN);
  assert(!tracking_connect && !tracking_disconnect && clone02TraktDialog < 0);
  key(SDLK_RETURN); key(SDLK_UP);
  tracking_connected = 1;
  key(SDLK_RETURN);
  assert(!tracking_connect && !tracking_disconnect);
  key(SDLK_RETURN); key(SDLK_UP); key(SDLK_RETURN);
  assert(tracking_disconnect == 1 && !tracking_connect);
  tracking_connected = 0;
  key(SDLK_RETURN); key(SDLK_UP); key(SDLK_RETURN);
  assert(tracking_connect == 1);
  key(SDLK_DOWN); key(SDLK_DOWN);
  assert(clone02TraktFoco == TRACK_LIBRARY);
  key(SDLK_RETURN);
  assert(clone02TraktDialog == TRACK_LIBRARY);
  key(SDLK_AC_BACK);
  assert(clone02TraktDialog < 0 && clone02TraktFoco == TRACK_LIBRARY);
  key(SDLK_DOWN); key(SDLK_RETURN);
  assert(clone02TraktDialog == TRACK_PROGRESS);
  if (clone02TraktDialogFoco == 0) key(SDLK_DOWN);
  key(SDLK_RETURN);
  assert(clone02TraktDialog < 0 && ajustes_cw_fonte() == AJ_CWF_CONTA);
  valor[AJ_CW_FONTE] = AJ_CWF_AMBAS;
  ajustes_dir(data);
  assert(ajustes_cw_fonte() == AJ_CWF_CONTA);
  key(SDLK_AC_BACK);
  assert(clone02ReleaseTela == CLONE02_RELEASE_NONE && clone02EhTracking() && clone02Zona == 1);
  puts("settings_release_screens_nuvio: About, Tracking, URL dispatch, account confirmation and Back passed");
#else
  assert(!ajustes_teste_quadro("release-about"));
  puts("settings_release_screens_nuvio: flag-off release routes are absent");
#endif
  SDL_Quit();
  return 0;
}
