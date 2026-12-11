// CAPTURA 1080p da tela "Reorder Home Catalogs" (passo 14), sem rede.
// O modelo e semeado pelo caminho de producao (como tests/catalogos_nuvio.c):
// a colecao da conta por col_definir_json + fil_colecoes_reconciliar e os
// catalogos por fil_registrar. Cenarios por NUVIO_CAT_MODE:
//   initial (padrao) | moving | moving-down | toggle | disabled | empty
// A pagina oficial gemea e tests/catalogorder_reference.html.
#include "../src/catalogos.c"
#include "../src/experiencia.h"
#include "../src/fileiras.h"
#include "../src/colecoes.h"
#include "../src/dados.h"
#include "../src/tex_cache.h"
#include "nvtmp.h"
#include <SDL2/SDL_image.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *COLECAO_DA_CONTA =
  "{\"collections\":[{\"id\":\"c9\",\"title\":\"Minha selecao\",\"folders\":["
  "{\"id\":\"f1\",\"title\":\"Pasta 1\",\"sources\":["
  "{\"provider\":\"addon\",\"addonId\":\"app.demo\",\"type\":\"movie\",\"catalogId\":\"col_a\"}]},"
  "{\"id\":\"f2\",\"title\":\"Pasta 2\",\"sources\":["
  "{\"provider\":\"addon\",\"addonId\":\"app.demo\",\"type\":\"movie\",\"catalogId\":\"col_b\"}]}"
  "]}]}";

static void tecla(SDL_Keycode k) {
  SDL_Event e;
  memset(&e, 0, sizeof e);
  e.type = SDL_KEYDOWN;
  e.key.keysym.sym = k;
  catalogos_evento(&e);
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
    catalogos_atualizar(1.0f / 60.0f, SDL_GetTicks());
    catalogos_desenhar(SDL_GetTicks());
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
  const char *saida = argc > 1 ? argv[1] : nvt("/nuvio-catalogos");
  const char *modo = getenv("NUVIO_CAT_MODE");
  char nome[600];
  SDL_Window *w;
  SDL_GLContext gl;

  // ISOLAMENTO: dados_dir() tem de ser a pasta temporaria do script.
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
  w = SDL_CreateWindow("Nuvio: Reorder Home Catalogs", SDL_WINDOWPOS_CENTERED,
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

  if (!modo || strcmp(modo, "empty")) {
    assert(col_definir_json(COLECAO_DA_CONTA) == 2);
    { char ch[8][FIL_CHAVE]; char ti[8][FIL_TITULO];
      const char *chp[1]; const char *tip[1]; int oc[1] = {0};
      int n = 0, i, j;
      for (i = 0; i < col_n(); i++) {
        const ColFolder *f = col_folder(i);
        if (!f || !f->group[0]) continue;
        col_chave_pasta(f, ch[n], FIL_CHAVE);
        for (j = 0; j < n; j++) if (!strcmp(ch[j], ch[n])) break;
        if (j < n) continue;
        snprintf(ti[n], FIL_TITULO, "%s", f->group);
        n++;
      }
      assert(n == 1);
      chp[0] = ch[0]; tip[0] = ti[0];
      fil_colecoes_reconciliar(chp, tip, oc, 1, 1); }
    fil_registrar("appdemo_movie_pop", "Popular", "Demo Addon", "movie", 0);
    fil_registrar("appdemo_series_top", "Top Series", "Demo Addon", "series", 0);
    fil_registrar("appdemo_movie_new", "New", "Outro Addon", "movie", 0);
    fil_gravar_registro();
  }

  experiencia_escolher_layout(EXP_ESCOLHA_MODERNO);
  assert(catalogos_iniciar() == 1);
  assert(nItens == (modo && !strcmp(modo, "empty") ? 0 : 4));

  if (modo && !strcmp(modo, "moving")) {
    tecla(SDLK_RETURN);
    assert(catalogos_em_sessao());
  } else if (modo && !strcmp(modo, "moving-down")) {
    tecla(SDLK_RETURN);
    tecla(SDLK_DOWN);
    assert(catalogos_em_sessao());
  } else if (modo && !strcmp(modo, "toggle")) {
    tecla(SDLK_RIGHT);
    assert(catalogos_foco_col() == 1);
  } else if (modo && !strcmp(modo, "disabled")) {
    // Foco na 2a linha, coluna do toggle; OK desliga (fil_remover).
    tecla(SDLK_DOWN); tecla(SDLK_RIGHT); tecla(SDLK_RETURN);
    assert(catalogos_item_oculta(catalogos_foco_linha()));
  }

  snprintf(nome, sizeof nome, "%s-%s.png", saida, modo ? modo : "initial");
  captura(nome, w);

  tex_encerrar();
  txt_encerrar();
  SDL_GL_DeleteContext(gl);
  SDL_DestroyWindow(w);
  SDL_Quit();
  return 0;
}
