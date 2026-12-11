// Lista de colecoes + editor local (25/#23): foco comeca em "+ New
// Collection", pin no topo, icones reorder/edit/delete do cartao, campo
// Pin to Top do editor e dialogo oficial de delete. Fora de rede: o
// snapshot e montado com col_definir_json e a escrita local exercitada
// pela API real.
#include "colecoes.h"
#include "colecoesui.h"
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
  colecoesui_evento(&e);
}
static void quadro(SDL_Window *win, const char *dir, const char *nome) {
  for (int q = 0; q < 12; q++) {
    SDL_PumpEvents();
    txt_novo_quadro(); tex_novo_quadro(); tex_bombear(8); gfx_novo_quadro();
    glClearColor(.05f, .05f, .06f, 1); glClear(GL_COLOR_BUFFER_BIT);
    colecoesui_desenhar(SDL_GetTicks());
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
  const char *conta =
    "{\"collections\":[{\"id\":\"c1\",\"title\":\"Streaming\",\"folders\":["
    "{\"id\":\"f1\",\"title\":\"Netflix\",\"sources\":[{\"addonId\":\"a\",\"type\":\"movie\",\"catalogId\":\"k\"}]},"
    "{\"id\":\"f2\",\"title\":\"Prime\",\"sources\":[{\"addonId\":\"a\",\"type\":\"movie\",\"catalogId\":\"k\"}]}]},"
    "{\"id\":\"c2\",\"title\":\"Cinema\",\"folders\":["
    "{\"id\":\"f3\",\"title\":\"Classicos\",\"sources\":[{\"addonId\":\"a\",\"type\":\"movie\",\"catalogId\":\"k\"}]}]},"
    "{\"id\":\"c3\",\"title\":\"Series\",\"folders\":["
    "{\"id\":\"f4\",\"title\":\"Doramas\",\"sources\":[{\"addonId\":\"a\",\"type\":\"movie\",\"catalogId\":\"k\"}]}]}]}";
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
  win = SDL_CreateWindow("Nuvio collections shot", 0, 0, WIDTH, HEIGHT,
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

  if (getenv("NUVIO_COLECOES_FIXTURE")) {
    // Same-data scene for the 23-collections pixel gate: the five
    // collections of the official frame, one folder each, no local
    // additions. Focus still starts on "+ New Collection" (mount).
    const char *fix =
      "{\"collections\":["
      "{\"id\":\"t1\",\"title\":\"Trending\",\"folders\":[{\"id\":\"tf1\",\"title\":\"F\",\"sources\":[{\"addonId\":\"a\",\"type\":\"movie\",\"catalogId\":\"k\"}]}]},"
      "{\"id\":\"t2\",\"title\":\"Streaming\",\"folders\":[{\"id\":\"tf2\",\"title\":\"F\",\"sources\":[{\"addonId\":\"a\",\"type\":\"movie\",\"catalogId\":\"k\"}]}]},"
      "{\"id\":\"t3\",\"title\":\"New & Latest\",\"folders\":[{\"id\":\"tf3\",\"title\":\"F\",\"sources\":[{\"addonId\":\"a\",\"type\":\"movie\",\"catalogId\":\"k\"}]}]},"
      "{\"id\":\"t4\",\"title\":\"Anime\",\"folders\":[{\"id\":\"tf4\",\"title\":\"F\",\"sources\":[{\"addonId\":\"a\",\"type\":\"movie\",\"catalogId\":\"k\"}]}]},"
      "{\"id\":\"t5\",\"title\":\"Genres\",\"folders\":[{\"id\":\"tf5\",\"title\":\"F\",\"sources\":[{\"addonId\":\"a\",\"type\":\"movie\",\"catalogId\":\"k\"}]}]}]}";
    assert(col_definir_json(fix) == 5);
    assert(colecoesui_iniciar());
    assert(colecoesui_grupos_n() == 5);
    assert(colecoesui_foco_novo());
    quadro(win, argv[1], "00-lista-novo");
    SDL_GL_DeleteContext(gl);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
  }
  assert(col_definir_json(conta) == 4);
  assert(col_local_pin_definir("c3", 1));
  assert(col_nome_editar("c1", "Streaming TV"));
  { ColSource src; ColFolder t;
    memset(&src, 0, sizeof src);
    snprintf(src.base, sizeof src.base, "https://addon/loc");
    snprintf(src.type, sizeof src.type, "movie");
    snprintf(src.catId, sizeof src.catId, "loc_k");
    snprintf(src.title, sizeof src.title, "Loc");
    memset(&t, 0, sizeof t);
    snprintf(t.groupId, sizeof t.groupId, "minha");
    snprintf(t.group, sizeof t.group, "Minha Colecao");
    snprintf(t.id, sizeof t.id, "lf1");
    snprintf(t.title, sizeof t.title, "Local F1");
    t.nSources = 1; t.sources = &src;
    assert(col_local_pasta_adicionar(&t));
  }
  assert(colecoesui_iniciar());
  assert(colecoesui_grupos_n() == 4);
  assert(colecoesui_foco_novo()); // mount oficial: foco em "+ New Collection"
  quadro(win, argv[1], "00-lista-novo");
  evento(SDLK_DOWN);            // Series pinada no topo; foco no reorder dela
  evento(SDLK_RIGHT);           // edit selecionado no cartao focado
  quadro(win, argv[1], "01-lista-acoes");
  evento(SDLK_RETURN);          // abre o editor local
  assert(colecoesui_editando());
  evento(SDLK_DOWN); evento(SDLK_DOWN);   // campo Pin Above Catalogs (2)
  evento(SDLK_RIGHT);                     // Off -> On (ainda nao salvo)
  quadro(win, argv[1], "02-editor-pin");
  evento(SDLK_AC_BACK);         // sujo: dialogo oficial de nao-salvo (#25)
  assert(colecoesui_editor_dialogo()==1);
  quadro(win, argv[1], "02b-editor-naosalvo");
  evento(SDLK_AC_BACK);         // Back fecha o dialogo, segue no editor
  assert(colecoesui_editando());
  evento(SDLK_AC_BACK);         // dialogo de novo; Cancel descarta
  evento(SDLK_DOWN); evento(SDLK_RETURN);
  assert(!colecoesui_editando());
  evento(SDLK_RIGHT);           // edit -> delete
  evento(SDLK_RETURN);          // abre o dialogo oficial de confirmacao
  assert(colecoesui_apagando());
  quadro(win, argv[1], "03-dialogo-apagar");
  evento(SDLK_AC_BACK);         // Back dispensa o dialogo sem apagar
  assert(!colecoesui_apagando());
  SDL_GL_DeleteContext(gl);
  SDL_DestroyWindow(win);
  SDL_Quit();
  return 0;
}
