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
static int perfil = 1, logada = 1, travaSessaoFalha;
static long long agora = 1759000000000LL;
static long long relogio(void) { return agora; }
int perfis_ativo(void) { return perfil; }
uint64_t perfis_sessao_geracao(void) { return 0; }
int perfis_sessao_travar(uint64_t g) { (void)g; return !travaSessaoFalha; }
void perfis_sessao_destravar(void) {}
int sessao_logada(void) { return logada; }
const char *sessao_usuario(void) { return logada ? "u-123" : ""; }
const char *dados_cliente_id(void) { return "cliente-teste"; }

static struct { char nome[128]; char *conteudo; } disco[8];
static int discoFalha;
static const char *discoFalhaPrefixo;
static int indiceDisco(const char *n) {
  for (int i = 0; i < 8; i++) if (disco[i].conteudo && !strcmp(n, disco[i].nome)) return i;
  return -1;
}
char *dados_ler(const char *n) {
  int i = indiceDisco(n);
  return i < 0 ? NULL : strdup(disco[i].conteudo);
}
int dados_gravar(const char *n, const char *c) {
  int i = indiceDisco(n);
  if (discoFalha && (!discoFalhaPrefixo || !strncmp(n, discoFalhaPrefixo, strlen(discoFalhaPrefixo)))) return 0;
  if (i < 0) for (i = 0; i < 8 && disco[i].conteudo; i++) {}
  if (i >= 8) return 0;
  char *copy = strdup(c);
  if (!copy) return 0;
  snprintf(disco[i].nome, sizeof disco[i].nome, "%s", n);
  free(disco[i].conteudo); disco[i].conteudo = copy; return 1;
}
int dados_apagar(const char *n) {
  int i = indiceDisco(n);
  if (i >= 0) { free(disco[i].conteudo); disco[i].conteudo = NULL; }
  return 1;
}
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
static int ignorarStatus;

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
      char *cp;
      int k = -1, i;
      assert(js_texto(q, f, "content_id", id, sizeof id));
      cp = malloc(lin);
      assert(cp);
      memcpy(cp, q, lin - 1); cp[lin - 1] = 0;
      if (ignorarStatus && !strcmp(id, "tt0111161")) {
        free(cp);
        cp = strdup("{\"content_id\":\"tt0111161\",\"status\":\"plantowatch\",\"status_updated_at\":100}");
        assert(cp);
      }
      for (i = 0; i < nLinhas[p]; i++) {
        char eid[64];
        if (js_texto(linhas[p][i], NULL, "content_id", eid, sizeof eid) && !strcmp(eid, id)) { k = i; break; }
      }
      if (k >= 0) { free(linhas[p][k]); linhas[p][k] = cp; }
      else { assert(nLinhas[p] < SV_MAX); linhas[p][nLinhas[p]++] = cp; }
    }
    return strdup("null");
  }
  if (!strcmp(fn, "sync_delete_library_items")) {
    const char *a = js_array(corpo, NULL, "p_keys"), *q;
    int p = (int)js_num(corpo, NULL, "p_profile_id", 1) - 1;
    if (p < 0 || p > 1) p = 0;
    assert(strstr(corpo, "\"p_origin_client_id\":\"cliente-teste\""));
    nPushLib++;
    snprintf(ultimoPush, sizeof ultimoPush, "%s", corpo);
    for (q = a; q; q = js_prox(js_fim(q))) {
      char id[64];
      int i;
      assert(js_texto(q, js_fim(q), "content_id", id, sizeof id));
      for (i = 0; i < nLinhas[p]; i++) {
        char eid[64];
        if (js_texto(linhas[p][i], NULL, "content_id", eid, sizeof eid) && !strcmp(eid, id)) {
          free(linhas[p][i]);
          linhas[p][i] = linhas[p][--nLinhas[p]];
          break;
        }
      }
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
  for (i = 0; i < 8; i++) { free(disco[i].conteudo); disco[i].conteudo = NULL; disco[i].nome[0] = 0; }
  contapend_esquecer();
  for (i = 0; i < 2; i++) for (j = 0; j < nLinhas[i]; j++) free(linhas[i][j]);
  memset(nLinhas, 0, sizeof nLinhas);
  nPushLib = 0; ignorarStatus = 0; ultimoPush[0] = 0;
  perfil = 1; logada = 1; copiaBib = NULL; discoFalha = 0; discoFalhaPrefixo = NULL;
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

  // 3. statusUpdatedAt camelCase: atualizar status mais novo normaliza para
  //    status_updated_at; status mais velho e superado sem sobrescrever.
  zerar();
  semeia(0, "{\"content_id\":\"tt0245429\",\"content_type\":\"movie\",\"name\":\"Camel\","
            "\"status\":\"hold\",\"statusUpdatedAt\":1720000002000,\"added_at\":1720000002000}");
  semeia(0, "{\"content_id\":\"ttALT\",\"status\":\"watching\",\"status_updated_at\":null,\"statusUpdatedAt\":123}");
  assert(contapend_lista_status("tt0245429", "movie", "Camel", "", SALVOS_CONCLUIDO, 1720000003000LL) == 1);
  assert(contapend_lista_status("ttALT", "movie", "Alt", "", SALVOS_PAUSADO, 122) == 1);
  assert(contapend_enviar() == 2 && nPushLib == 1);
  conferir("tt0245429", "\"completed\"", "1720000003000");
  assert(!linhaDoPush("ttALT"));
  assert(strstr(linhas[0][1], "\"status\":\"watching\""));
  OK("statusUpdatedAt camelCase preservado e atualizado so quando local e mais novo");

  // 4. Sem gesto nao ha RPC nenhuma (a lista so e relida para o merge).
  zerar();
  semeia(0, "{\"content_id\":\"tt0111161\",\"status\":\"dropped\",\"added_at\":1}");
  assert(contapend_enviar() == 0 && nPushLib == 0);
  OK("jornal vazio: nenhuma escrita na conta");

  // A change to a status on an existing item must be sent and verified.
  zerar();
  semeia(0, "{\"content_id\":\"tt0111161\",\"content_type\":\"movie\",\"name\":\"Filme\","
            "\"status\":\"plantowatch\",\"status_updated_at\":100,\"added_at\":1}");
  assert(contapend_lista_status("tt0111161", "movie", "Filme", "", SALVOS_CONCLUIDO, 200) == 1);
  assert(contapend_enviar() == 1 && nPushLib == 1);
  conferir("tt0111161", "\"completed\"", "200");
  OK("status local chega a uma linha remota existente");

  // A later remote change is not overwritten by older local intent.
  zerar();
  semeia(0, "{\"content_id\":\"tt0111161\",\"content_type\":\"movie\",\"name\":\"Filme\","
            "\"status\":\"dropped\",\"status_updated_at\":300,\"added_at\":1}");
  assert(contapend_lista_status("tt0111161", "movie", "Filme", "", SALVOS_CONCLUIDO, 200) == 1);
  assert(contapend_enviar() == 1 && nPushLib == 0);
  assert(strstr(linhas[0][0], "\"status\":\"dropped\""));
  OK("status remoto mais recente prevalece");

  zerar();
  semeia(0, "{\"content_id\":\"tt0111161\",\"content_type\":\"movie\","
            "\"status\":\"watching\",\"status_updated_at\":200,\"added_at\":1}");
  assert(contapend_lista_status("tt0111161", "movie", "Filme", "", SALVOS_CONCLUIDO, 200) == 1);
  contapend_esquecer(); // simulated restart: reload the pending status from disk
  ignorarStatus = 1;
  assert(contapend_enviar() == -1 && contapend_pendentes() == 1);
  ignorarStatus = 0;
  assert(contapend_enviar() == 1 && contapend_pendentes() == 0);
  conferir("tt0111161", "\"completed\"", "200");
  OK("releitura confirma status e retry conserva gesto apos reinicio");

  zerar();
  discoFalha = 1;
  assert(contapend_lista_status("tt0111161", "movie", "Filme", "", SALVOS_CONCLUIDO, 200) == -1);
  assert(contapend_pendentes() == 0);
  discoFalha = 0;
  assert(contapend_lista_status("tt0111161", "movie", "Filme", "", SALVOS_CONCLUIDO, 200) == 1);
  discoFalha = 1;
  assert(contapend_lista_status("tt0111161", "movie", "Filme", "", SALVOS_ABANDONADO, 201) == -1);
  discoFalha = 0;
  semeia(0, "{\"content_id\":\"tt0111161\",\"status\":\"plantowatch\",\"status_updated_at\":100}");
  assert(contapend_enviar() == 1);
  conferir("tt0111161", "\"completed\"", "200");
  OK("falha ao gravar preserva a intencao anterior");

  zerar();
  assert(contapend_lista_status("tt0111161", "movie", "Filme", "", SALVOS_PLANEJADO, 100) == 1);
  assert(contapend_lista_status("tt0111161", "movie", "Filme", "", SALVOS_CONCLUIDO, 200) == 1);
  assert(contapend_lista_status("tt0111161", "movie", "Filme", "", SALVOS_PAUSADO, 150) == 0);
  contapend_esquecer();
  assert(contapend_enviar() == 1 && nPushLib == 1);
  conferir("tt0111161", "\"completed\"", "200");
  OK("status mais novo de item novo persiste no jornal e chega a conta");

  fprintf(stderr, "librarystatus: tudo ok\n");
  return 0;
}
