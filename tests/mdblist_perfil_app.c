// Offline integration of the actual app profile-change hook. Unrelated scene
// resets are link-wrapped so the test cannot contact a service.
#include "../src/app.c"
#include <assert.h>
#include <stdlib.h>
#include <string.h>

static int perfilFalso = 1;
int __wrap_perfis_ativo(void) { return perfilFalso; }
int __wrap_salvos_n(void) { return 0; }
#define NOOP(nome) void __wrap_##nome(void) { }
NOOP(addons_abrir_sessao) NOOP(trakt_abrir_sessao) NOOP(simkl_abrir_sessao)
NOOP(col_esquecer_perfil) NOOP(desc_esperar_conta)
NOOP(cat_cache_substituido)
NOOP(ajustes_provedores_abrir_sessao)
NOOP(lst_abrir_sessao) NOOP(agenda_iniciar) NOOP(atividade_iniciar)
NOOP(recomenda_abrir_sessao)
NOOP(biblioteca_abrir_sessao) NOOP(guia_abrir_sessao) NOOP(avisos_abrir_sessao)
NOOP(home_abrir_sessao) NOOP(ilhasinais_perfil_trocado)
NOOP(enquete_perfil_trocado)
#undef NOOP
int __wrap_traktauth_trocar_perfil(int p) { (void)p; return 0; }
int __wrap_simklauth_trocar_perfil(int p) { (void)p; return 0; }
void __wrap_sync_abrir_sessao(int p) { (void)p; }
int __wrap_cat_ler_cache(const char *p) { (void)p; return 0; }
void __wrap_debrid_abrir_sessao(uint64_t s) { (void)s; }
void __wrap_salvos_perfil(int p) { (void)p; }
int __wrap_salvos_aplicar_catalogo(void) { return 0; }
void __wrap_experiencia_perfil_carregar(int p) { (void)p; }
void __wrap_menu_definir_destino(int d) { (void)d; }

int main(void) {
  char dir[] = "/tmp/nuvio-mdb-perfil.XXXXXX";
  assert(mkdtemp(dir));
  assert(setenv("NUVIO_DADOS", dir, 1) == 0);
  dados_iniciar(dir);
  assert(dados_gravar("sessao.txt", "x.eyJzdWIiOiJvd25lci1hIn0.x\nfake-refresh\n0\n"));
  sessao_iniciar();
  assert(sessao_logada());
  assert(dados_gravar("mdblist-v2-u6f776e65722d61-p1.txt", "fake-a\tfake-r\t4102444800\t42\tfirst\n"));
  assert(dados_gravar("mdblist-v2-u6f776e65722d61-p2.txt", "fake-b\tfake-s\t4102444800\t43\tsecond\n"));
  assert(mdblistauth_carregar_perfil(1));
  assert(!strcmp(mdblistauth_token(), "fake-a"));
  perfilFalso = 2; perfilAbrirSessao(1);
  assert(mdblistauth_perfil() == 2 && !strcmp(mdblistauth_token(), "fake-b"));
  perfilFalso = 1; perfilAbrirSessao(2);
  assert(mdblistauth_perfil() == 1 && !strcmp(mdblistauth_token(), "fake-a"));
  // A different Nuvio account using the same profile number cannot inherit A.
  assert(dados_gravar("sessao.txt", "x.eyJzdWIiOiJvd25lci1iIn0.x\nfake-refresh\n0\n"));
  sessao_iniciar();
  perfilAbrirSessao(1);
  assert(!mdblistauth_ligado());
  assert(dados_gravar("mdblist-v2-u6f776e65722d62-p1.txt", "fake-c\tfake-t\t4102444800\t44\tthird\n"));
  assert(mdblistauth_carregar_perfil(1));
  assert(!strcmp(mdblistauth_token(), "fake-c"));
  assert(dados_gravar("sessao.txt", "x.eyJzdWIiOiJvd25lci1hIn0.x\nfake-refresh\n0\n"));
  sessao_iniciar();
  perfilAbrirSessao(1);
  assert(!strcmp(mdblistauth_token(), "fake-a"));
  puts("PASS app profile hook switches MDBList binding");
  return 0;
}
