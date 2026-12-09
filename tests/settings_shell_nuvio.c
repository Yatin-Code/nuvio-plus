// CHECKPOINT 26: official Settings section order and nav/content focus return.
#include "../src/ajustes.c"
#include <assert.h>
#include <sys/stat.h>

#ifdef NV_TPK_NUVIO_HOME
static void key(SDL_Keycode k) {
  SDL_Event e = {0}; e.type = SDL_KEYDOWN; e.key.keysym.sym = k;
  clone02Evento(&e);
}
static void app_key(SDL_Keycode k) {
  SDL_Event e = {0}; e.type = SDL_KEYDOWN; e.key.keysym.sym = k;
  ajustes_evento(&e);
}

int main(void) {
  int i, zona, ok, sidebar, themeSaved, fontSaved, languageSaved;
  char dir[1024];
  static const char *const expected[] = {
    "Account", "Profiles", "Watch party", "Appearance", "Ambient Mode", "Layout",
    "Content & Discovery", "Integration", "Streams", "Playback", "Tracking",
    "Advanced", "About"
  };
  assert(CLONE02_META_N == 14 && CLONE02_N == 13 && clone02SecoesN() == 13);
  for (i = 0; i < clone02SecoesN(); i++) assert(!strcmp(clone02Entrada(i), expected[i]));
  assert(clone02TemaAlvo(0) == -1); // Custom remains preview-only without a native custom-color preference.
  assert(!strcmp(clone02Subtitulo(6), "Add-ons, plugins, catalogs, and discovery sources"));
  assert(!strcmp(clone02TituloSecao(12), "About"));

  // Use a disposable native settings directory for persisted preference tests.
  snprintf(dir, sizeof dir, "%s/settings", getenv("NUVIO_DADOS"));
  assert(mkdir(dir, 0700) == 0);
  assert(setenv("NUVIO_DADOS", dir, 1) == 0);
  assert(SDL_Init(SDL_INIT_TIMER) == 0);
  dados_iniciar(dir);
  ajustes_dir(dir);
  ajustes_iniciar(); assert(gravar());
  clone02Reiniciar();
  clone02Estado(&i, &zona, NULL, NULL);
  assert(i == 3 && zona == 0); // Appearance is the official initial section (Watch party precedes it).
  key(SDLK_RIGHT); clone02Estado(&i, &zona, NULL, NULL); assert(i == 3 && zona == 1);
  { int before = valor[AJ_TEMA];
    app_key(SDLK_RIGHT);
    assert(clone02TemaFoco == 3 && valor[AJ_TEMA] == before); // Custom-first rail: theme 0 starts at focus 2
    app_key(SDLK_RETURN);
    assert(valor[AJ_TEMA] == 1); // ordered palette action persists the native setting
    themeSaved = valor[AJ_TEMA];
  }
  app_key(SDLK_ESCAPE);
  assert(ajustes_quer_sair() && ajustes_clone03_quer_sidebar() == 1);
  assert(ajustes_clone03_quer_sidebar() == 0); // app.c consumes the request once.
  // Back from the nav rail uses the same app-sidebar route as Back from content.
  clone02Reiniciar(); app_key(SDLK_ESCAPE);
  assert(ajustes_quer_sair() && ajustes_clone03_quer_sidebar() == 1);
  assert(ajustes_clone03_quer_sidebar() == 0);

  ajustes_abrir_no_guia(0);
  ajustes_iniciar();
  assert(guiaAberto);
  app_key(SDLK_ESCAPE);
  assert(!guiaAberto && !ajustes_quer_sair());

  // Font and language actions open the existing native preference editors.
  // Action rows: 0 themes, 1 AMOLED, 2 surfaces (AMOLED on), then Font/Language.
  clone02Reiniciar(); app_key(SDLK_RIGHT); app_key(SDLK_DOWN); app_key(SDLK_DOWN); app_key(SDLK_RETURN);
  assert(clone02Native && uxEditor && uxOp == AJ_FONTE_UI);
  { int before = valor[AJ_FONTE_UI];
    app_key(SDLK_DOWN); assert(uxPendente != before);
    app_key(SDLK_RETURN); assert(!uxEditor && valor[AJ_FONTE_UI] == uxPendente);
    fontSaved = valor[AJ_FONTE_UI];
    app_key(SDLK_ESCAPE); app_key(SDLK_ESCAPE); assert(!clone02Native);
  }
  app_key(SDLK_RIGHT); app_key(SDLK_DOWN); app_key(SDLK_DOWN); app_key(SDLK_DOWN); app_key(SDLK_RETURN);
  assert(clone02Native && uxEditor && uxOp == AJ_IDIOMA);
  { int before = valor[AJ_IDIOMA];
    app_key(SDLK_DOWN); assert(uxPendente != before);
    app_key(SDLK_RETURN); assert(!uxEditor && valor[AJ_IDIOMA] == uxPendente);
    languageSaved = valor[AJ_IDIOMA];
    app_key(SDLK_ESCAPE); app_key(SDLK_ESCAPE); assert(!clone02Native);
  }
  clone02Reiniciar();

  // The official essential profile hides Streams, but preserves later entries.
  experiencia_perfil_carregar(1);
  assert(experiencia_conta_aplicar(EXP_MODO_ESSENCIAL, 1, 0, 0, 0, 0, 0, 0) == 1);
  clone02Reiniciar();
  assert(clone02SecoesN() == 12);
  assert(!strcmp(clone02Entrada(8), "Playback") && !strcmp(clone02Entrada(11), "About"));
  assert(!clone02Entrada(12)[0]);
  for (i = 0; i < 8; i++) key(SDLK_DOWN);
  clone02Estado(&i, &zona, NULL, NULL); assert(i == 11 && !strcmp(clone02Entrada(i), "About"));
  assert(experiencia_conta_aplicar(EXP_MODO_AVANCADO, 1, 0, 0, 0, 0, 0, 0) == 1);
  clone02Reiniciar();
  for (i = 0; i < 12; i++) key(SDLK_DOWN);
  clone02Estado(&i, &zona, &ok, &sidebar);
  assert(i == 12 && zona == 0);
  key(SDLK_DOWN); clone02Estado(&i, &zona, NULL, NULL); assert(i == 12);
  key(SDLK_RIGHT); clone02Estado(&i, &zona, NULL, NULL); assert(i == 12 && zona == 1);
  key(SDLK_LEFT); clone02Estado(&i, &zona, NULL, NULL);
  assert(i == 12 && zona == 0); // Left returns from content to the nav rail.

  // Layout section opens the existing Home layout editor and persists through
  // the profile-backed official layout API without changing Experience state.
  experiencia_perfil_carregar(1);
  valor[AJ_HOME_LAYOUT] = HOME_LAYOUT_DINAMICA;
  assert(experiencia_layout_oficial() == EXP_ESCOLHA_NENHUMA);
  assert(ajustes_home_layout() == HOME_LAYOUT_MODERNA && uxValorAtual(AJ_HOME_LAYOUT) == 0);
  assert(valor[AJ_HOME_LAYOUT] == HOME_LAYOUT_DINAMICA);
  valor[AJ_HOME_LAYOUT] = HOME_LAYOUT_MODERNA; // restore the persisted baseline
  experiencia_conta_aplicar(EXP_MODO_ESSENCIAL, 1, 1, 1,
                           EXP_ESCOLHA_CLASSICO, 1, 1, 1);
  assert(experiencia_layout_oficial() == EXP_ESCOLHA_CLASSICO);
  clone02Reiniciar();
  for (i = clone02IndiceAparencia(); i < clone02IndiceLayout(); i++) app_key(SDLK_DOWN);
  app_key(SDLK_RIGHT); app_key(SDLK_RETURN);
  assert(clone02Native && uxEditor && uxOp == AJ_HOME_LAYOUT);
  { int savedMode = experiencia_modo();
    int savedSkipped = experiencia_addon_desprezado();
    assert(uxOriginal == 2 && uxPendente == 2); // seeded from official Classic selection
    app_key(SDLK_UP); // Classic -> Grid in the bounded three-option editor
    assert(uxPendente == 1);
    app_key(SDLK_RETURN);
    assert(!uxEditor && experiencia_layout_oficial() == EXP_ESCOLHA_GRADE);
    assert(ajustes_home_layout_grid_oficial());
    assert(experiencia_modo() == savedMode && experiencia_addon_desprezado() == savedSkipped);
    assert(experiencia_layout_gravado());
    assert(valor[AJ_HOME_LAYOUT] == HOME_LAYOUT_MODERNA);
    { int saved = valor[AJ_HOME_LAYOUT];
      app_key(SDLK_ESCAPE); app_key(SDLK_ESCAPE);
      assert(!clone02Native && clone02Indice == 5 && clone02Zona == 0);
      ajustes_encerrar(); ajustes_iniciar();
      assert(valor[AJ_HOME_LAYOUT] == saved);
      assert(valor[AJ_TEMA] == themeSaved);
      assert(valor[AJ_FONTE_UI] == fontSaved && valor[AJ_IDIOMA] == languageSaved);
      experiencia_perfil_carregar(1); // reload the on-disk account profile
      assert(experiencia_layout_oficial() == EXP_ESCOLHA_GRADE);
      assert(ajustes_home_layout_grid_oficial());
      assert(experiencia_modo() == savedMode && experiencia_addon_desprezado() == savedSkipped);
    }
  }
  /* Account/Profiles hide away from the primary profile; Essential also hides
     Streams while keeping every later section reachable. */
  perfis_definir_ativo(2);
  experiencia_perfil_carregar(2);
  clone02Reiniciar();
  assert(clone02SecoesN() == 11 && !strcmp(clone02Entrada(0), "Watch party") && !strcmp(clone02Entrada(1), "Appearance"));
  assert(!strcmp(clone02Entrada(6), "Streams") && !strcmp(clone02Entrada(7), "Playback"));
  assert(experiencia_conta_aplicar(EXP_MODO_ESSENCIAL, 1, 0, 0, 0, 0, 0, 0) == 1);
  clone02Reiniciar();
  assert(clone02SecoesN() == 10 && !strcmp(clone02Entrada(6), "Playback"));
  assert(!strcmp(clone02Entrada(9), "About") && !clone02Entrada(10)[0]);
  assert(experiencia_conta_aplicar(EXP_MODO_AVANCADO, 1, 0, 0, 0, 0, 0, 0) == 1);
  perfis_definir_ativo(1);
  experiencia_perfil_carregar(1);
  puts("settings_shell_nuvio: conditional sections, theme palette, Back sidebar, Font/Language editors, Layout save/reload OK");
  return 0;
}
#else
int main(void) {
  puts("settings_shell_nuvio: Legacy flag-off smoke OK");
  return 0;
}
#endif
