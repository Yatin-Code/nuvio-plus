// T069 offline lock cache regressions.
#include "perfis.h"
#include "js.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char g_dir[256];
static void caminho(char *dst, size_t tam, const char *nome) {
  snprintf(dst, tam, "%s/%s", g_dir, nome);
}
char *dados_ler(const char *nome) {
  char c[512]; long z; char *b; FILE *f;
  caminho(c, sizeof c, nome);
  f = fopen(c, "rb");
  if (!f) return NULL;
  fseek(f, 0, SEEK_END); z = ftell(f); fseek(f, 0, SEEK_SET);
  b = malloc((size_t)z + 1);
  if (!b) { fclose(f); return NULL; }
  if (fread(b, 1, (size_t)z, f) != (size_t)z) { free(b); fclose(f); return NULL; }
  b[z] = 0; fclose(f); return b;
}
int dados_gravar(const char *nome, const char *conteudo) {
  char c[512]; FILE *f;
  caminho(c, sizeof c, nome);
  f = fopen(c, "wb");
  if (!f) return 0;
  fputs(conteudo, f); fclose(f); return 1;
}
int dados_apagar(const char *nome) {
  char c[512]; caminho(c, sizeof c, nome); return remove(c) == 0;
}
void fil_definir_perfil(int p) { (void)p; }
void fontepref_definir_perfil(int p) { (void)p; }
void legmem_definir_perfil(int p) { (void)p; }
void audiomem_definir_perfil(int p) { (void)p; }
void arteesc_definir_perfil(int p) { (void)p; }
void plugins_perfil_mudou(void) {}
void servidores_perfil_trocou(void) {}
int ajustes_addons_do_principal(void) { return 1; }

static const char *PERFIS_JSON =
  "[{\"profile_index\":1,\"name\":\"Alice\",\"avatar_color_hex\":\"#1E88E5\",\"is_primary\":true},"
  "{\"profile_index\":2,\"name\":\"Bob\",\"avatar_color_hex\":\"#E53935\",\"is_primary\":false}]";
static const char *LOCKS_JSON =
  "[{\"profile_id\":1,\"pin_enabled\":false},"
  "{\"profile_id\":2,\"pin_enabled\":true}]";

static int g_locksStatus = 200;
static const char *g_locksBody = NULL;
static int g_profilesStatus = 200;
static const char *g_profilesBody = NULL;

const char *sessao_usuario(void) { return "user-syn"; }
int sessao_identidade_local_copiar(char *u, size_t nu, char *j, size_t nj) {
  snprintf(u, nu, "user-syn"); snprintf(j, nj, "tok-syn"); return 1;
}
void sessao_token_recusado(const char *t) { (void)t; }
const char *nuvem_url(void) { return "https://example.invalid"; }
char *sessao_rpc(const char *fn, const char *body, int *st) {
  (void)body;
  if (st) *st = 200;
  if (!strcmp(fn, "get_sync_owner")) return strdup("\"owner-syn\"");
  if (!strcmp(fn, "sync_pull_profiles")) {
    if (st) *st = g_profilesStatus;
    return g_profilesBody ? strdup(g_profilesBody) : NULL;
  }
  if (!strcmp(fn, "sync_pull_profile_locks")) {
    if (st) *st = g_locksStatus;
    return g_locksBody ? strdup(g_locksBody) : NULL;
  }
#ifdef NV_TPK_NUVIO_HOME
  if (!strcmp(fn, "set_profile_pin") || !strcmp(fn, "clear_profile_pin"))
    return strdup("null");
#endif
  return NULL;
}
char *nuvem_rpc_com(const char *fn, const char *body, const char *bearer, int *st) {
  if (bearer) return sessao_rpc(fn, body, st);
  if (st) *st = 0;
  return NULL;
}

int main(int argc, char **argv) {
  const char *d = getenv("NUVIO_TESTE_DIR");
  assert(d && d[0]);
  snprintf(g_dir, sizeof g_dir, "%s", d);

  if (argc > 1 && !strcmp(argv[1], "seed")) {
    g_profilesStatus = 200; g_profilesBody = PERFIS_JSON;
    g_locksStatus = 200; g_locksBody = LOCKS_JSON;
    assert(perfis_puxar() == 2);
    assert(perfis_item(1)->temPin == 1);
    puts("OK seed: profile 2 locked in memory and perfis.txt");
    return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "locks_fail")) {
    perfis_carregar_ativo();
    assert(perfis_n() == 2 && perfis_item(1)->temPin == 1);
    g_profilesStatus = 200; g_profilesBody = PERFIS_JSON;
    g_locksStatus = 503; g_locksBody = NULL;
    assert(perfis_puxar() == 2);
    assert(perfis_item(1)->temPin == 1);
    g_profilesBody = "[{\"profile_index\":2},{\"profile_index\":1}]";
    g_locksStatus = 200; g_locksBody = "[{\"profile_id\":2,\"pin_enabled\":null}]";
    assert(perfis_puxar() == 2);
    assert(perfis_item(0)->indice == 2 && perfis_item(0)->temPin);
    assert(perfis_item(1)->indice == 1 && !perfis_item(1)->temPin);
    return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "check_preserved")) {
    perfis_carregar_ativo();
    assert(perfis_n() == 2 && perfis_item(0)->indice == 2 && perfis_item(0)->temPin);
    puts("PASS cached lock survives failed refresh and malformed row after reorder");
    return 0;
  }
#ifdef NV_TPK_NUVIO_HOME
  if (argc > 1 && !strcmp(argv[1], "set_pin_cache")) {
    g_profilesStatus = 200; g_profilesBody = PERFIS_JSON;
    g_locksStatus = 200; g_locksBody = "[{\"profile_id\":1,\"pin_enabled\":false},{\"profile_id\":2,\"pin_enabled\":false}]";
    assert(perfis_puxar() == 2);
    assert(perfis_item(1)->temPin == 0);
    assert(perfis_definir_pin(2, "1234", NULL) == 1);
    assert(perfis_item(1)->temPin == 1);
    return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "set_pin_reload")) {
    perfis_carregar_ativo();
    assert(perfis_n() == 2 && perfis_item(1)->temPin);
    assert(perfis_remover_pin(2, "1234") == 1);
    assert(!perfis_item(1)->temPin);
    return 0;
  }
  if (argc > 1 && !strcmp(argv[1], "clear_reload")) {
    perfis_carregar_ativo();
    assert(perfis_n() == 2 && !perfis_item(1)->temPin);
    puts("PASS setting and clearing PIN persist across restarts");
    return 0;
  }
#endif
  return 1;
}
