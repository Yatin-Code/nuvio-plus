// Focused offline test for T122 avatar catalog 15-minute failed-refresh throttle.
#include "perfis.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static time_t fakeNow = 1800000000;
time_t __wrap_time(time_t *t) {
  if (t) *t = fakeNow;
  return fakeNow;
}

static int catalogCalls;
static int catalogMode; // 0 = fail, 1 = v1, 2 = empty, 3 = v2

// Minimal stubs required by perfis.c (no SDL/network).
void servidores_perfil_trocou(void) {}
void fil_definir_perfil(int p) { (void)p; }
void fontepref_definir_perfil(int p) { (void)p; }
void legmem_definir_perfil(int p) { (void)p; }
void audiomem_definir_perfil(int p) { (void)p; }
void arteesc_definir_perfil(int p) { (void)p; }
int ajustes_addons_do_principal(void) { return 0; }
int dados_gravar(const char *n, const char *t) { (void)n; (void)t; return 1; }
char *dados_ler(const char *n) { (void)n; return NULL; }
int sessao_tem_token(void) { return 1; }
int sessao_copiar_token(char *b, size_t n) { snprintf(b, n, "tok"); return 1; }
const char *sessao_usuario(void) { return "u-1"; }
void sessao_token_recusado(const char *t) { (void)t; }
char *sessao_rpc(const char *fn, const char *body, int *st) {
  (void)body;
  if (st) *st = 200;
  if (!strcmp(fn, "get_sync_owner")) return strdup("\"owner-1\"");
  if (!strcmp(fn, "sync_pull_profiles"))
    return strdup("[{\"profile_index\":1,\"name\":\"One\",\"avatar_id\":\"avatar_lalo\"}]");
  if (!strcmp(fn, "sync_pull_profile_locks")) return strdup("[]");
  return strdup("{}");
}
const char *nuvem_url(void) { return "https://cdn.example"; }
char *nuvem_rpc_com(const char *fn, const char *body, const char *bearer, int *st) {
  if (bearer) return sessao_rpc(fn, body, st);
  if (!strcmp(fn, "get_avatar_catalog")) {
    catalogCalls++;
    if (catalogMode == 0) { if (st) *st = 503; return NULL; }
    if (st) *st = 200;
    if (catalogMode == 1)
      return strdup("[{\"id\":\"avatar_lalo\",\"storage_path\":\"animals/v1.png\"}]");
    if (catalogMode == 2) return strdup("[]");
    return strdup("[{\"id\":\"avatar_lalo\",\"storage_path\":\"animals/v2.png\"}]");
  }
  if (st) *st = 0;
  return NULL;
}

int main(void) {
  // 1) First failure retries on the next load (no throttle).
  catalogMode = 0;
  perfis_puxar();
  assert(catalogCalls == 1);

  catalogMode = 1;
  perfis_puxar();
  assert(catalogCalls == 2);
  assert(perfis_n() == 1);
  assert(strstr(perfis_item(0)->avatarUrl, "animals/v1.png") != NULL);

  // 2) Within 15 minutes, refresh is skipped.
  fakeNow += 14 * 60;
  perfis_puxar();
  assert(catalogCalls == 2);

  // 3) After 15m+1s, failed refresh is throttled for 15 minutes and keeps v1.
  fakeNow += 61;
  catalogMode = 0;
  for (int i = 0; i < 5; i++) {
    perfis_puxar();
    fakeNow += 10;
  }
  assert(catalogCalls == 3);
  assert(strstr(perfis_item(0)->avatarUrl, "animals/v1.png") != NULL);

  // 4) Empty refresh does not clear existing v1.
  fakeNow += 15 * 60 + 1;
  catalogMode = 2;
  perfis_puxar();
  assert(catalogCalls == 4);
  assert(strstr(perfis_item(0)->avatarUrl, "animals/v1.png") != NULL);

  // 5) After 15m+1s, valid refresh updates to v2.
  fakeNow += 15 * 60 + 1;
  catalogMode = 3;
  perfis_puxar();
  assert(catalogCalls == 5);
  assert(strstr(perfis_item(0)->avatarUrl, "animals/v2.png") != NULL);

  puts("PASS T122 avatar catalog 15-minute refresh throttle");
  return 0;
}
