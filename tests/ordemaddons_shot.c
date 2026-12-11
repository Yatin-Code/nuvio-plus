// Add-on order screen (step 15): the fixture list (Alfa/Beta/Delta/Epsilon
// with manifest versions, the same data as the generated official fixture),
// first row focused, then the reorder session on it. Committed shot scene
// for the visual gate, modelled on tests/experiencia_shot.c.
#include "ordemaddons.h"
#include "addons.h"
#include "fontefalha.h"
#include "perfis.h"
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
  ordemaddons_evento(&e);
}
static void quadro(SDL_Window *win, const char *dir, const char *nome) {
  for (int q = 0; q < 12; q++) {
    SDL_PumpEvents();
    txt_novo_quadro(); tex_novo_quadro(); tex_bombear(8); gfx_novo_quadro();
    glClearColor(.05f, .05f, .06f, 1); glClear(GL_COLOR_BUFFER_BIT);
    ordemaddons_desenhar(SDL_GetTicks());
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

// The official fixture data (15-addon-order): four enabled add-ons whose
// manifest versions are applied the same way the identity probe applies them.
static void montarFixture(void) {
  static const struct { const char *nome, *url, *id, *versao; } fx[4] = {
    { "Addon Alfa",    "https://alfa.example/manifest.json",    "alfa",    "1.2.3" },
    { "Addon Beta",    "https://beta.example/manifest.json",    "beta",    "0.9.1" },
    { "Addon Delta",   "https://delta.example/manifest.json",   "delta",   "2.0.0" },
    { "Addon Epsilon", "https://epsilon.example/manifest.json", "epsilon", "0.1.0" },
  };
  AddonRemoto l[4];
  memset(l, 0, sizeof l);
  for (int i = 0; i < 4; i++) {
    snprintf(l[i].nome, sizeof l[i].nome, "%s", fx[i].nome);
    snprintf(l[i].url, sizeof l[i].url, "%s", fx[i].url);
    l[i].ativo = 1;
  }
  assert(addons_definir_lista(l, 4) == 1);
  for (int i = 0; i < 4; i++) {
    char json[256];
    snprintf(json, sizeof json,
             "{\"id\":\"%s\",\"name\":\"%s\",\"version\":\"%s\"}",
             fx[i].id, fx[i].nome, fx[i].versao);
    assert(addons_identidade_recebida(addons_base(i), addons_versao(),
           perfis_sessao_geracao(), json) == 1);
  }
}

int main(int argc, char **argv) {
  SDL_Window *win;
  const char *dadosEnv;
  assert(argc == 3);
  dadosEnv = getenv("NUVIO_DADOS");
  assert(dadosEnv && dadosEnv[0]);   // o store da ordem grava ai, nunca nos dados reais
  assert(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) == 0);
  IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
#ifdef NV_LINUX_DESKTOP
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
#else
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
#endif
  win = SDL_CreateWindow("Nuvio addon order shot", 0, 0, WIDTH, HEIGHT,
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

  fontefalha_dir(dadosEnv);
  montarFixture();
  assert(ordemaddons_iniciar() == 1);
  assert(ordemaddons_itens_n() == 4 && ordemaddons_foco() == 0);
  quadro(win, argv[1], "00-lista");
  evento(SDLK_RETURN);            // reorder session on the first row
  assert(ordemaddons_em_sessao() == 1);
  quadro(win, argv[1], "01-sessao");
  SDL_GL_DeleteContext(gl);
  SDL_DestroyWindow(win);
  SDL_Quit();
  return 0;
}
