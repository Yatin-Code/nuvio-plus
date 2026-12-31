// Transporte HTTP do sync MDBList. Ve mdblistrede.h.
#include "mdblistrede.h"
#include "mdblistauth.h"
#include "rede.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define MDBREDE_BASE "https://api.mdblist.com/"
#define MDBREDE_PRAZO_MS 20000u
#define MDBREDE_ESPERA_TROCA 300        // ciclos de 10 ms: 3 s no maximo

// X-Next-Cursor do bloco de cabecalhos (case-insensitive, como o get do web).
static void cursorDoCabecalho(const char *cabecalhos, char *cursor, int cursorTam) {
  const char *p = cabecalhos;
  if (!p || !cursor || cursorTam <= 0) return;
  cursor[0] = 0;
  while (p && *p) {
    const char *fim = strchr(p, '\n');
    size_t n = fim ? (size_t)(fim - p) : strlen(p);
    if (n > 15 && !strncasecmp(p, "X-Next-Cursor:", 14)) {
      const char *v = p + 14;
      while (v < p + n && (unsigned char)*v <= ' ') v++;
      snprintf(cursor, (size_t)cursorTam, "%.*s", (int)(p + n - v), v);
      return;
    }
    if (!fim) break;
    p = fim + 1;
  }
}

// Caminho do web: /^\/(?!\/)[^?#]*$/ — uma barra so, sem ? nem #.
static int caminhoValido(const char *caminho) {
  size_t i, n;
  if (!caminho || caminho[0] != '/' || caminho[1] == '/') return 0;
  n = strlen(caminho);
  for (i = 0; i < n; i++)
    if (caminho[i] == '?' || caminho[i] == '#') return 0;
  return n > 1;
}

static char *corpoDoResposta(RedeResposta *r) {
  char *copia = strdup(r->corpo ? r->corpo : "");
  if (!copia) { rede_resposta_limpar(r); return NULL; }
  rede_resposta_limpar(r);
  return copia;
}

static char *pedirHttpMetodo(void *ctx, const char *caminho, const char *query,
                             const char *metodo, const char *json,
                             char *cursor, int cursorTam, int *status) {
  char url[700], token[300], bearer[340], tokenAntes[300];
  const char *cab[4];
  int tentativa;
  const MbaEscopo *escopo = ctx;
  if (status) *status = 0;
  if (cursor && cursorTam > 0) cursor[0] = 0;
  if (!caminhoValido(caminho)) { if (status) *status = -1; return NULL; }
  if (!mdblistauth_token_escopo(escopo, token, sizeof token)) {                          // sem vinculo: nem sai daqui
    if (status) *status = 401;
    return NULL;
  }
  cab[0] = "Accept: application/json";
  cab[2] = metodo ? "Content-Type: application/json" : NULL;
  cab[3] = NULL;
  for (tentativa = 0; tentativa < 2; tentativa++) {
    RedePedido p;
    RedeResposta r;
    int ok;
    snprintf(bearer, sizeof bearer, "Authorization: Bearer %s", token);
    cab[1] = bearer;
    int urlLen;
    if (query && *query) urlLen = snprintf(url, sizeof url, "%s%s?%s", MDBREDE_BASE,
                                           caminho + 1, query);
    else urlLen = snprintf(url, sizeof url, "%s%s", MDBREDE_BASE, caminho + 1);
    if (urlLen < 0 || (size_t)urlLen >= sizeof url) { if (status) *status = -1; return NULL; }
    memset(&p, 0, sizeof p);
    p.metodo = metodo;
    p.corpo = json;
    p.n_corpo = json ? strlen(json) : 0;
    p.url = url;
    p.cabecalhos = cab;
    p.prazo_ms = MDBREDE_PRAZO_MS;
    p.seguir = 0; /* mdbListAccount.request rejects redirects */
    p.max_bytes = REDE_CORPO_PADRAO;
    memset(&r, 0, sizeof r);
    ok = rede_pedir(&p, &r);
    if (!mdblistauth_escopo_atual(escopo)) {
      rede_resposta_limpar(&r);
      if (status) *status = -1;
      return NULL;
    }
    if (status) *status = r.status;
    if (ok != REDE_OK && !r.corpo) {
      rede_resposta_limpar(&r);
      if (status && r.status <= 0) *status = 0;
      return NULL;                          // transporte morto
    }
    cursorDoCabecalho(r.cabecalhos, cursor, cursorTam);
    if (r.status == 401 && tentativa == 0) {
      // O web refaz o token e tenta de novo: renovacao agora, espera curta
      // pela troca (o fio do mdblistauth grava o token novo), e sobe com o
      // token em vigor. Segundo 401: vinculo revogado.
      snprintf(tokenAntes, sizeof tokenAntes, "%s", token);
      if (!mdblistauth_renovar_escopo(escopo)) {
        rede_resposta_limpar(&r);
        if (status) *status = -1;
        return NULL;
      }
      {
        int i;
        for (i = 0; i < MDBREDE_ESPERA_TROCA; i++) {
          usleep(10 * 1000);
          if (!mdblistauth_token_escopo(escopo, token, sizeof token) ||
              strcmp(token, tokenAntes)) break;
        }
      }
      rede_resposta_limpar(&r);
      if (!token[0]) { if (status) *status = 401; return NULL; }
      continue;
    }
    if (r.status < 200 || r.status >= 300) {
      rede_resposta_limpar(&r);
      return NULL;                          // 4xx/5xx: resposta, nao corpo
    }
    return corpoDoResposta(&r);
  }
  if (status) *status = 401;
  return NULL;
}

static char *pedirHttp(void *ctx, const char *caminho, const char *query,
                       char *cursor, int cursorTam, int *status) {
  return pedirHttpMetodo(ctx, caminho, query, NULL, NULL, cursor, cursorTam, status);
}

char *mdblistrede_postar(const MbaEscopo *escopo, const char *caminho,
                         const char *query, const char *json, int *status) {
  if (!json) { if (status) *status = -1; return NULL; }
  return pedirHttpMetodo((void *)escopo, caminho, query, "POST", json, NULL, 0, status);
}

MdbSyncTransporte mdblistrede_transporte(MbaEscopo *escopo) {
  if (escopo) mdblistauth_escopo(escopo);
  MdbSyncTransporte t = { .pedir = pedirHttp, .ctx = escopo };
  return t;
}
