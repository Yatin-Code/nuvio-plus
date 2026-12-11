// CAPTURA 1080p da rota oficial de Add-ons (passo 12), sem rede.
// Cenários por NUVIO_ADD_MODE: advanced (padrao) | advanced-row4 | essential |
// essential-row1 | qr. A pagina oficial gemea e tests/plugin_reference.html.
#include "../src/experiencia.c"
#include "../src/addonsui.c"
#include "../src/ajustes.h"
#include "../src/addons.h"
#include "../src/dados.h"
#include "nvtmp.h"
#include <SDL2/SDL_image.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void tecla(SDL_Keycode k) {
  SDL_Event e;
  memset(&e, 0, sizeof e);
  e.type = SDL_KEYDOWN;
  e.key.keysym.sym = k;
  addonsui_evento(&e);
}

static void captura(const char *nome, SDL_Window *win) {
  int i;
  for (i = 0; i < 120; i++) {
    SDL_PumpEvents();
    txt_novo_quadro();
    tex_novo_quadro();
    tex_bombear(6);
    gfx_novo_quadro();
    glClearColor(0.051f, 0.051f, 0.051f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    addonsui_atualizar(1.0f / 60.0f, SDL_GetTicks());
    addonsui_desenhar(SDL_GetTicks());
    if (i == 119) {
      unsigned char *pix = malloc(1920 * 1080 * 4);
      SDL_Surface *s;
      int y;
      assert(pix);
      glReadPixels(0, 0, 1920, 1080, GL_RGBA, GL_UNSIGNED_BYTE, pix);
      s = SDL_CreateRGBSurfaceWithFormat(0, 1920, 1080, 32, SDL_PIXELFORMAT_RGBA32);
      assert(s);
      for (y = 0; y < 1080; y++)
        memcpy((char *)s->pixels + y * s->pitch, pix + (1079 - y) * 1920 * 4, 1920 * 4);
      assert(IMG_SavePNG(s, nome) == 0);
      SDL_FreeSurface(s);
      free(pix);
    }
    SDL_GL_SwapWindow(win);
  }
  printf("captura: %s\n", nome);
}

int main(int argc, char **argv) {
  const char *saida = argc > 1 ? argv[1] : nvt("/nuvio-addonsmgr");
  const char *modo = getenv("NUVIO_ADD_MODE");
  char nome[600];
  SDL_Window *w;
  SDL_GLContext gl;

  {
    const char *esperado = getenv("NUVIO_DADOS");
    assert(esperado && esperado[0]);
    dados_iniciar(".");
    if (strcmp(dados_dir(), esperado)) {
      printf("FALHA: dados_dir() e [%s], esperado [%s].\n", dados_dir(), esperado);
      return 1;
    }
  }

  assert(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) == 0);
  IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
#ifdef NV_LINUX_DESKTOP
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
#else
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_COMPATIBILITY);
#endif
  w = SDL_CreateWindow("Nuvio: Addons", SDL_WINDOWPOS_CENTERED,
                       SDL_WINDOWPOS_CENTERED, 1920, 1080,
                       SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN);
  assert(w);
  gl = SDL_GL_CreateContext(w);
  assert(gl);
  SDL_GL_SetSwapInterval(0);
  glViewport(0, 0, 1920, 1080);
  gfx_tamanho_alvo(1920, 1080);
  assert(gfx_iniciar());
  ajustes_iniciar();
  assert(txt_iniciar("deploy/app", 1));
  tex_iniciar(64);
  gfx_icones_dir("deploy/app/art");

  int essencial = modo && strstr(modo, "essential");
  if (essencial) {
    experiencia_perfil_carregar(9);
    experiencia_escolher_essencial();
  } else {
    experiencia_escolher_layout(EXP_ESCOLHA_MODERNO);
  }
  assert(addonsui_linhas() == (essencial ? 2 : 5));
  addonsui_abrir();
  assert(addonsui_oficial());

  if (modo && !strcmp(modo, "advanced-row4")) {
    tecla(SDLK_DOWN); tecla(SDLK_DOWN); tecla(SDLK_DOWN); tecla(SDLK_DOWN);
    assert(addonsui_linha_foco() == 4);
  } else if (modo && !strcmp(modo, "essential-row1")) {
    tecla(SDLK_DOWN);
    assert(addonsui_linha_foco() == 1);
  } else if (modo && !strcmp(modo, "qr")) {
    tecla(SDLK_RETURN);
    assert(addonsui_overlay());
  }

  snprintf(nome, sizeof nome, "%s-%s.png", saida, modo ? modo : "advanced");
  captura(nome, w);

  tex_encerrar();
  txt_encerrar();
  SDL_GL_DeleteContext(gl);
  SDL_DestroyWindow(w);
  SDL_Quit();
  return 0;
}
