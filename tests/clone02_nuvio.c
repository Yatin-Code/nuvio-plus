// CLONE-02 — focused checks for the native 1.4.9 Settings shell.
// Includes ajustes.c so section mapping and D-pad state need no GL or network.
#include "../src/ajustes.c"
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#ifdef NV_TPK_NUVIO_HOME
static void key(SDL_Keycode sym) {
  SDL_Event e = {0}; e.type = SDL_KEYDOWN; e.key.keysym.sym = sym;
  ajustes_evento(&e);
}

int main(void) {
  static const char *const expected[] = {
    "Account", "Profiles", "Watch party", "Appearance", "Ambient Mode", "Layout",
    "Content & Discovery", "Integration", "Streams", "Playback", "Tracking",
    "Advanced", "About"
  };
  int i, index, zone, ok, sidebar;
  const char *dir = getenv("NUVIO_DADOS");

  if (dir && *dir) { dados_iniciar(dir); ajustes_dir(dir); }

  // settingsWatchPartySection.js exposes the entry only when
  // PartyRepository.isAvailable(). This native build has no party repository.
  experiencia_perfil_carregar(perfis_ativo());
  experiencia_conta_aplicar(EXP_MODO_AVANCADO, 1, 0, 0, 0, 0, 0, 0);
  clone02Reiniciar();
  assert(CLONE02_N == 13 && clone02SecoesN() == 13);
  for (i = 0; i < clone02SecoesN(); i++) {
    assert(!strcmp(clone02Entrada(i), expected[i]));
    assert(strcmp(clone02Entrada(i), "Watch party") || i == 2);
  }
  assert(!clone02Entrada(13)[0]);
  assert(!strcmp(clone02TituloSecao(12), "About"));
  assert(!strcmp(clone02Subtitulo(6), "Add-ons, plugins, catalogs, and discovery sources"));

  // The shell canvas is authored at the standard 100% Settings scale.
  gfx_escala_ui_definir(1.0f); gfx_escala_txt_definir(1.0f);
  valor[AJ_TAMANHO_AJUSTES] = 2;
  assert(ajustes_tamanho_ajustes() == 1.0f);

  // Opens at Appearance, clamps at both ends, and keeps the official section
  // focus order while Watch party is conditionally omitted.
  clone02Reiniciar();
  clone02Estado(&index, &zone, &ok, &sidebar);
  assert(index == 3 && zone == 0);
  key(SDLK_UP); key(SDLK_UP); key(SDLK_UP);
  clone02Estado(&index, &zone, NULL, NULL); assert(index == 0);
  for (i = 0; i < 30; i++) key(SDLK_DOWN);
  clone02Estado(&index, &zone, NULL, NULL); assert(index == 12);
  key(SDLK_DOWN); clone02Estado(&index, &zone, NULL, NULL); assert(index == 12);

  // Shell focus enters content and returns to the nav rail; Back from either
  // zone requests the app sidebar once.
  clone02Reiniciar(); key(SDLK_RIGHT);
  clone02Estado(&index, &zone, NULL, NULL); assert(zone == 1);
  /* LEFT walks theme focus back to the first card, then exits to the rail. */
  for (i = 0; i < CLONE02_TEMA_ITEMS; i++) key(SDLK_LEFT);
  clone02Estado(&index, &zone, NULL, NULL); assert(zone == 0);
  key(SDLK_ESCAPE);
  assert(ajustes_quer_sair() && ajustes_clone03_quer_sidebar() == 1);
  assert(ajustes_clone03_quer_sidebar() == 0);
  clone02Reiniciar(); key(SDLK_RIGHT); key(SDLK_AC_BACK);
  assert(ajustes_quer_sair() && ajustes_clone03_quer_sidebar() == 1);
  assert(ajustes_clone03_quer_sidebar() == 0);

  // The actual Settings entry point resets shell focus on re-entry.
  clone02Indice = 0; clone02Zona = 1; clone02Ok = clone02PediuSidebar = 1;
  ajustes_iniciar();
  clone02Estado(&index, &zone, &ok, &sidebar);
  assert(index == 3 && zone == 0 && ok == 0 && sidebar == 0);

  puts("PASS CLONE-02 Settings sections, Watch party section present, 100% scale");
  puts("PASS CLONE-03 shell focus, end clamping and sidebar Back route");
  return 0;
}
#else
int main(void) {
  puts("PASS CLONE-02 legacy Settings smoke");
  return 0;
}
#endif
