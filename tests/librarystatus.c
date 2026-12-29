// Status da biblioteca da conta (T021/T022): sync_push_library é LER-MESCLAR-
// ESCREVER — cada linha remota volta no p_items. O web (toRemoteItem,
// savedLibrarySyncService.js) SEMPRE manda "status" e "status_updated_at";
// o nativo omitia as duas e APAGAVA da conta o status que outro aparelho ou a
// automacao do web (libraryStatusRules/Automation) tinha posto.
//
// Servidor falso em memoria, mesmo desenho de tests/contapend.c: a "conta"
// guarda linhas JSON cruas por perfil e o push SUBSTITUI a lista — o pior
// caso, porque uma linha regravada sem status some de verdade.
#include "contapend.h"
#include "vistoep.h"
#include "js.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define OK(s) fprintf(stderr, "ok  %s\n", s)

// ---------------------------------------------------------------- dubles
static int perfil = 1, logada = 1;
static long long agora = 1759000000000LL;
static long long relogio(void) { return agora; }
int perfis_ativo(void) { return perfil; }
uint64_t perfis_sessao_geracao(void) { return 0; }
int perfis_sessao_travar(uint64_t g) { (void)g; return 1; }
void perfis_sessao_destravar(void) {}
int sessao_logada(void) { return logada; }
const char *sessao_usuario(void) { return logada ? "u-123" : ""; }
const char *dados_cliente_id(void) { return "cliente-teste"; }

static char *disco; static char discoNome[128];
char *dados_ler(const char *n) {
  if (!disco || strcmp(n, discoNome)) return NULL;
  return strdup(disco);
}
int dados_gravar(const char *n, const char *c) {
  snprintf(discoNome, sizeof discoNome, "%s", n);
  free(disco); disco = strdup(c); return 1;
}
int dados_apagar(const char *n) { (void)n; free(disco); disco = NULL; return 1; }
static const char *copiaBib;
char *contacache_ler(const char *s, int p, const char *u, long *q) {
  (void)s; (void)p; (void)u; (void)q;
  return copiaBib ? strdup(copiaBib) : NULL;
}
void cat_historico_definir_id(const char *i, const char *t, int v) {
  (void)i; (void)t; (void)v;
}

// ---- servidor: linhas JSON cruas por perfil -------------------------------
#define SV_MAX 64
static char *linhas[2][SV_MAX]; static int nLinhas[2];
static char ultimoPush[1 << 20];
static int nPushLib;

static void puxaPagina(const char *corpo, char *saida, size_t cap) {
  int p = (int)js_num(corpo, NULL, "p_profile_id", 1) - 1;
  int lim = (int)js_num(corpo, NULL, "p_limit", 0);
  int off = (int)js_num(corpo, NULL, "p_offset", 0);
  int i, k = 0, out = 0;
  size_t n = (size_t)snprintf(saida, cap, "[");
  if (p < 0 || p > 1) p = 0;
  for (i = 0; i < nLinhas[p]; i++) {
    if (k++ < off) continue;
    if (out == lim) break;
    int wrote = snprintf(saida + n, cap - n, "%s%s", out ? "," : "", linhas[p][i]);
    assert(wrote >= 0 && (size_t)wrote + 2 <= cap - n);
    n += (size_t)wrote;
    out++;
  }
  snprintf(saida + n, cap - n, "]");
}

char *sessao_rpc(const char *fn, const char *corpo, int *st) {
  *st = 200;
  if (!strcmp(fn, "sync_pull_library")) {
    static char resp[1 << 19];
    puxaPagina(corpo, resp, sizeof resp);
    return strdup(resp);
  }
  if (!strcmp(fn, "sync_push_library")) {
    assert(!"sync_push_library must never be called");
    return NULL;
  }
  if (!strcmp(fn, "sync_push_library_items")) {
    const char *a = js_array(corpo, NULL, "p_items"), *q;
    int p = (int)js_num(corpo, NULL, "p_profile_id", 1) - 1;
    if (p < 0 || p > 1) p = 0;
    assert(strstr(corpo, "\"p_origin_client_id\":\"cliente-teste\""));
    nPushLib++;
    snprintf(ultimoPush, sizeof ultimoPush, "%s", corpo);
    for (q = a; q; q = js_prox(js_fim(q))) {
      const char *f = js_fim(q);
      char id[64];
      size_t lin = (size_t)(f - q) + 1;
      char *cp = malloc(lin);
      int idx = -1, i;
      assert(cp && js_texto(q, f, "content_id", id, sizeof id));
      memcpy(cp, q, lin - 1); cp[lin - 1] = 0;
      for (i = 0; i < nLinhas[p]; i++) {
        char eid[64];
        if (js_texto(linhas[p][i], NULL, "content_id", eid, sizeof eid) && !strcmp(eid, id)) { idx = i; break; }
      }
      if (idx >= 0) { free(linhas[p][idx]); linhas[p][idx] = cp; }
      else { assert(nLinhas[p] < SV_MAX); linhas[p][nLinhas[p]++] = cp; }
    }
    return strdup("null");
  }
  // Vistos nao sao assunto aqui; se aparecer, responde vazio.
  if (!strcmp(fn, "sync_push_watched_items") ||
      !strcmp(fn, "sync_delete_watched_items") ||
      !strcmp(fn, "sync_pull_watched_items"))
    return strdup("[]");
  assert(!"rpc inesperada");
  return NULL;
}

