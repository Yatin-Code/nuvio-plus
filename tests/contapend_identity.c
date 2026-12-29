// Simulate switching accounts while an account-library pull is in flight.
#define main contapend_fixture_main
#define sessao_rpc fixture_rpc
#define sessao_usuario fixture_usuario
#include "contapend.c"
#undef main
#undef sessao_rpc
#undef sessao_usuario

static const char *currentOwner = "u-123";
static int switchAfterPull;
static int switchInsidePush, wrongOwner, failNextPull, refreshes;
const char *sessao_usuario(void) { return logada ? currentOwner : ""; }
int sessao_identidade_local_copiar(char *u, size_t nu, char *j, size_t nj) {
  if (!logada) return 0;
  snprintf(u, nu, "%s", currentOwner); snprintf(j, nj, "%s", currentOwner); return 1;
}
void sessao_token_recusado(const char *token) { assert(!strcmp(token, "u-123")); refreshes++; }
char *sessao_rpc(const char *fn, const char *body, int *st) {
  char *r = fixture_rpc(fn, body, st);
  if (switchAfterPull && !strcmp(fn, "sync_pull_library")) {
    switchAfterPull = 0;
    currentOwner = "other-account";
    generation++;
  }
  return r;
}
char *nuvem_rpc_com(const char *fn, const char *body, const char *token, int *st) {
  if (failNextPull && !strcmp(fn, "sync_pull_library")) {
    failNextPull = 0; *st = 401; return strdup("{}");
  }
  if (switchInsidePush && (!strcmp(fn, "sync_push_library_items") || !strcmp(fn, "sync_delete_library_items") || !strcmp(fn, "sync_push_watched_items"))) {
    switchInsidePush = 0; currentOwner = "other-account"; generation++;
    if (strcmp(token, "u-123")) wrongOwner++;
  }
  return sessao_rpc(fn, body, st);
}
int main(void) {
  zerar(); currentOwner = "u-123"; contapend_relogio(relogio); contapend_sem_fio(1);
  assert(contapend_lista("tt0000001", "movie", "Film", "", 1) == 1);
  switchAfterPull = 1;
  (void)contapend_enviar();
  assert(!strcmp(currentOwner, "other-account"));
  assert(nPushLib == 0); // never send the first account's change as the second
  currentOwner = "u-123"; contapend_esquecer(); assert(contapend_pendentes() == 1);
  zerar(); currentOwner = "u-123"; generation = 0; refreshes = 0;
  assert(contapend_lista("tt0000001", "movie", "Film", "", 1) == 1);
  failNextPull = 1;
  assert(contapend_enviar() == -1 && refreshes == 1 && contapend_pendentes() == 1);
  assert(contapend_enviar() == 1 && contapend_pendentes() == 0);
  zerar(); currentOwner = "u-123"; generation = 0; wrongOwner = 0;
  assert(contapend_lista("tt0000001", "movie", "Film", "", 1) == 1);
  switchInsidePush = 1;
  (void)contapend_enviar();
  assert(!strcmp(currentOwner, "other-account") && !wrongOwner);
  currentOwner = "u-123"; contapend_esquecer(); assert(contapend_pendentes() == 1);
  zerar(); currentOwner = "u-123"; generation = 0; wrongOwner = 0;
  assert(contapend_titulo("tt0000001", "movie", 1) == 1);
  switchInsidePush = 1;
  (void)contapend_enviar();
  assert(!strcmp(currentOwner, "other-account") && !wrongOwner);
  currentOwner = "u-123"; contapend_esquecer(); assert(contapend_pendentes() == 1);
  puts("contapend_identity: PASS"); return 0;
}
