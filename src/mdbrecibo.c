// Decodificador do recibo de historico do MDBList. Ver mdbrecibo.h.
#include "mdbrecibo.h"
#include "idirmaos.h"
#include "js.h"
#include <ctype.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Valor da chave na PROFUNDIDADE 1 do primeiro objeto de [ini,fim) — mesma
// leitura que simkl.c usa, para "ids"/"show" de um play nao serem confundidos
// com campos internos de outros objetos.
static int valorRaiz(const char *ini, const char *fim, const char *chave,
                     const char **vi, const char **vf) {
  const char *p = ini;
  size_t n = strlen(chave);
  int prof = 0;
  if (!p) return 0;
  if (!fim) fim = p + strlen(p);
  while (p < fim && *p != '{') p++;
  for (; p < fim && *p; p++) {
    if (*p == '"') {
      const char *a = p + 1, *q = a;
      while (q < fim && *q && *q != '"') q += (*q == '\\' && q[1]) ? 2 : 1;
      if (prof == 1 && (size_t)(q - a) == n && !strncmp(a, chave, n)) {
        const char *v = q + 1;
        while (v < fim && (unsigned char)*v <= ' ') v++;
        if (v < fim && *v == ':') {
          for (v++; v < fim && (unsigned char)*v <= ' '; v++);
          *vi = v;
          if (*v == '{' || *v == '[') *vf = js_fim(v);
          else if (*v == '"') {
            const char *r = v + 1;
            while (r < fim && *r && *r != '"') r += (*r == '\\' && r[1]) ? 2 : 1;
            *vf = r < fim ? r + 1 : fim;
          } else {
            const char *r = v;
            while (r < fim && *r != ',' && *r != '}' && *r != ']') r++;
            *vf = r;
          }
          return *vf > *vi;
        }
      }
      if (q >= fim || !*q) break;
      p = q;
      continue;
    }
    if (*p == '{' || *p == '[') prof++;
    else if ((*p == '}' || *p == ']') && --prof == 0) break;
  }
  return 0;
}

static int textoEm(const char *ini, const char *fim, const char *chave,
                   char *dst, size_t tam) {
  const char *vi, *vf;
  if (!valorRaiz(ini, fim, chave, &vi, &vf)) return 0;
  return js_cadeia(vi, dst, tam) && dst[0];
}

// positiveId do oficial: numero ou texto de inteiros > 0, sem sinal/espaco
// interno. Aceita a chave pura ou com sufixo "id" (tmdbid).
static long idPositivo(const char *ini, const char *fim, const char *chave) {
  char nome[24], valor[32];
  const char *vi, *vf;
  const char *s, *end;
  unsigned long long v = 0;
  const unsigned long long limite = LONG_MAX < 9007199254740991LL
                                      ? (unsigned long long)LONG_MAX
                                      : 9007199254740991ULL;
  if (!valorRaiz(ini, fim, chave, &vi, &vf) ||
      (vf - vi == 4 && !strncmp(vi, "null", 4))) {
    snprintf(nome, sizeof nome, "%sid", chave);
    if (!valorRaiz(ini, fim, nome, &vi, &vf)) return 0;
  }
  if (*vi == '"') {
    if (!js_cadeia(vi, valor, sizeof valor)) return 0;
    s = valor; end = valor + strlen(valor);
  } else {
    char *depois;
    double numero;
    size_t n = (size_t)(vf - vi);
    if (!n || n >= sizeof valor || (*vi != '-' && !isdigit((unsigned char)*vi))) return 0;
    memcpy(valor, vi, n); valor[n] = 0;
    numero = strtod(valor, &depois);
    while (isspace((unsigned char)*depois)) depois++;
    if (*depois || !isfinite(numero) || numero < 1 || numero > (double)limite ||
        floor(numero) != numero) return 0;
    return (long)numero;
  }
  while (s < end && isspace((unsigned char)*s)) s++;
  while (end > s && isspace((unsigned char)end[-1])) end--;
  if (s == end || *s < '1' || *s > '9') return 0;
  for (; s < end; s++) {
    unsigned d;
    if (*s < '0' || *s > '9') return 0;
    d = (unsigned)(*s - '0');
    if (v > (limite - d) / 10) return 0;
    v = v * 10 + d;
  }
  return (long)v;
}

