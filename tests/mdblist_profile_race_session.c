#define MDB_TEST_REAL_SESSION
#define PROFILE_RACE_NO_MAIN
#include "mdblist_profile_race_auth.c"
#include "../src/perfis.h"
void test_real_session_seed(void);
int main(void) {
  MdbSyncTransporte t = { .pedir = fakeRequest, .ctx = NULL };
  char file1[208], file2[208], *data;
  test_real_session_seed(); donoFalso = "offline-profile-owner";
  assert(dados_gravar(TOKEN(1), "fake-a\tfake-r\t4102444800\t42\tone\taaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\n"));
  assert(dados_gravar(TOKEN(2), "fake-b\tfake-r\t4102444800\t43\ttwo\tbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\n"));
  assert(mdblistauth_carregar_perfil(1));
  mdblistauth_arquivo(file1, sizeof file1, 1, "-retrato");
  mdblistauth_arquivo(file2, sizeof file2, 2, "-retrato");
  if (getenv("NV_TEST_CACHED_SWITCH")) {
    char cache[200];
    snprintf(cache, sizeof cache, "c\t1\t0\t%lld\t43\tbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\n", (long long)time(NULL) * 1000LL);
    assert(dados_gravar(file2, cache));
  }
  mdblistciclo_definir_transporte(&t); mdblistciclo_passo(0); awaitValue(&entered, 1);
  perfis_definir_ativo(2); assert(mdblistauth_carregar_perfil(2)); ratingsSource = 0;
  mdblistciclo_perfil(2); mdblistciclo_notas(0);
  if (getenv("NV_TEST_CACHED_SWITCH")) { mdblistciclo_passo(0); assert(mdblistciclo_inicializado()); }
  pthread_mutex_lock(&raceLock); released = 1; pthread_cond_broadcast(&raceCond); pthread_mutex_unlock(&raceLock);
  awaitValue(&completed, 1);
  data = dados_ler(file1); assert(!data);
  if (getenv("NV_TEST_CACHED_SWITCH")) {
    assert(mdblistciclo_inicializado());
    data = dados_ler(file2); assert(data); free(data);
    puts("PASS old worker preserves new profile cached snapshot"); return 0;
  }
  data = dados_ler(file2); assert(!data);
  assert(!mdblistciclo_inicializado());
  mdblistciclo_passo(0); awaitValue(&completed, 2);
  assert(mdblistciclo_inicializado()); data = dados_ler(file2); assert(data); free(data);
  assert(ratingRequests == 1);
  puts("PASS real session and auth profile switch rejects stale ratings snapshot");
  return 0;
}
