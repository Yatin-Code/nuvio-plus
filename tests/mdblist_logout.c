// Offline: confirmed account logout must erase MDBList profile bindings.
#include "../src/ajustes.c"
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int main(void) {
  char dir[] = "/tmp/nuvio-mdb-logout.XXXXXX";
  SDL_Event e;
  char *v;
  assert(mkdtemp(dir));
  assert(setenv("NUVIO_DADOS", dir, 1) == 0);
  dados_iniciar(dir);
  /* Synthetic JWT payload: {"sub":"owner-a"}; no network is used. */
  assert(dados_gravar("sessao.txt", "x.eyJzdWIiOiJvd25lci1hIn0.x\nfake-refresh\n0\n"));
  sessao_iniciar();
  assert(sessao_logada());
  ajustes_iniciar();
  assert(dados_gravar("mdblist-v2-u6f776e65722d61-p1.txt", "fake-a\tfake-r\t4102444800\t42\ttest\n"));
  assert(dados_gravar("mdblist-v2-u6f776e65722d61-p2.txt", "fake-b\tfake-s\t4102444800\t43\ttest\n"));
  assert(dados_gravar("mdblist-v2-u6f776e65722d62-p1.txt", "other-owner\n"));
  assert(mdblistauth_carregar_perfil(1));
  memset(&e, 0, sizeof e);
  e.type = SDL_KEYDOWN;
  e.key.keysym.sym = SDLK_RETURN;
  focoIndice = 0; uxTopo = -1; uxCabLayout = 0;
  focoOp = AJ_SAIR;
  sairArmado = AJ_SAIR;
  eventoTela(&e);
  assert(sair);
  v = dados_ler("mdblist-v2-u6f776e65722d61-p1.txt"); assert(!v);
  v = dados_ler("mdblist-v2-u6f776e65722d61-p2.txt"); assert(!v);
  v = dados_ler("mdblist-v2-u6f776e65722d62-p1.txt"); assert(v && !strcmp(v, "other-owner\n")); free(v);
  assert(!mdblistauth_ligado());
  puts("PASS mdblist logout clears profile bindings");
  return 0;
}