static int imdbValido(const char *s) {
  int i;
  if (!s || s[0] != 't' || s[1] != 't') return 0;
  if (!isdigit((unsigned char)s[2])) return 0;
  for (i = 3; s[i]; i++) if (!isdigit((unsigned char)s[i])) return 0;
  return 1;
}

// mdbIds: imdb so entra se for tt\d+; numericos via idPositivo; mdblist e
// texto nao-vazio. Objeto sem nenhum id util e resposta invalida.
static int lerIds(const char *ini, const char *fim, MdbIds *out) {
  memset(out, 0, sizeof *out);
  {
    const char *vi, *vf;
    char bruto[24];
    if (textoEm(ini, fim, "imdb", bruto, sizeof bruto)) {
      if (imdbValido(bruto)) snprintf(out->imdb, sizeof out->imdb, "%s", bruto);
    } else if (textoEm(ini, fim, "imdbid", bruto, sizeof bruto) && imdbValido(bruto)) {
      snprintf(out->imdb, sizeof out->imdb, "%s", bruto);
    }
    (void)vi; (void)vf;
  }
  out->tmdb = idPositivo(ini, fim, "tmdb");
  out->tvdb = idPositivo(ini, fim, "tvdb");
  out->trakt = idPositivo(ini, fim, "trakt");
  {
    const char *vi, *vf;
    char mdb[48];
    if (textoEm(ini, fim, "mdblist", mdb, sizeof mdb))
      snprintf(out->mdblist, sizeof out->mdblist, "%s", mdb);
    else if (valorRaiz(ini, fim, "mdblist", &vi, &vf)) {
      long v = strtol(vi, NULL, 10);
      if (v > 0) snprintf(out->mdblist, sizeof out->mdblist, "%ld", v);
    }
  }
  return out->imdb[0] || out->tmdb || out->tvdb || out->trakt || out->mdblist[0];
}

int mdbrecibo_casa(const MdbIds *a, const MdbIds *b) {
  if (!a || !b) return 0;
  if (a->imdb[0] && b->imdb[0] && !strcmp(a->imdb, b->imdb)) return 1;
  if (a->tmdb && a->tmdb == b->tmdb) return 1;
  if (a->tvdb && a->tvdb == b->tvdb) return 1;
  if (a->trakt && a->trakt == b->trakt) return 1;
  if (a->mdblist[0] && b->mdblist[0] && !strcmp(a->mdblist, b->mdblist)) return 1;
  return 0;
}

int mdbrecibo_compativel(const MdbIds *a, const MdbIds *b) {
  if (!a || !b) return 0;
  if (a->imdb[0] && b->imdb[0] && strcmp(a->imdb, b->imdb)) return 0;
  if (a->tmdb && b->tmdb && a->tmdb != b->tmdb) return 0;
  if (a->tvdb && b->tvdb && a->tvdb != b->tvdb) return 0;
  if (a->trakt && b->trakt && a->trakt != b->trakt) return 0;
  if (a->mdblist[0] && b->mdblist[0] && strcmp(a->mdblist, b->mdblist)) return 0;
  return 1;
}

static void mesclarIds(const MdbIds *alvo, const MdbIds *recibo, MdbIds *out) {
  *out = *alvo;
  if (recibo->imdb[0]) snprintf(out->imdb, sizeof out->imdb, "%s", recibo->imdb);
  if (recibo->tmdb) out->tmdb = recibo->tmdb;
  if (recibo->tvdb) out->tvdb = recibo->tvdb;
  if (recibo->trakt) out->trakt = recibo->trakt;
  if (recibo->mdblist[0]) snprintf(out->mdblist, sizeof out->mdblist, "%s", recibo->mdblist);
}

