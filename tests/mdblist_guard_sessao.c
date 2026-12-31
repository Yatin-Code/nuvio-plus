// Focused offline lock-order fixture with real sessao.c, perfis.c and
// mdblistauth.c. The session/credential data below is entirely fake.
#include "../src/sessao.c"
#include "mdblistauth.h"
#include "perfis.h"
#include "idirmaos.h"
#include <assert.h>
#include <stdint.h>
#include <time.h>

static pthread_mutex_t gate = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cond = PTHREAD_COND_INITIALIZER;
static int armed, entered;
char *dados_ler(const char *nome) {
  (void)nome;
  return strdup("fake-access\tfake-refresh\t4102444800\t42\tfake\taaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\n");
}
int dados_gravar(const char *nome, const char *texto) { (void)nome; (void)texto; return 1; }
int dados_apagar(const char *nome) { (void)nome; return 1; }
int __real_sessao_identidade_local_copiar(char *, size_t, char *, size_t);
int __wrap_sessao_identidade_local_copiar(char *u, size_t nu, char *j, size_t nj) {
  pthread_mutex_lock(&gate);
  if (armed) { entered = 1; pthread_cond_signal(&cond); }
  pthread_mutex_unlock(&gate);
  return __real_sessao_identidade_local_copiar(u, nu, j, nj);
}
static void *guard_worker(void *p) {
  char nome[208]; int ok = mdblistauth_escopo_travar(p, nome, sizeof nome);
  if (ok) mdblistauth_escopo_destravar();
  return (void *)(uintptr_t)ok;
}
int main(void) {
  MbaEscopo scope; pthread_t thread; void *result; struct timespec deadline;
  snprintf(acesso, sizeof acesso, "fake-session-token");
  snprintf(sub, sizeof sub, "fake-owner"); anonima = 0;
  assert(mdblistauth_carregar_perfil(1));
  assert(mdblistauth_escopo(&scope));
  { const char *a[] = { "tmdb:20", "tvdb:30" }; idirmaos_adicionar("mdblist", a, 2); }
  pthread_mutex_lock(&tokTrava);
  pthread_mutex_lock(&gate); armed = 1; pthread_mutex_unlock(&gate);
  assert(pthread_create(&thread, NULL, guard_worker, &scope) == 0);
  assert(clock_gettime(CLOCK_REALTIME, &deadline) == 0); deadline.tv_sec += 5;
  pthread_mutex_lock(&gate);
  while (!entered) assert(pthread_cond_timedwait(&cond, &gate, &deadline) == 0);
  armed = 0; pthread_mutex_unlock(&gate);
  // Token -> session is the real session writer's order. The guard must not
  // hold session while waiting for token, and must reject the old generation.
  perfis_invalidar_sessao();
  { char out[4][IDIRMAOS_ALIAS_MAX]; assert(!idirmaos_irmaos("mdblist", "tmdb:20", out, 4)); }
  pthread_mutex_unlock(&tokTrava);
  assert(pthread_join(thread, &result) == 0);
  assert((uintptr_t)result == 0);
  puts("PASS real session/token/profile auth guard lock order");
  return 0;
}
