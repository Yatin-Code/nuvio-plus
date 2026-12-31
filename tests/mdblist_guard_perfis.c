// Offline integration of the MDBList guard with the actual profile-session
// generation lock. No network or data directory is used.
#define NV_PERFIL_SESSAO_FORTE
#include "../src/mdblistauth.c"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <time.h>
#include "idirmaos.h"

static pthread_mutex_t gate = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cond = PTHREAD_COND_INITIALIZER;
static int armed, released;
int sessao_logada(void) { return 1; }
const char *sessao_usuario(void) { return "guard-test-owner"; }
int sessao_identidade_local_copiar(char *u, size_t nu, char *j, size_t nj) {
  snprintf(u, nu, "guard-test-owner"); snprintf(j, nj, "fake"); return 1;
}
void __real_perfis_sessao_destravar(void);
void __wrap_perfis_sessao_destravar(void) {
  __real_perfis_sessao_destravar();
  pthread_mutex_lock(&gate);
  if (armed) { released = 1; pthread_cond_signal(&cond); }
  pthread_mutex_unlock(&gate);
}
static void *guard_worker(void *p) {
  char nome[208]; int ok = mdblistauth_escopo_travar(p, nome, sizeof nome);
  if (ok) mdblistauth_escopo_destravar();
  return (void *)(uintptr_t)ok;
}
int main(void) {
  MbaEscopo scope; pthread_t thread; void *result; struct timespec deadline;
  strcpy(token, "fake-token"); strcpy(usuarioEstado, "guard-test-owner");
  perfil = 1; geracao = 1;
  assert(mdblistauth_escopo(&scope));
  if (getenv("NV_TEST_SMALL_NAME")) {
    char tiny[4], valid[208];
    assert(!mdblistauth_escopo_travar(&scope, tiny, sizeof tiny) && !tiny[0]);
    assert(mdblistauth_escopo_travar(&scope, valid, sizeof valid));
    mdblistauth_escopo_destravar();
    return 0;
  }

  { const char *a[] = { "tmdb:20", "tvdb:30" };
    idirmaos_adicionar("mdblist", a, 2);
    idirmaos_adicionar("simkl", a, 2);
  }
  pthread_mutex_lock(&gate); armed = 1; pthread_mutex_unlock(&gate);
  pthread_mutex_lock(&trava);
  assert(pthread_create(&thread, NULL, guard_worker, &scope) == 0);
  assert(clock_gettime(CLOCK_REALTIME, &deadline) == 0); deadline.tv_sec += 5;
  pthread_mutex_lock(&gate);
  while (!released) assert(pthread_cond_timedwait(&cond, &gate, &deadline) == 0);
  armed = 0; pthread_mutex_unlock(&gate);
  // This must complete while auth is still locked: guard released real session.
  perfis_invalidar_sessao();
  { char out[4][IDIRMAOS_ALIAS_MAX];
    assert(idirmaos_irmaos("mdblist", "tmdb:20", out, 4) == 0);
    assert(idirmaos_irmaos("simkl", "tmdb:20", out, 4) == 1);
  }
  pthread_mutex_unlock(&trava);
  assert(pthread_join(thread, &result) == 0);
  assert((uintptr_t)result == 0); // generation changed while auth was busy
  puts("PASS mdblist guard with real profile session invalidation");
  return 0;
}