static long contaArray(const char *ini, const char *fim, const char *chave) {
  const char *vi, *vf, *p;
  long n = 0;
  if (!valorRaiz(ini, fim, chave, &vi, &vf) || *vi != '[') return 0;
  for (p = vi + 1; p && p < vf; ) {
    while (p < vf && (*p == ' ' || *p == ',' || *p == '\n' || *p == '\r' || *p == '\t')) p++;
    if (p >= vf || *p == ']') break;
    n++;
    p = js_prox(js_fim(p));
    if (!p) break;
  }
  return n;
}

// Soma not_found (arrays contam itens, numeros contam a si) e confere que
// nenhum valor e negativo/fracionario — o oficial rejeita a pagina inteira.
static int somaNaoEncontrados(const char *ini, const char *fim, long *total) {
  static const char *const chaves[] = { "movies", "shows", "seasons", "episodes" };
  const char *vi, *vf;
  int i;
  *total = 0;
  if (!valorRaiz(ini, fim, "not_found", &vi, &vf)) return 1;
  if (vf - vi == 4 && !strncmp(vi, "null", 4)) return 1;
  if (*vi != '{') return 0;
  // Unknown fields are not safe to ignore: the reference sums every field.
  // Until generic value counting is supported, reject these receipts.
  {
    const char *p;
    int depth = 0;
    for (p = vi; p < vf && *p; p++) {
      if (*p == '"') {
        const char *start = ++p, *end, *next;
        while (p < vf && *p && *p != '"') {
          if (*p == '\\' && p + 1 < vf) p++;
          p++;
        }
        if (p >= vf || !*p) return 0;
        end = p; next = p + 1;
        while (next < vf && isspace((unsigned char)*next)) next++;
        if (depth == 1 && next < vf && *next == ':') {
          int known = 0;
          for (i = 0; i < 4; i++)
            if ((size_t)(end - start) == strlen(chaves[i]) &&
                !memcmp(start, chaves[i], (size_t)(end - start))) known = 1;
          if (!known) return 0;
        }
      } else if (*p == '{' || *p == '[') depth++;
      else if (*p == '}' || *p == ']') depth--;
    }
  }
  for (i = 0; i < 4; i++) {
    const char *ci, *cf;
    if (!valorRaiz(vi, vf, chaves[i], &ci, &cf)) continue;
    if (*ci == '[') {
      *total += contaArray(vi, vf, chaves[i]);
    } else {
      double d = strtod(ci, NULL);
      if (!isfinite(d) || d < 0 || d >= (double)LONG_MAX || floor(d) != d ||
          d > (double)(LONG_MAX - *total)) return 0;
      *total += (long)d;
    }
  }
  return 1;
}

