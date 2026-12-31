// T077: real contapend.c watched-items push/delete guard using real mdbtrack_deve_pular_supabase.
// Offline fake RPCs and in-memory disk; no live network.
#define main contapend_original_main
#include "contapend.c"
#undef main
#include "mdblistauth.h"
#include "mdbtrack.h"
#include <assert.h>

static int pushCalls, deleteCalls;
static int mockCwFonte = 0;
static int mockMdbConnected, mockMdbProfile = 1;

int ajustes_cw_fonte(void) { return mockCwFonte; }
int mdblistauth_escopo(MbaEscopo *out) {
  if (!out) return 0;
  out->perfil = mockMdbProfile;
  out->geracao = 1;
  out->sessao = 1;
  return mockMdbConnected;
}

char *nuvem_rpc_com(const char *fn, const char *corpo, const char *bearer, int *st) {
  (void)bearer;
  if (!strcmp(fn, "sync_push_watched_items")) pushCalls++;
  else if (!strcmp(fn, "sync_delete_watched_items")) deleteCalls++;
  return sessao_rpc(fn, corpo, st);
}

int main(void) {
  contapend_relogio(relogio);
  contapend_sem_fio(1);

  // Queue push (+) and delete (-) on active profile 1.
  perfil = 1;
  assert(contapend_titulo("tt100", "movie", 1));
  agora += 1;
  assert(contapend_titulo("tt200", "movie", 0));

  // 1) MDBList selected + connected on active profile 1: skip push and delete.
  mockCwFonte = 4; /* AJ_CWF_MDBLIST */
  mockMdbConnected = 1;
  mockMdbProfile = 1;
  pushCalls = deleteCalls = 0;
  assert(contapend_enviar() == 0);
  assert(pushCalls == 0 && deleteCalls == 0);

  // 2) Active profile switches to 2 while profile 1 entries remain queued:
  //    profile 1 must NOT be suppressed by active profile 2's setting/connection.
  perfil = 2;
  mockMdbProfile = 2;
  pushCalls = deleteCalls = 0;
  assert(contapend_enviar() == 2);
  assert(pushCalls == 1 && deleteCalls == 1);

  // 3) MDBList selected + disconnected on active profile 1: falls back to Supabase.
  perfil = 1;
  mockCwFonte = 4;
  mockMdbConnected = 0;
  mockMdbProfile = 1;
  agora += 10;
  assert(contapend_titulo("tt300", "movie", 1));
  agora += 1;
  assert(contapend_titulo("tt400", "movie", 0));
  pushCalls = deleteCalls = 0;
  assert(contapend_enviar() == 2);
  assert(pushCalls == 1 && deleteCalls == 1);

  // 4) MDBList connected for profile 1, but source is All sources (0): uses Supabase.
  mockCwFonte = 0;
  mockMdbConnected = 1;
  mockMdbProfile = 1;
  agora += 10;
  assert(contapend_titulo("tt500", "movie", 1));
  pushCalls = deleteCalls = 0;
  assert(contapend_enviar() == 1);
  assert(pushCalls == 1 && deleteCalls == 0);

  puts("PASS T077 contapend.c watched-items MDBList push/delete guard");
  return 0;
}
