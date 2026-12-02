// Capture and check the Home preview through the app's normal input path.
#include "ajustes.h"
#include "app.h"
#include "biblioteca.h"
#include "catalogo.h"
#include "corviva.h"
#include "dados.h"
#include "gfx.h"
#include "gl_compat.h"
#include "home.h"
#include "layout.h"
#include "menu.h"
#include "perfis.h"
#include "player.h"
#include "ponteiro.h"
#include "tex_cache.h"
#include "text.h"
#include "video.h"
#include <SDL2/SDL_image.h>
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { WIDTH = 1920, HEIGHT = 1080 };

static void quadros(int n) {
  for (int i = 0; i < n; ++i) {
    const Uint32 agora = SDL_GetTicks();
    const float dt = 1.0f / 60.0f;
    tex_bombear(32);
    app_atualizar(dt, agora);
    corviva_quadro(dt, ajustes_cor_viva(), ajustes_cor_logo(), ajustes_animacoes_reduzidas());
    txt_novo_quadro();
    tex_novo_quadro();
    gfx_novo_quadro();
    gfx_ambiente_preparar();
    glClearColor(NV_COR_FUNDO_R, NV_COR_FUNDO_G, NV_COR_FUNDO_B, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    gfx_ambiente(1.0f);
    ponteiro_quadro(agora);
    app_desenhar(agora);
    gfx_ambiente_descarregar();
    SDL_Delay(7);
  }
}

static void salvar(const char *dir, const char *nome) {
  char path[1024];
  unsigned char *pixels = malloc((size_t)WIDTH * HEIGHT * 4);
  SDL_Surface *image = SDL_CreateRGBSurfaceWithFormat(0, WIDTH, HEIGHT, 32, SDL_PIXELFORMAT_RGBA32);
  assert(pixels && image);
  glReadPixels(0, 0, WIDTH, HEIGHT, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
  assert(glGetError() == GL_NO_ERROR);
  for (int y = 0; y < HEIGHT; ++y)
    memcpy((char *)image->pixels + y * image->pitch,
           pixels + (size_t)(HEIGHT - 1 - y) * WIDTH * 4, WIDTH * 4);
  snprintf(path, sizeof path, "%s/%s.png", dir, nome);
  assert(IMG_SavePNG(image, path) == 0);
  puts(path);
  SDL_FreeSurface(image);
  free(pixels);
}

static void tecla(SDL_Keycode key) {
  SDL_Event event = {0};
  event.type = SDL_KEYDOWN;
  event.key.keysym.sym = key;
  app_evento(&event);
  event.type = SDL_KEYUP;
  app_evento(&event);
}

static void conferirPoster(const HomeItem *inicial) {
  HomeItem retomado;
  assert(app_home_recebe_teclas() && menu_destino() == MENU_INICIO);
  assert(home_item_focado(&retomado) && inicial->indice == retomado.indice);
  // The reveal animation can leave fractional offsets in the first frame.
  assert(fabsf(inicial->rect.x - retomado.rect.x) < 1.0f);
  assert(fabsf(inicial->rect.y - retomado.rect.y) < 1.0f);
}

static void conferirClipe(int doInicio) {
  const VideoSimulacao clipe = {
    .aceita = 1, .pronto = 1, .tocando = 1, .duracao = 10,
    .largura = 640, .altura = 360
  };
  video_simular(&clipe);
  tecla(SDLK_RETURN);
  quadros(10);
  assert(player_aberto() && player_sem_retomada() == doInicio);
  assert(strstr(video_url_atual(), "/../home-test.mp4"));
  tecla(SDLK_AC_BACK);
  // The player uses the first Back to hide its visible controls.
  if (!player_quer_sair()) tecla(SDLK_AC_BACK);
  quadros(60);
  assert(!player_aberto() && !strcmp(app_tela_nome(), "detalhe"));
}

int main(int argc, char **argv) {
  assert(argc == 4);
  const char *out = argv[1], *resources = argv[2], *data = argv[3];
  char art[1024];
  assert(setenv("NUVIO_DADOS", data, 1) == 0);
  assert(setenv("NUVIO_UI_PREVIEW", "1", 1) == 0);
  snprintf(art, sizeof art, "%s/art", resources);
  assert(SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER) == 0);
  IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG);
#ifdef __APPLE__
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_COMPATIBILITY);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
#else
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
#endif
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
  SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8);
  SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8);
  SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);
  SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 8);
  SDL_Window *window = SDL_CreateWindow("Nuvio Home preview", 0, 0, WIDTH, HEIGHT,
                                        SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
  if (!window) fprintf(stderr, "SDL_CreateWindow: %s\n", SDL_GetError());
  assert(window);
  SDL_GLContext context = SDL_GL_CreateContext(window);
  if (!context) fprintf(stderr, "SDL_GL_CreateContext: %s\n", SDL_GetError());
  assert(context);
  glViewport(0, 0, WIDTH, HEIGHT);
  gfx_tamanho_alvo(WIDTH, HEIGHT);
  assert(gfx_iniciar());
  assert(txt_iniciar(resources, 1));
  dados_iniciar(art);
  ajustes_dir(data);
  perfis_carregar_ativo();
  tex_iniciar(192);
  gfx_icones_dir(art);
  ponteiro_iniciar();
  assert(app_iniciar(art));

  quadros(108);
  HomeItem inicial;
  assert(menu_nuvio_home() && !menu_aberto());
  assert(home_item_focado(&inicial) && inicial.indice == 0);
  assert(fabsf(menu_barra_borda() - 144.0f) < 0.1f);
  salvar(out, "modern-home");

  tecla(SDLK_LEFT); assert(menu_aberto());
  tecla(SDLK_DOWN);
  tecla(SDLK_DOWN);
  quadros(80);
  assert(menu_aberto() && fabsf(menu_barra_borda() - 392.0f) < 0.1f);
  salvar(out, "sidebar-focus");

  tecla(SDLK_RIGHT); assert(!menu_aberto());
  quadros(30);
  conferirPoster(&inicial);
  tecla(SDLK_LEFT); assert(menu_aberto());
  tecla(SDLK_DOWN);
  tecla(SDLK_AC_BACK); assert(!menu_aberto());
  quadros(30);
  conferirPoster(&inicial);
  tecla(SDLK_AC_BACK); assert(menu_aberto());
  tecla(SDLK_RIGHT); assert(!menu_aberto());
  assert(!app_quer_sair());
  tecla(SDLK_LEFT); assert(menu_aberto());
  tecla(SDLK_DOWN);
  tecla(SDLK_RETURN); assert(!menu_aberto());
  quadros(8);
  assert(!strcmp(app_tela_nome(), "busca"));
  salvar(out, "search-start");
  tecla(SDLK_LEFT);
  tecla(SDLK_RETURN);
  quadros(40);
  assert(!strcmp(app_tela_nome(), "explorar"));
  tecla(SDLK_AC_BACK);
  quadros(40);
  assert(!strcmp(app_tela_nome(), "busca"));
  tecla(SDLK_AC_BACK);
  quadros(50);
  conferirPoster(&inicial);

  tecla(SDLK_RETURN);
  quadros(60);
  assert(!strcmp(app_tela_nome(), "detalhe"));
  assert(cat_item(inicial.indice)->progresso == 30);
  salvar(out, "movie-details-resume");
  conferirClipe(0);
  tecla(SDLK_RIGHT);
  tecla(SDLK_RIGHT);
  assert(!biblioteca_na_lista(inicial.indice));
  tecla(SDLK_RETURN);
  quadros(8);
  assert(biblioteca_na_lista(inicial.indice));
  tecla(SDLK_RETURN);
  quadros(8);
  assert(!biblioteca_na_lista(inicial.indice));
  tecla(SDLK_LEFT);
  conferirClipe(1);
  tecla(SDLK_AC_BACK);
  quadros(60);
  conferirPoster(&inicial);

  tecla(SDLK_RIGHT);
  // The Modern track now moves after the first Right. Take the geometry
  // sample after that scroll has settled, like the sample after Back.
  quadros(70);
  HomeItem segundo;
  assert(home_item_focado(&segundo) && segundo.indice == 1);
  tecla(SDLK_RETURN);
  quadros(60);
  assert(!strcmp(app_tela_nome(), "detalhe"));
  assert(cat_item(segundo.indice)->progresso == 0);
  salvar(out, "movie-details-play");
  tecla(SDLK_RIGHT);
  tecla(SDLK_RIGHT);
  tecla(SDLK_RETURN);
  quadros(8);
  assert(cat_visto(cat_item(segundo.indice)));
  tecla(SDLK_RETURN);
  quadros(8);
  assert(!cat_visto(cat_item(segundo.indice)));
  tecla(SDLK_LEFT);
  tecla(SDLK_LEFT);
  conferirClipe(0);
  tecla(SDLK_AC_BACK);
  quadros(60);
  conferirPoster(&segundo);

  puts("PASS Home focus, Play, Resume, Play from Beginning, Save and Watched");
  return 0;
}