int mdbrecibo_decodificar(const char *json, const MdbAlvo *mudancas, int nMud,
                          int remove, MdbAlvo *out, int maxOut, int *nOut,
                          int *completo, int *precisaSnapshot) {
  const char *fim, *ci, *cf;
  long falhas, esperadosEpis = 0, esperadosFilmes = 0;
  double contagem;
  int i, nConf = 0;
  if (!json || !mudancas || nMud < 0 || maxOut < 0 || !out || !nOut || !completo ||
      !precisaSnapshot)
    return -1;
  *nOut = 0; *completo = 0; *precisaSnapshot = 1;
  fim = json + strlen(json);
  while (*json && (unsigned char)*json <= ' ') { json++; }
  if (*json != '{') return -1;
  for (i = 0; i < nMud; i++) {
    if (mudancas[i].episodio) esperadosEpis++; else esperadosFilmes++;
  }
  if (!somaNaoEncontrados(json, fim, &falhas)) return -1;
  {
    const char *ei, *ef;
    long erros = 0;
    if (valorRaiz(json, fim, "errors", &ei, &ef) &&
        !(ef - ei == 4 && !strncmp(ei, "null", 4))) {
      if (*ei != '[') return -1;
      erros = contaArray(json, fim, "errors");
    }
    // Recibo completo: sem falhas/erros e com todos os contadores pedidos.
    *completo = 1;
    if (falhas || erros) *completo = 0;
    if (valorRaiz(json, fim, remove ? "deleted" : "updated", &ci, &cf) && *ci == '{') {
      if (esperadosFilmes) {
        contagem = js_num(ci, cf, "movies", 0);
        if (contagem < esperadosFilmes) *completo = 0;
      }
      if (esperadosEpis) {
        contagem = js_num(ci, cf, "episodes", 0);
        if (contagem < esperadosEpis) *completo = 0;
      }
    } else if (remove && valorRaiz(json, fim, "removed", &ci, &cf) && *ci == '{') {
      if (esperadosFilmes && js_num(ci, cf, "movies", 0) < esperadosFilmes)
        *completo = 0;
      if (esperadosEpis && js_num(ci, cf, "episodes", 0) < esperadosEpis)
        *completo = 0;
    } else if (esperadosFilmes || esperadosEpis) {
      *completo = 0;
    }
  }
  if (!remove) {
    const char *pi, *pf, *p;
    if (!valorRaiz(json, fim, "plays", &pi, &pf) ||
        (pf - pi == 4 && !strncmp(pi, "null", 4))) {
      // Sem plays: confirmado vazio (o fallback abaixo decide).
      pi = NULL;
    } else if (*pi != '[' || pf <= pi + 1 || pf[-1] != ']') {
      return -1;
    }
    for (p = pi ? pi + 1 : NULL; p; ) {
      while (p < pf && isspace((unsigned char)*p)) p++;
      if (p == pf - 1 && *p == ']') break;
      if (p >= pf - 1 || *p != '{') return -1;
      const char *pfim = js_fim(p);
      if (pfim <= p || pfim > pf - 1 || pfim[-1] != '}') return -1;
      char tipo[16];
      const char *ii, *ifim;
      MdbIds idsRecibo;
      MdbAlvo *conf;
      int episodio, season = -1, episode = -1, achou = -1, candidatos = 0;
      long epTmdb = 0, epTvdb = 0;
      double d;
      if (!textoEm(p, pfim, "type", tipo, sizeof tipo)) return -1;
      episodio = !strcmp(tipo, "episode");
      if (!episodio && strcmp(tipo, "movie")) return -1;
      // ids da obra: filme le o proprio "ids" (ou o play); episodio le "show".
      if (episodio) {
        if (!valorRaiz(p, pfim, "show", &ii, &ifim) || *ii != '{') return -1;
        if (!lerIds(ii, ifim, &idsRecibo)) return -1;
        d = js_num(p, pfim, "season", -1);
        if (!isfinite(d) || d < 0 || d > INT_MAX || floor(d) != d) return -1;
        season = (int)d;
        if (!valorRaiz(p, pfim, "number", &ii, &ifim) &&
            !valorRaiz(p, pfim, "episode", &ii, &ifim))
          return -1;
        d = strtod(ii, NULL);
        if (!isfinite(d) || d < 1 || d > INT_MAX || floor(d) != d) return -1;
        episode = (int)d;
        if (valorRaiz(p, pfim, "ids", &ii, &ifim) && *ii == '{') {
          epTmdb = idPositivo(ii, ifim, "tmdb");
          epTvdb = idPositivo(ii, ifim, "tvdb");
        }
      } else {
        if (valorRaiz(p, pfim, "ids", &ii, &ifim) && *ii == '{') {
          if (!lerIds(ii, ifim, &idsRecibo)) return -1;
        } else if (!lerIds(p, pfim, &idsRecibo)) {
          return -1;
        }
      }
      // 1) casamento exato por algum id comum, tipo e coordenadas.
      for (i = 0; i < nMud && achou < 0; i++)
        if (mudancas[i].episodio == episodio &&
            mudancas[i].season == season && mudancas[i].episode == episode &&
            mdbrecibo_casa(&mudancas[i].ids, &idsRecibo))
          achou = i;
      // 2) fallback pelo id do episodio, com ids da obra compativeis.
      if (achou < 0 && episodio && (epTmdb || epTvdb)) {
        for (i = 0; i < nMud; i++) {
          if (mudancas[i].episodio != episodio ||
              !mdbrecibo_compativel(&mudancas[i].ids, &idsRecibo))
            continue;
          if ((epTmdb && mudancas[i].epTmdb == epTmdb) ||
              (epTvdb && mudancas[i].epTvdb == epTvdb)) {
            achou = i; candidatos++;
          }
        }
        if (candidatos != 1) achou = -1;
      }
      // 3) disjunto: um unico candidato compativel casa; dois ou nenhum,
      //    a resposta e rejeitada por inteiro.
      if (achou < 0) {
        candidatos = 0;
        for (i = 0; i < nMud; i++) {
          if (mudancas[i].episodio == episodio &&
              mudancas[i].season == season && mudancas[i].episode == episode &&
              mdbrecibo_compativel(&mudancas[i].ids, &idsRecibo)) {
            achou = i; candidatos++;
          }
        }
        if (candidatos != 1) return -1;
      }
      {
        char quando[40];
        long long ms;
        if (!textoEm(p, pfim, "watched_at", quando, sizeof quando)) return -1;
        ms = js_ms_iso(quando);
        if (!ms) return -1;
        if (nConf >= maxOut) return -1;
        conf = &out[nConf++];
        *conf = mudancas[achou];
        mesclarIds(&mudancas[achou].ids, &idsRecibo, &conf->ids);
        if (!conf->epTmdb && epTmdb) conf->epTmdb = epTmdb;
        if (!conf->epTvdb && epTvdb) conf->epTvdb = epTvdb;
        conf->watchedAtMs = ms;
      }
      p = pfim;
      while (p < pf && isspace((unsigned char)*p)) p++;
      if (p == pf - 1 && *p == ']') break;
      if (p >= pf - 1 || *p != ',') return -1;
      p++;
      while (p < pf && isspace((unsigned char)*p)) p++;
      if (p >= pf - 1) return -1;
    }
    if (!nConf && *completo) {
      for (i = 0; i < nMud && i < maxOut; i++) out[nConf++] = mudancas[i];
    }
  }
  *nOut = nConf;
  *precisaSnapshot = !*completo || (!remove && nConf != nMud);
  return 0;
}

