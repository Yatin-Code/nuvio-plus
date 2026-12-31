// Real auth + cycle, offline in-memory disk and fake profile session. Force
// worker-creation failure to inspect cache state without performing requests.
#define main mdblistauth_unused_fixture_main
#include "mdblistauth.c"
#undef main
#include "mdblistciclo.h"
#include "mdblistrede.h"
#include "idirmaos.h"
#include <errno.h>

int ajustes_ratings_fonte(void) { return 3; }
static int bloqueados;
int __wrap_pthread_create(pthread_t *t, const pthread_attr_t *a, void *(*fn)(void *), void *arg) {
  (void)t; (void)a; (void)fn; (void)arg; bloqueados++; return EAGAIN;
}
MdbSyncTransporte mdblistrede_transporte(MbaEscopo *s) {
  (void)s; abort();
}
static char *semRede(void *ctx, const char *path, const char *query,
                     char *cursor, int n, int *status) {
  (void)ctx; (void)path; (void)query; (void)cursor; (void)n; (void)status; abort();
}
int main(int argc, char **argv) {
  MdbSyncTransporte fake = { .pedir = semRede, .ctx = NULL };
  char nome[208], conteudo[160];
  if (argc > 1) {
    // Process starts with an old snapshot for account 42, but auth belongs
    // to a later binding of that same account. Account ID alone cannot prove
    // the cache belongs to the active binding generation.
    donoFalso = "real-cache-owner";
    assert(dados_gravar(TOKEN(1), "fake-relink\tfake-r\t4102444800\t42\tfirst\taaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\n"));
    assert(mdblistauth_carregar_perfil(1));
    mdblistauth_arquivo(nome, sizeof nome, 1, "-retrato");
    if (!strcmp(argv[1], "legacy"))
      snprintf(conteudo, sizeof conteudo, "c\t1\t0\t%lld\t42\n", (long long)time(NULL) * 1000LL);
    else if (!strcmp(argv[1], "duplicate"))
      snprintf(conteudo, sizeof conteudo, "c\t1\t0\t%lld\t42\t%s\nc\t1\t0\t%lld\t42\t%s\n", (long long)time(NULL) * 1000LL, vinculo, (long long)time(NULL) * 1000LL, vinculo);
    else
      snprintf(conteudo, sizeof conteudo, "c\t1\t0\t%lld\t42\t%s\n", (long long)time(NULL) * 1000LL, !strcmp(argv[1], "matching") ? vinculo : "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb");
    assert(dados_gravar(nome, conteudo));
    mdblistciclo_definir_transporte(&fake);
    mdblistciclo_passo(0);
    assert(mdblistciclo_inicializado() == !strcmp(argv[1], "matching"));
    return 0;
  }
  donoFalso = "real-cache-owner";
  assert(dados_gravar(TOKEN(1), "fake-a\tfake-r\t4102444800\t42\tfirst\n"));
  assert(mdblistauth_carregar_perfil(1));
  mdblistauth_arquivo(nome, sizeof nome, 1, "-retrato");
  snprintf(conteudo, sizeof conteudo, "c\t1\t0\t%lld\t42\t%s\n", (long long)time(NULL) * 1000LL, vinculo);
  assert(dados_gravar(nome, conteudo));
  mdblistciclo_definir_transporte(&fake);
  mdblistciclo_passo(0);
  assert(mdblistciclo_inicializado());
  { const char *a[] = { "tmdb:20", "tvdb:30" }; char out[4][IDIRMAOS_ALIAS_MAX];
    idirmaos_adicionar("mdblist", a, 2);
    assert(idirmaos_irmaos("mdblist", "tmdb:20", out, 4) == 1);
  }
  // Reconnecting the same MDBList account advances the auth generation;
  // old memory/disk must not be reused in the running process.
  assert(dados_gravar(TOKEN(1), "fake-relink\tfake-r\t4102444800\t42\tfirst\n"));
  assert(mdblistauth_carregar_perfil(1));
  { char out[4][IDIRMAOS_ALIAS_MAX];
    assert(idirmaos_irmaos("mdblist", "tmdb:20", out, 4) == 0); }
  assert(!mdblistciclo_inicializado());
  mdblistciclo_passo(0);
  assert(!mdblistciclo_inicializado() && bloqueados == 1);
  assert(dados_gravar(TOKEN(1), "fake-b\tfake-r\t4102444800\t43\tsecond\n"));
  assert(mdblistauth_carregar_perfil(1));
  assert(!mdblistciclo_inicializado() && !mdblistciclo_checado_em());
  mdblistciclo_passo(0);
  assert(!mdblistciclo_inicializado() && bloqueados == 2);
  assert(dados_gravar(TOKEN(1), "!"));
  assert(!mdblistauth_carregar_perfil(1));
  mdblistciclo_passo(0);
  assert(!mdblistciclo_inicializado() && bloqueados == 2);
  puts("PASS real auth and cycle offline account cache isolation");
  return 0;
}
