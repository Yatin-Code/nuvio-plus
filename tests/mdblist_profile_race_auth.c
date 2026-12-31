// Real MDBList auth and cycle with an in-memory disk, fake session and transport.
#define main mdblistauth_unused_fixture_main
#include "mdblistauth.c"
#undef main
#include "mdblistciclo.h"
#include "mdblistrede.h"
#include <errno.h>

static int ratingsSource = 3;
int ajustes_ratings_fonte(void) { return ratingsSource; }
static pthread_mutex_t raceLock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t raceCond = PTHREAD_COND_INITIALIZER;
static int entered, released, completed, ratingRequests;
struct Worker { void *(*fn)(void *); void *arg; };
int __real_pthread_create(pthread_t *, const pthread_attr_t *, void *(*)(void *), void *);
static void *workerFinish(void *p) {
  struct Worker w = *(struct Worker *)p; free(p);
  void *result = w.fn(w.arg);
  pthread_mutex_lock(&raceLock); completed++; pthread_cond_broadcast(&raceCond); pthread_mutex_unlock(&raceLock);
  return result;
}
int __wrap_pthread_create(pthread_t *t, const pthread_attr_t *a, void *(*fn)(void *), void *arg) {
  struct Worker *w = malloc(sizeof *w); if (!w) return ENOMEM;
  *w = (struct Worker){ fn, arg };
  int rc = __real_pthread_create(t, a, workerFinish, w); if (rc) free(w); return rc;
}
MdbSyncTransporte mdblistrede_transporte(MbaEscopo *s) { (void)s; abort(); }
static char *fakeRequest(void *ctx, const char *path, const char *query, char *cursor, int cap, int *status) {
  const char *reply = "{}"; (void)ctx; (void)query;
  fprintf(stderr, "fixture path: %s\n", path);
  if (!strcmp(path, "/sync/ratings")) {
    pthread_mutex_lock(&raceLock); ratingRequests++; entered = 1; pthread_cond_broadcast(&raceCond);
    while (!released) pthread_cond_wait(&raceCond, &raceLock);
    pthread_mutex_unlock(&raceLock);
    reply = "{\"movies\":[]}";
  } else if (!strcmp(path, "/sync/last_activities")) {
    reply = "{\"watched_at\":\"2026-01-01T00:00:00Z\",\"server_time\":\"2026-01-01T00:00:00Z\"}";
  } else if (!strcmp(path, "/sync/watched")) reply = "{\"movies\":[],\"shows\":[]}";
  else if (!strcmp(path, "/sync/playback")) reply = "[]";
  else if (!strcmp(path, "/sync/dropped")) reply = "{\"shows\":[]}";
  else if (!strcmp(path, "/sync/seasons/dropped")) reply = "{\"seasons\":[]}";
  if (cursor && cap > 0) cursor[0] = 0;
  *status = 200; return strdup(reply);
}
static void awaitValue(int *value, int minimum) {
  struct timespec end; assert(!clock_gettime(CLOCK_REALTIME, &end)); end.tv_sec += 10;
  pthread_mutex_lock(&raceLock);
  while (*value < minimum) { int rc = pthread_cond_timedwait(&raceCond, &raceLock, &end); if (rc) fprintf(stderr, "fixture timeout: entered=%d completed=%d ratings=%d\n", entered, completed, ratingRequests); assert(!rc); }
  pthread_mutex_unlock(&raceLock);
}
#ifndef PROFILE_RACE_NO_MAIN
int main(void) {
  MdbSyncTransporte t = { .pedir = fakeRequest, .ctx = NULL };
  char file1[208], file2[208], *data;
  donoFalso = "offline-profile-owner";
  assert(dados_gravar(TOKEN(1), "fake-a\tfake-r\t4102444800\t42\tone\taaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\n"));
  assert(dados_gravar(TOKEN(2), "fake-b\tfake-r\t4102444800\t43\ttwo\tbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\n"));
  assert(mdblistauth_carregar_perfil(1));
  mdblistauth_arquivo(file1, sizeof file1, 1, "-retrato");
  mdblistauth_arquivo(file2, sizeof file2, 2, "-retrato");
  mdblistciclo_definir_transporte(&t); mdblistciclo_passo(0); awaitValue(&entered, 1);
  assert(mdblistauth_carregar_perfil(2)); ratingsSource = 0;
  mdblistciclo_perfil(2); mdblistciclo_notas(0);
  pthread_mutex_lock(&raceLock); released = 1; pthread_cond_broadcast(&raceCond); pthread_mutex_unlock(&raceLock);
  awaitValue(&completed, 1);
  data = dados_ler(file1); assert(!data); data = dados_ler(file2); assert(!data);
  assert(!mdblistciclo_inicializado());
  mdblistciclo_passo(0); awaitValue(&completed, 2);
  assert(mdblistciclo_inicializado());
  data = dados_ler(file2); assert(data); free(data);
  assert(ratingRequests == 1);
  puts("PASS real auth profile switch rejects stale ratings snapshot");
  return 0;
}

#endif
