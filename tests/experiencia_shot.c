// Choose-experience screen (step 11): the mode stage (Essential focused,
// then Advanced) and the layout stage after choosing Advanced. Committed
// shot scene for the 11.1 visual gate — the slice that measured the title and
// subtitle typography used a throwaway harness; this one stays in the tree.
// Extra de rede: the screen draws from local state only (ajustes_acento and
// the wordmark texture come from the local data dir).
#include "experiencia.h"
#include "logoapp.h"
#include "dados.h"
#include "gfx.h"
#include "gl_compat.h"
#include "text.h"
#include "tex_cache.h"
#include <SDL2/SDL_image.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { WIDTH = 1920, HEIGHT = 1080 };

static void evento(SDL_Keycode k) {
  SDL_Event e;
  memset(&e, 0, sizeof e);
  e.type = SDL_KEYDOWN;
  e.key.keysym.sym = k;
  experiencia_evento(&e);
}
static void quadro(SDL_Window *win, const char *dir, const char *nome) {
  for (int q = 0; q < 12; q++) {
    SDL_PumpEvents();
    txt_novo_quadro(); tex_novo_quadro(); tex_bombear(8); gfx_novo_quadro();
    glClearColor(.05f, .05f, .06f, 1); glClear(GL_COLOR_BUFFER_BIT);
    experiencia_desenhar(SDL_GetTicks());
    if (q == 11) {
      unsigned char *pixels = malloc((size_t)WIDTH * HEIGHT * 4);
      SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, WIDTH, HEIGHT, 32, SDL_PIXELFORMAT_RGBA32);
      char path[1024];
      assert(pixels && s);
      glReadPixels(0, 0, WIDTH, HEIGHT, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
      assert(glGetError() == GL_NO_ERROR);
      for (int y = 0; y < HEIGHT; y++)
        memcpy((char *)s->pixels + y * s->pitch,
               pixels + (size_t)(HEIGHT - 1 - y) * WIDTH * 4, (size_t)WIDTH * 4);
      snprintf(path, sizeof path, "%s/%s.png", dir, nome);
      assert(IMG_SavePNG(s, path) == 0);
      printf("PNG: %s\n", path);
      SDL_FreeSurface(s); free(pixels);
    }
    SDL_GL_SwapWindow(win);
  }
}
int main(int argc, char **argv) {
  SDL_Window *win;
  assert(argc == 3);
  assert(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) == 0);
  IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
#ifdef NV_LINUX_DESKTOP
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
#else
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
#endif
  win = SDL_CreateWindow("Nuvio experience shot", 0, 0, WIDTH, HEIGHT,
                         SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
  assert(win);
  SDL_GLContext gl = SDL_GL_CreateContext(win); assert(gl);
  SDL_GL_SetSwapInterval(0);
  glViewport(0, 0, WIDTH, HEIGHT);
  gfx_tamanho_alvo(WIDTH, HEIGHT);
  assert(gfx_iniciar());
  assert(txt_iniciar("deploy/app", 1));
  dados_iniciar(argv[2]);
  tex_iniciar(32);

  logoapp_iniciar("deploy/app/art");
  experiencia_iniciar();
  assert(experiencia_etapa() == EXP_ETAPA_MODO);
  assert(experiencia_foco() == 0 && !experiencia_escolhido());
  quadro(win, argv[1], "00-modo-essencial");
  evento(SDLK_RIGHT);             // Advanced
  assert(experiencia_foco() == 1);
  quadro(win, argv[1], "01-modo-avancado");
  evento(SDLK_RETURN);            // Advanced -> layout stage, focus resets
  assert(experiencia_etapa() == EXP_ETAPA_LAYOUT);
  assert(experiencia_foco() == 0 && experiencia_cartoes() == 3);
  quadro(win, argv[1], "02-layout-moderno");
  evento(SDLK_RIGHT); evento(SDLK_RIGHT);   // Classic
  assert(experiencia_foco() == 2);
  quadro(win, argv[1], "03-layout-classico");
  SDL_GL_DeleteContext(gl);
  SDL_DestroyWindow(win);
  SDL_Quit();
  return 0;
}
