#include "teclavoltar.h"
#include <assert.h>
static int delivered;
static Uint32 now;
#define SDL_GetTicks() now
#define player_aberto() 1
#ifdef NV_TPK_NUVIO_HOME
static int ambienteSuspenso;
#define descanso_ambiente_marcar_acordou() ((void)0)
#define descanso_engolir_keyup() 0
#define descanso_engolir_keyup_cancelar() ((void)0)
#endif
#include "guard.inc"

int main(void) {
  SDL_Event back = { .type = SDL_KEYDOWN };
  back.key.keysym.sym = SDLK_ESCAPE;
  SDL_Event events[] = {
    {.window = {.type=SDL_WINDOWEVENT, .event=SDL_WINDOWEVENT_FOCUS_LOST}},
    {.window = {.type=SDL_WINDOWEVENT, .event=SDL_WINDOWEVENT_HIDDEN}},
    {.type=SDL_APP_WILLENTERBACKGROUND}, {.type=SDL_APP_DIDENTERBACKGROUND}
  };
  SDL_Event visible = {.window = {.type=SDL_WINDOWEVENT, .event=SDL_WINDOWEVENT_SHOWN}};
  for (unsigned i = 0; i < sizeof events / sizeof *events; i++) {
    delivered = 0;
    now += 2000;
    app_evento(&back);
    app_evento(&visible);
    now += 10;
    app_evento(&back);
    assert(delivered == 1);
    app_evento(&events[i]);
#ifdef NV_TPK_NUVIO_HOME
    if (events[i].type == SDL_WINDOWEVENT) {
      app_evento(&back); // Wake-only press remains consumed.
      assert(delivered == 1);
    }
#endif
    now += 10;
    app_evento(&back);
    assert(delivered == 2);
    back.key.repeat = 1;
    app_evento(&back);
    assert(delivered == 2);
    back.key.repeat = 0;
  }
  return 0;
}
