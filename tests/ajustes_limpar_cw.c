// S010: o "Limpar cache do Continuar assistindo" (advanced:clearContinueWatchingCache
// do web) pelo caminho de verdade — foco na linha, OK do controle, e o texto/arte
// localizados (#213, loc-texto.txt) saem do disco. Sem rede.
#include "../src/ajustes.c"
#include <assert.h>
#include <unistd.h>

static void key(SDL_Keycode k) {
  SDL_Event e = {0}; e.type = SDL_KEYDOWN; e.key.keysym.sym = k;
  ajustes_evento(&e);
}

int main(int argc, char **argv) {
  int i, item = -1, vezes = 0;
  char *s;
  assert(argc == 2);
  assert(SDL_Init(SDL_INIT_TIMER) == 0);
  assert(setenv("NUVIO_DADOS", argv[1], 1) == 0);
  dados_iniciar(argv[1]); snprintf(dirAjustes, sizeof dirAjustes, "%s", argv[1]);
  ajustes_iniciar();

  // A linha existe, exatamente uma vez, na secao de aparelho (o web poe a
  // acao no Advanced > Cache; aqui e a "Esta TV", ao lado do diagnostico).
  for (i = 0; i < AJ_N_TELA; i++)
    if (TELA[i].tipo == IT_OPC && TELA[i].op == AJ_LIMPAR_CW) { item = i; vezes++; }
  assert(item >= 0 && vezes == 1);
  assert(visivel(item) && focavel(item));
  assert(!strcmp(uxCaminho(AJ_LIMPAR_CW), "Esta TV"));

  // O cache existe (como depois de uma rodada da fileira) e o OK o apaga.
  assert(dados_gravar("loc-texto.txt", "loc1 u 1\ntt111\tTitulo\tSinopse\tL\tF\n"));
  s = dados_ler("loc-texto.txt"); assert(s); free(s);
  ajPontLista = 1; ajPonteiroItem(item, 0); assert(focoOp == AJ_LIMPAR_CW);
  key(SDLK_RETURN);
  assert(!dados_ler("loc-texto.txt"));

  // Segundo OK: idempotente (nao ha arquivo, nenhuma queixa).
  key(SDLK_RETURN);
  assert(!dados_ler("loc-texto.txt"));

  SDL_Quit(); puts("ajustes_limpar_cw: ok"); return 0;
}
