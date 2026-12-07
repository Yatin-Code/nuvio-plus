#include "explorar.h"
#include <SDL2/SDL.h>
#include <assert.h>
#include <string.h>

static void tecla(SDL_Keycode k) {
  SDL_Event e;
  memset(&e, 0, sizeof e);
  e.type = SDL_KEYDOWN;
  e.key.keysym.sym = k;
  explorar_evento(&e);
}

int main(void) {
  explorar_iniciar();
#ifdef NV_TPK_NUVIO_HOME
  explorar_abrir_discover(1);
  // The first OK opens the focused Type picker. Back closes that picker before
  // leaving Discover; a second Back returns to the Search/router caller.
  tecla(SDLK_RETURN);
  tecla(SDLK_ESCAPE);
  assert(!explorar_quer_sair());
  tecla(SDLK_ESCAPE);
  assert(explorar_quer_sair());
#else
  // Legacy Explore remains the original climate portal and exits on Back.
  tecla(SDLK_ESCAPE);
  assert(explorar_quer_sair());
#endif
  explorar_encerrar();
  return 0;
}
