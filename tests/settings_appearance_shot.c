// Local 1920x1080 capture of the opt-in native Settings renderer.
// No account, server, package build, or persistent data directory is used.
#include "ajustes.h"
#include "ajustes_ux.h"
#include "gfx.h"
#include "text.h"
#include "tex_cache.h"
#include <SDL2/SDL.h>
#include <SDL2/SDL_image.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void key(SDL_Keycode k) {
  SDL_Event e = {0};
  e.type = SDL_KEYDOWN;
  e.key.keysym.sym = k;
  ajustes_evento(&e);
}

static void capture(const char *path) {
  unsigned char *pixels = malloc(1920u * 1080u * 4u);
  SDL_Surface *surface;
  int y;
  assert(pixels);
  glReadPixels(0, 0, 1920, 1080, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
  surface = SDL_CreateRGBSurfaceWithFormat(0, 1920, 1080, 32, SDL_PIXELFORMAT_RGBA32);
  assert(surface);
  for (y = 0; y < 1080; y++)
    memcpy((char *)surface->pixels + y * surface->pitch,
           pixels + (1079 - y) * 1920 * 4, 1920 * 4);
  assert(IMG_SavePNG(surface, path) == 0);
  SDL_FreeSurface(surface);
  free(pixels);
  printf("capture: %s\n", path);
}

int main(void) {
  const char *path = getenv("NUVIO_SETTINGS_CAPTURE");
  SDL_Window *window;
  SDL_GLContext context;
  int frame;
  assert(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) == 0);
  IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
  window = SDL_CreateWindow("Settings Appearance capture", SDL_WINDOWPOS_CENTERED,
                            SDL_WINDOWPOS_CENTERED, 1920, 1080,
                            SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN);
  assert(window);
  context = SDL_GL_CreateContext(window);
  assert(context);
  SDL_GL_SetSwapInterval(0);
  glViewport(0, 0, 1920, 1080);
  gfx_tamanho_alvo(1920, 1080);
  assert(gfx_iniciar());
  assert(txt_iniciar("deploy/app", 1));
  tex_iniciar(64);
  gfx_icones_dir("deploy/app/art");
  ajustes_recursos("deploy/app/art");
  ajustes_iniciar();

  if (getenv("NUVIO_SETTINGS_CAPTURE_FOCUS")) {
    key(SDLK_RIGHT);
    key(SDLK_DOWN);
  }
  for (frame = 0; frame < 60; frame++) {
    SDL_PumpEvents();
    txt_novo_quadro();
    tex_novo_quadro();
    tex_bombear(6);
    ajustes_atualizar(1.0f / 60.0f, SDL_GetTicks());
    glClearColor(0.025f, 0.025f, 0.03f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    ajustes_desenhar(SDL_GetTicks());
    if (frame == 59) capture(path ? path : "/tmp/nuvio-settings-appearance.png");
    SDL_GL_SwapWindow(window);
  }
  ajustes_encerrar();
  tex_encerrar();
  txt_encerrar();
  gfx_encerrar();
  SDL_GL_DeleteContext(context);
  SDL_DestroyWindow(window);
  SDL_Quit();
  return 0;
}