static void semeia(int p, const char *json) {
  assert(p >= 0 && p < 2 && nLinhas[p] < SV_MAX);
  linhas[p][nLinhas[p]++] = strdup(json);
}
static void zerar(void) {
  int i, j;
  free(disco); disco = NULL; discoNome[0] = 0;
  contapend_esquecer();
  for (i = 0; i < 2; i++) for (j = 0; j < nLinhas[i]; j++) free(linhas[i][j]);
  memset(nLinhas, 0, sizeof nLinhas);
  nPushLib = 0; ultimoPush[0] = 0;
  perfil = 1; logada = 1; copiaBib = NULL;
  vistoep_esquecer();
}

// A linha de `id` dentro do p_items do ultimo push.
static const char *linhaDoPush(const char *id) {
  const char *a = js_array(ultimoPush, NULL, "p_items"), *q;
  for (q = a; q; q = js_prox(js_fim(q))) {
    char cid[64];
    if (js_texto(q, js_fim(q), "content_id", cid, sizeof cid) && !strcmp(cid, id))
      return q;
  }
  return NULL;
}

static void conferir(const char *id, const char *status, const char *quando) {
  const char *q = linhaDoPush(id);
  char valor[64];
  assert(q);
  assert(js_bruto(q, js_fim(q), "status", valor, sizeof valor) && !strcmp(valor, status));
  assert(js_bruto(q, js_fim(q), "status_updated_at", valor, sizeof valor) && !strcmp(valor, quando));
}

int main(void) {
  contapend_relogio(relogio);
  contapend_sem_fio(1);

  // 1. Adicionar item novo NAO toca nem regrava linhas remotas existentes.
  zerar();
  semeia(0, "{\"content_id\":\"tt0111161\",\"content_type\":\"movie\",\"name\":\"O Poderoso\","
            "\"status\":\"completed\",\"status_updated_at\":1720000000000,\"added_at\":1700000000000}");
  semeia(0, "{\"content_id\":\"tt0903747\",\"content_type\":\"series\",\"name\":\"Show\","
            "\"status\":\"watching\",\"status_updated_at\":1720000001000,\"added_at\":1700000001000}");
  assert(contapend_lista("tt0068646", "movie", "Novo", "", 1) == 1);
  assert(contapend_enviar() == 1 && nPushLib == 1);
  assert(!linhaDoPush("tt0111161") && !linhaDoPush("tt0903747"));
  conferir("tt0068646", "null", "null");
  assert(strstr(linhas[0][0], "\"status\":\"completed\""));
  assert(strstr(linhas[0][1], "\"status\":\"watching\""));
  OK("push por item preserva linhas remotas sem regrava-las");

  // 2. Linha remota SEM status nao e regravada ao salvar outro item.
  zerar();
  semeia(0, "{\"content_id\":\"tt0137523\",\"content_type\":\"movie\",\"name\":\"Antigo\","
            "\"added_at\":1700000000000}");
  assert(contapend_lista("tt0089885", "movie", "Outro", "", 1) == 1);
  assert(contapend_enviar() == 1 && nPushLib == 1);
  assert(!linhaDoPush("tt0137523"));
  conferir("tt0089885", "null", "null");
  OK("item novo sai com chaves status nulas sem tocar item sem status");

  // 3. Linhas com statusUpdatedAt camelCase ficam intactas ao adicionar outro item.
  zerar();
  semeia(0, "{\"content_id\":\"tt0245429\",\"content_type\":\"movie\",\"name\":\"Camel\","
            "\"status\":\"hold\",\"statusUpdatedAt\":1720000002000,\"added_at\":1720000002000}");
  semeia(0, "{\"content_id\":\"ttALT\",\"status\":\"watching\",\"status_updated_at\":null,\"statusUpdatedAt\":123}");
  assert(contapend_lista("tt0109830", "movie", "Mais", "", 1) == 1);
  assert(contapend_enviar() == 1 && nPushLib == 1);
  assert(!linhaDoPush("tt0245429") && !linhaDoPush("ttALT"));
  assert(strstr(linhas[0][0], "\"status\":\"hold\""));
  assert(strstr(linhas[0][1], "\"status\":\"watching\""));
  OK("linhas com statusUpdatedAt camelCase ficam intactas no push por item");

  // 4. Sem gesto nao ha RPC nenhuma (a lista so e relida para o merge).
  zerar();
  semeia(0, "{\"content_id\":\"tt0111161\",\"status\":\"dropped\",\"added_at\":1}");
  assert(contapend_enviar() == 0 && nPushLib == 0);
  OK("jornal vazio: nenhuma escrita na conta");

  fprintf(stderr, "librarystatus: tudo ok\n");
  return 0;
}