void mdbrecibo_registrar_irmaos(const MdbAlvo *conf, int n) {
  int i;
  if (!conf) return;
  for (i = 0; i < n; i++) {
    const MdbIds *ids = &conf[i].ids;
    if (!conf[i].episodio) continue;  // so series criam grupo (T135)
    {
      char copia[8][IDIRMAOS_ALIAS_MAX];
      int nc = 0;
      if (ids->imdb[0]) {
        snprintf(copia[nc++], IDIRMAOS_ALIAS_MAX, "%s", ids->imdb);
        snprintf(copia[nc++], IDIRMAOS_ALIAS_MAX, "imdb:%s", ids->imdb);
      }
      if (ids->tmdb) snprintf(copia[nc++], IDIRMAOS_ALIAS_MAX, "tmdb:%ld", ids->tmdb);
      if (ids->tvdb) snprintf(copia[nc++], IDIRMAOS_ALIAS_MAX, "tvdb:%ld", ids->tvdb);
      if (ids->trakt) snprintf(copia[nc++], IDIRMAOS_ALIAS_MAX, "trakt:%ld", ids->trakt);
      if (ids->mdblist[0] && strlen(ids->mdblist) + sizeof("mdblist:") <= IDIRMAOS_ALIAS_MAX) {
        memcpy(copia[nc], "mdblist:", sizeof("mdblist:") - 1);
        memcpy(copia[nc] + sizeof("mdblist:") - 1, ids->mdblist, strlen(ids->mdblist) + 1);
        nc++;
      }
      {
        const char *ptrs[8];
        int k;
        for (k = 0; k < nc; k++) ptrs[k] = copia[k];
        idirmaos_adicionar("mdblist", ptrs, nc);
      }
    }
  }
}
