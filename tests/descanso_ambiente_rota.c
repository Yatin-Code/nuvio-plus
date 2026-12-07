// Checkpoint 31: a rota normal do app decide se o MODO AMBIENTE pode entrar e
// o KEYUP da tecla que acordou e consumido por app_evento. Inclui o app.c real
// (nao uma copia da regra) e o descanso/esmaecer de producao. Sem GL, conta ou
// rede: so estado do roteador e eventos SDL sinteticos.
#define SDL_MAIN_HANDLED
#include "../src/app.c"
#include "descanso.h"
#include <assert.h>
#include <stdio.h>

static void tecla(Uint32 tipo, SDL_Keycode k) {
  SDL_Event e;
  memset(&e, 0, sizeof e);
  e.type = tipo;
  e.key.keysym.sym = k;
  app_evento(&e);
}

int main(void) {
  // Rotas de tela cheia elegiveis: Home, Explorar, Ajustes, Biblioteca...
  tela = TELA_HOME;      assert(app_ambiente_pode());
  tela = TELA_EXPLORAR;  assert(app_ambiente_pode());
  tela = TELA_AJUSTES;   assert(app_ambiente_pode());
  tela = TELA_BIBLIOTECA; assert(app_ambiente_pode());

  // Player e todo fluxo de entrada/setup ficam de fora.
  tela = TELA_LOGIN;     assert(!app_ambiente_pode());
  tela = TELA_ESCOLHA_PERFIL; assert(!app_ambiente_pode());
  tela = TELA_PLAYER;    assert(!app_ambiente_pode());
#ifdef NV_TPK_NUVIO_HOME
  tela = TELA_ESCOLHA_EXPERIENCIA; assert(!app_ambiente_pode());
  tela = TELA_ESSENCIAL_SETUP;     assert(!app_ambiente_pode());
#endif

  // Modal por cima da Home: nada de descanso atras de uma pergunta.
  tela = TELA_HOME;
  menu_abrir();
  assert(menu_aberto() && !app_ambiente_pode());
  menu_fechar();
  assert(app_ambiente_pode());

  // Segundo plano: o modo ambiente nao herda um descanso vencido; a primeira
  // tecla de volta so acorda e o KEYUP dela tambem nao age.
  { SDL_Event e; memset(&e, 0, sizeof e);
    e.type = SDL_WINDOWEVENT; e.window.event = SDL_WINDOWEVENT_HIDDEN;
    app_evento(&e);
    assert(!app_ambiente_pode());
    tecla(SDL_KEYDOWN, SDLK_RIGHT);       // consumida como "acordar"
    assert(app_ambiente_pode());
    assert(descanso_engolir_keyup() == 1);
    assert(descanso_engolir_keyup() == 0);
  }

  // O KEYUP marcado pelo descanso e engolido dentro de app_evento, antes de
  // qualquer folha/tela. Sem o marcador o mesmo KEYUP nao e consumido.
  descanso_ambiente_marcar_acordou();
  tecla(SDL_KEYUP, SDLK_RETURN);
  assert(descanso_engolir_keyup() == 0);   // app_evento consumiu
  tecla(SDL_KEYUP, SDLK_RETURN);
  assert(descanso_engolir_keyup() == 0);

  puts("descanso ambiente rota: elegibilidade, modais, retomada e KEYUP ok");
  return 0;
}
