// T077: real sync.c watched-items pull guard using real mdbtrack_deve_pular_supabase.
// Offline fake RPCs and isolated temp dir; no live network.
#define main syncordem_original_main
#define nuvem_rpc_com syncordem_original_nuvem_rpc_com
#define contalib_ler_vistos syncordem_original_ler_vistos
#define contalib_aplicar_vistos syncordem_original_aplicar_vistos
#include "syncordem.c"
#undef main
#undef nuvem_rpc_com
#undef contalib_ler_vistos
#undef contalib_aplicar_vistos
#include "mdblistauth.h"
#include "mdbtrack.h"
#include "ajustes.h"
#include <assert.h>

static int pullCalls, applyCalls;
static int mockCwFonte = AJ_CWF_AMBAS;
static int mockMdbConnected, mockMdbProfile = 1;

int ajustes_cw_fonte(void) { return mockCwFonte; }
int mdblistauth_escopo(MbaEscopo *out) {
  if (!out) return 0;
  out->perfil = mockMdbProfile;
  out->geracao = 1;
  out->sessao = 1;
  return mockMdbConnected;
}
int contalib_ler_vistos(const char *j) { return j && strstr(j, "tt12345") ? 1 : 0; }
int contalib_aplicar_vistos(void) { applyCalls++; return 1; }

char *nuvem_rpc_com(const char *funcao, const char *corpo, const char *bearer, int *st) {
  if (!strcmp(funcao, "sync_pull_watched_items")) {
    pullCalls++;
    *st = 200;
    return strdup("[{\"content_id\":\"tt12345\",\"content_type\":\"movie\",\"title\":\"Movie\",\"watched_at\":1000}]");
  }
  return syncordem_original_nuvem_rpc_com(funcao, corpo, bearer, st);
}

int main(void) {
  // 1) MDBList selected + connected on active profile 1: skip pull and apply.
  mockCwFonte = AJ_CWF_MDBLIST;
  mockMdbConnected = 1;
  mockMdbProfile = 1;
  pullCalls = applyCalls = 0;
  escolher(1);
  ciclo();
  assert(pullCalls == 0 && applyCalls == 0);

  // 2) MDBList selected + disconnected: fall back to Supabase pull.
  mockMdbConnected = 0;
  pullCalls = applyCalls = 0;
  ciclo();
  assert(pullCalls == 1 && applyCalls == 1);

  // 3) MDBList connected for profile 2, active profile is 1: must NOT skip profile 1.
  mockMdbConnected = 1;
  mockMdbProfile = 2;
  pullCalls = applyCalls = 0;
  ciclo();
  assert(pullCalls == 1 && applyCalls == 1);

  // 4) MDBList connected for profile 1, but source is All sources: must NOT skip.
  mockCwFonte = AJ_CWF_AMBAS;
  mockMdbConnected = 1;
  mockMdbProfile = 1;
  pullCalls = applyCalls = 0;
  ciclo();
  assert(pullCalls == 1 && applyCalls == 1);

  puts("PASS T077 sync.c watched-items MDBList pull guard");
  return 0;
}
