// Checkpoint 26: Settings -> Content & Discovery -> Addons route and return.
#include "../src/ajustes.c"
#include <assert.h>
#include <sys/stat.h>

#ifdef NV_TPK_NUVIO_HOME
static void app_key(SDL_Keycode k) {
  SDL_Event e = {0};
  e.type = SDL_KEYDOWN;
  e.key.keysym.sym = k;
  ajustes_evento(&e);
}

int main(void) {
  char dir[1024];
  int i, index, zone;
  SDL_Event e = {0};

  assert(!strcmp(clone02AddonsTitulo(), "Addons"));
  assert(!strcmp(clone02AddonsSubtitulo(),
                 "Manage add-ons, catalog order, and collections"));
  snprintf(dir, sizeof dir, "%s/settings", getenv("NUVIO_DADOS"));
  assert(mkdir(dir, 0700) == 0);
  assert(setenv("NUVIO_DADOS", dir, 1) == 0);
  assert(SDL_Init(SDL_INIT_TIMER) == 0);
  dados_iniciar(dir);
  ajustes_dir(dir);
  assert(ajustes_iniciar());

  // Follow the visible nav to Content & Discovery. The official row order is
  // Media servers first, then Addons.
  clone02Reiniciar();
  index = clone02IndiceConteudo();
  assert(index >= 0 && clone02SecaoFonte(index) == 6);
  for (i = clone02Indice; i < index; i++) app_key(SDLK_DOWN);
  assert(clone02Indice == index && clone02Zona == 0);
  app_key(SDLK_RIGHT);
  assert(clone02Indice == index && clone02Zona == 1);
  app_key(SDLK_DOWN);
  assert(clone02ConteudoFoco == 1);
  app_key(SDLK_RETURN);

  // app.c consumes this one-shot signal, opens the existing add-ons route,
  // and returns through ajustes_voltar_de_lista(0) before reinitializing Settings.
  assert(ajustes_pediu_addons() == 1);
  assert(ajustes_pediu_addons() == 0);
  addonsui_abrir();
  ajustes_encerrar();
  e.type = SDL_KEYDOWN;
  e.key.keysym.sym = SDLK_ESCAPE;
  addonsui_evento(&e);
  assert(addonsui_quer_sair() == 1);
  assert(addonsui_quer_sair() == 0);
  ajustes_voltar_de_lista(0);
  assert(ajustes_iniciar());
  clone02Estado(&i, &zone, NULL, NULL);
  assert(i == index && zone == 1 && !clone02Native && clone02ConteudoFoco == 1);

  // Back from the returned content row follows the existing sidebar signal.
  app_key(SDLK_ESCAPE);
  assert(ajustes_quer_sair());
  assert(ajustes_clone03_quer_sidebar() == 1);
  assert(ajustes_clone03_quer_sidebar() == 0);

  puts("settings_addons_entry_nuvio: Addons route signal, official copy, return focus and Back pass");
  return 0;
}
#else
int main(void) {
  puts("settings_addons_entry_nuvio: Legacy flag-off smoke OK");
  return 0;
}
#endif
