// Hold cycle refresh in flight while a verified receipt updates its snapshot.
#define PROFILE_RACE_NO_MAIN
#include "mdblist_profile_race_auth.c"
static pthread_mutex_t waitLock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t waitCond = PTHREAD_COND_INITIALIZER;
static int waitCount, applied;
int __real_pthread_cond_wait(pthread_cond_t *, pthread_mutex_t *);
int __wrap_pthread_cond_wait(pthread_cond_t *c, pthread_mutex_t *m) {
  pthread_mutex_lock(&waitLock); waitCount++; pthread_cond_broadcast(&waitCond); pthread_mutex_unlock(&waitLock);
  return __real_pthread_cond_wait(c, m);
}
struct Receipt { MbaEscopo scope; MdbTrackLinha row; int invalidate; };
static void *applyReceipt(void *arg) {
  struct Receipt *r = arg;
  if (r->invalidate) { mdblistciclo_invalidar(&r->scope); applied = 1; }
  else applied = mdblistciclo_aplicar_scrobble(&r->scope, &r->row, 0, 0, 1000);
  return NULL;
}
int main(int argc, char **argv) {
  int invalidate = argc > 1 && !strcmp(argv[1], "invalidate");
  int switchProfile = argc > 1 && !strcmp(argv[1], "profile");
  MdbSyncTransporte t = { .pedir = fakeRequest };
  MbaEscopo scope;
  MdbTrackLinha row = {0};
  char file[208], *data;
  donoFalso = "offline-profile-owner";
  assert(dados_gravar(TOKEN(1), "fake-a\tfake-r\t4102444800\t42\tone\taaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\n"));
  assert(dados_gravar(TOKEN(2), "fake-b\tfake-r\t4102444800\t43\ttwo\tbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\n"));
  assert(mdblistauth_carregar_perfil(1));
  mdblistauth_arquivo(file, sizeof file, 1, "-retrato");
  ratingsSource = 0;
  mdblistciclo_definir_transporte(&t);
  mdblistciclo_passo(0);
  awaitValue(&completed, 1);
  assert(mdblistciclo_inicializado());
  ratingsSource = 3;
  mdblistciclo_notas(1);
  mdblistciclo_passo(0);
  awaitValue(&entered, 1);
  assert(mdblistauth_escopo(&scope));
  row.tipo = MDBT_MOVIE;
  row.season = row.episode = -1;
  snprintf(row.ids.imdb, sizeof row.ids.imdb, "tt1234567");
  row.progress = 45.0;
  struct Receipt receipt = { .scope = scope, .row = row, .invalidate = invalidate };
  pthread_t receiptThread;
  assert(!__real_pthread_create(&receiptThread, NULL, applyReceipt, &receipt));
  pthread_mutex_lock(&waitLock);
  struct timespec deadline; assert(!clock_gettime(CLOCK_REALTIME, &deadline)); deadline.tv_sec += 10;
  while (waitCount < 2) assert(!pthread_cond_timedwait(&waitCond, &waitLock, &deadline));
  pthread_mutex_unlock(&waitLock);
  if (switchProfile) { assert(mdblistauth_carregar_perfil(2)); mdblistciclo_perfil(2); }
  pthread_mutex_lock(&raceLock); released = 1; pthread_cond_broadcast(&raceCond); pthread_mutex_unlock(&raceLock);
  awaitValue(&completed, 2);
  assert(!pthread_join(receiptThread, NULL));
  if (switchProfile) { assert(!applied); assert(!mdblistciclo_inicializado()); }
  else if (invalidate) { assert(applied); assert(!mdblistciclo_inicializado()); }
  else { assert(applied); data = dados_ler(file); assert(data && strstr(data, "tt1234567")); free(data); }
  puts("PASS controlled receipt/refresh race");
  return 0;
}
