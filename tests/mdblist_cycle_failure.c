// Controlled early transport failure exercises cycle cleanup with real auth.
#define PROFILE_RACE_NO_MAIN
#include "mdblist_profile_race_auth.c"
static int lateFailure;
static char *failure(void *ctx, const char *path, const char *query,
                     char *cursor, int cap, int *status) {
  (void)ctx; (void)path; (void)query; (void)cursor; (void)cap;
  if (lateFailure && !strcmp(path, "/sync/last_activities")) {
    *status = 200; return strdup("{\"watched_at\":\"2026-01-01T00:00:00Z\",\"server_time\":\"2026-01-01T00:00:00Z\"}");
  }
  if (lateFailure && !strcmp(path, "/sync/watched")) {
    *status = 200; return strdup("{\"movies\":[{\"movie\":{\"ids\":{\"tmdb\":10}},\"watched_at\":\"2025-12-01T00:00:00Z\"}]}");
  }
  if (lateFailure >= 2 && !strcmp(path, "/sync/playback")) {
    *status = 200; return strdup("[]");
  }
  if (lateFailure == 3 && !strcmp(path, "/sync/dropped")) {
    *status = 200; return strdup("{\"shows\":[]}");
  }
  *status = 503;
  return NULL;
}
int main(int argc, char **argv) {
  lateFailure = argc > 1 ? (!strcmp(argv[1], "late") ? 1 : !strcmp(argv[1], "drops") ? 2 : !strcmp(argv[1], "seasons") ? 3 : 0) : 0;
  MdbSyncTransporte t = { .pedir = failure };
  donoFalso = "offline-profile-owner";
  assert(dados_gravar(TOKEN(1), "fake-a\tfake-r\t4102444800\t42\tone\taaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\n"));
  assert(mdblistauth_carregar_perfil(1));
  mdblistciclo_definir_transporte(&t);
  mdblistciclo_passo(0);
  awaitValue(&completed, 1);
  assert(!mdblistciclo_inicializado());
  puts("PASS cycle early transport failure cleanup");
  return 0;
}
