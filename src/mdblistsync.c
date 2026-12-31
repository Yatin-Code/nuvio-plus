// Motor de sincronizacao do tracking MDBList. Ve mdblistsync.h.
// Espelha mdbListTracking.js (synchronize) e mdbListTrackingCodec.js
// (mdbTime, decodeMdbActivities, decodeMdbJournal, decodeMdbUserRatings,
// mdbTrackingPages) e mdbListTrackingProjection.js (normalizeMdbSnapshot).
#include "mdblistsync.h"
#include "js.h"
#include <ctype.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MDBSYNC_PAGINAS 1000
#define MDBSYNC_LIMITE "1000"
#define MDBSYNC_JORNAL "/sync/journal"

// ------------------------------------------------------------- leitura JSON

static const char *pularEspaco(const char *p, const char *fim) {
  while (p < fim && (unsigned char)*p <= ' ') p++;
  return p;
}

// Chave de profundidade 1 do primeiro '{' em [ini,fim). Igual ao valorRaiz
// do mdbrecibo/mdbtrack: os rows chegam como objetos e as chaves que
// interessam sao as de fora de qualquer { } interno — a leitura crua casaria
// com o "season" do show dentro do episodio.
static int chaveEm(const char *ini, const char *fim, const char *chave,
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
        const char *v = pularEspaco(q + 1, fim);
        if (v < fim && *v == ':') {
          v = pularEspaco(v + 1, fim);
          *vi = v;
          if (v >= fim) return 0;
          if (*v == '{' || *v == '[') {
            *vf = js_fim(v);
            if (!*vf || *vf <= v) return 0;
          } else if (*v == '"') {
            const char *r = v + 1;
            while (r < fim && *r && *r != '"') r += (*r == '\\' && r[1]) ? 2 : 1;
            if (r >= fim || *r != '"') return 0;
            *vf = r + 1;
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

static int temChave(const char *ini, const char *fim, const char *chave) {
  const char *vi, *vf;
  return chaveEm(ini, fim, chave, &vi, &vf);
}

// Texto de uma chave de profundidade 1, com aspas decodificadas.
static int textoEm(const char *ini, const char *fim, const char *chave,
                   char *dst, size_t tam) {
  const char *vi, *vf;
  if (!chaveEm(ini, fim, chave, &vi, &vf) || *vi != '"') return 0;
  return js_cadeia(vi, dst, tam);
}

// idPositivo do web: numero ou texto, inteiro >= 1, sem zeros a esquerda
// (a regex ^[1-9]\d*$); 0 quando ausente ou invalido.
static long idPositivo(const char *ini, const char *fim, const char *chave) {
  char valor[32];
  const char *vi, *vf, *s, *end;
  unsigned long long v = 0;
  const unsigned long long limite = LONG_MAX < 9007199254740991LL
                                      ? (unsigned long long)LONG_MAX
                                      : 9007199254740991ULL;
  if (!chaveEm(ini, fim, chave, &vi, &vf) ||
      (vf - vi == 4 && !strncmp(vi, "null", 4))) {
    char nome[24];                            // ids.tmdb ?? ids.tmdbid do web
    snprintf(nome, sizeof nome, "%sid", chave);
    if (!chaveEm(ini, fim, nome, &vi, &vf)) return 0;
  }
  if (*vi == '"') {
    if (!js_cadeia(vi, valor, sizeof valor)) return 0;
    s = valor;
    end = valor + strlen(valor);
  } else {
    char *depois;
    double numero;
    size_t n = (size_t)(vf - vi);
    if (!n || n >= sizeof valor || (*vi != '-' && !isdigit((unsigned char)*vi))) return 0;
    memcpy(valor, vi, n);
    valor[n] = 0;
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

static int inteiroEm(const char *ini, const char *fim, const char *chave, int *out) {
  char valor[32];
  const char *vi, *vf;
  char *depois;
  double num;
  size_t n;
  if (!chaveEm(ini, fim, chave, &vi, &vf)) return 0;
  if (*vi == '"' || *vi == '{' || *vi == '[' ||
      (vf - vi == 4 && !strncmp(vi, "null", 4))) return 0;
  n = (size_t)(vf - vi);
  if (!n || n >= sizeof valor) return 0;
  memcpy(valor, vi, n);
  valor[n] = 0;
  num = strtod(valor, &depois);
  while (isspace((unsigned char)*depois)) depois++;
  if (*depois || !isfinite(num) || floor(num) != num ||
      num < (double)INT_MIN || num > (double)INT_MAX) return 0;
  *out = (int)num;
  return 1;
}

static int imdbValido(const char *s) {
  size_t i;
  if (!s || s[0] != 't' || s[1] != 't' || !isdigit((unsigned char)s[2])) return 0;
  for (i = 2; s[i]; i++)
    if (!isdigit((unsigned char)s[i])) return 0;
  return 1;
}

// mdbIds: imdb so entra se for tt\d+; numericos via idPositivo; mdblist e
// texto nao-vazio. Igual ao lerIds do mdbrecibo.
static int lerIds(const char *ini, const char *fim, MdbIds *out) {
  char bruto[24], mdb[48];
  memset(out, 0, sizeof *out);
  if (textoEm(ini, fim, "imdb", bruto, sizeof bruto)) {
    if (imdbValido(bruto)) snprintf(out->imdb, sizeof out->imdb, "%s", bruto);
  } else if (textoEm(ini, fim, "imdbid", bruto, sizeof bruto) && imdbValido(bruto)) {
    snprintf(out->imdb, sizeof out->imdb, "%s", bruto);
  }
  out->tmdb = idPositivo(ini, fim, "tmdb");
  out->tvdb = idPositivo(ini, fim, "tvdb");
  out->trakt = idPositivo(ini, fim, "trakt");
  if (textoEm(ini, fim, "mdblist", mdb, sizeof mdb))
    snprintf(out->mdblist, sizeof out->mdblist, "%s", mdb);
  else {
    const char *vi, *vf;
    if (chaveEm(ini, fim, "mdblist", &vi, &vf) && *vi != '"') {
      char num[32];
      size_t n = (size_t)(vf - vi);
      if (n && n < sizeof num && *vi != '{' && *vi != '[') {
        memcpy(num, vi, n); num[n] = 0;
        long v = strtol(num, NULL, 10);
        if (v > 0) snprintf(out->mdblist, sizeof out->mdblist, "%ld", v);
      }
    }
  }
  return out->imdb[0] || out->tmdb || out->tvdb || out->trakt || out->mdblist[0];
}

// coordinates do web para o diario: season/episode sao OBRIGATORIOS nos
// tipos que os usam (safe integer, >= 0 e >= 1); falta ou negativo e
// resposta invalida. 1 ok, 0 invalido.
static int coordenadasDiario(MdbTrackTipo tipo, const char *row, const char *fim,
                             int *season, int *episode) {
  *season = *episode = -1;
  if (tipo == MDBT_SEASON || tipo == MDBT_EPISODE) {
    int s;
    if (!inteiroEm(row, fim, "season", &s) || s < 0) return 0;
    *season = s;
    if (tipo == MDBT_EPISODE) {
      int e;
      if (!inteiroEm(row, fim, "episode", &e) || e < 1) return 0;
      *episode = e;
    }
  }
  return 1;
}

static MdbTrackTipo tipoDe(const char *s) {
  if (!strcmp(s, "movie")) return MDBT_MOVIE;
  if (!strcmp(s, "show")) return MDBT_SHOW;
  if (!strcmp(s, "season")) return MDBT_SEASON;
  return MDBT_EPISODE;
}

// --------------------------------------------------------------- atividades

static void aparar(char *s) {
  char *fim = s + strlen(s);
  while (fim > s && isspace((unsigned char)fim[-1])) *--fim = 0;
  while (*s && isspace((unsigned char)*s)) memmove(s, s + 1, strlen(s));
}

int mdblistsync_decodificar_atividades(const char *json, MdbSyncAtividades *out) {
  const char *fim, *p;
  int temBase = 0;
  memset(out, 0, sizeof *out);
  if (!json) return -1;
  fim = json + strlen(json);
  p = pularEspaco(json, fim);
  if (p >= fim || *p != '{') return -1;
  p++;                                         // entra no objeto raiz
  // Percorre as chaves de profundidade 1: presenca de uma das tres obriga
  // a existencia do campo, mesmo nulo (key in p do web).
  while (p < fim && *p != '}') {
    char nome[36], bruto[64];
    const char *vi, *vf;
    int eAt, eServer;
    if (*p != '"') {                           // virgula, chave estranha...
      if (*p == '{' || *p == '[') { p = js_fim(p); if (!p) return -1; }
      p++;
      continue;
    }
    {
      const char *k = p + 1, *q = k;
      while (q < fim && *q && *q != '"') q += (*q == '\\' && q[1]) ? 2 : 1;
      if (q >= fim || !*q) return -1;
      if (q - k >= (ptrdiff_t)sizeof nome) return -1;
      memcpy(nome, k, (size_t)(q - k));
      nome[q - k] = 0;
      p = q + 1;
    }
    while (p < fim && (unsigned char)*p <= ' ') p++;
    if (p >= fim || *p != ':') return -1;
    p++;
    while (p < fim && (unsigned char)*p <= ' ') p++;
    vi = p;
    if (*p == '{' || *p == '[') {
      vf = js_fim(p);
      if (!vf) return -1;
    } else if (*p == '"') {
      const char *r = p + 1;
      while (r < fim && *r && *r != '"') r += (*r == '\\' && r[1]) ? 2 : 1;
      if (r >= fim || *r != '"') return -1;
      vf = r + 1;
    } else {
      const char *r = p;
      while (r < fim && *r != ',' && *r != '}') r++;
      vf = r;
    }
    eAt = strlen(nome) > 3 && !strcmp(nome + strlen(nome) - 3, "_at");
    eServer = !strcmp(nome, "server_time");
    if (eAt || eServer) {
      bruto[0] = 0;
      if (vi < vf && *vi == '"') {
        if (!js_cadeia(vi, bruto, sizeof bruto)) return -1;
        aparar(bruto);
      } else if (!(vf - vi == 4 && !strncmp(vi, "null", 4))) {
        return -1;                             // *_at que nao e string nem null
      }
      if (eServer) {
        if (!bruto[0]) return -1;              // server_time obrigatorio
        out->serverTimeMs = mdbrecibo_tempo(bruto);
        if (!out->serverTimeMs) return -1;
      } else if (bruto[0] && !mdbrecibo_tempo(bruto)) {
        return -1;                             // *_at com texto invalido
      }
      if (out->nPares < 12) {
        snprintf(out->pares[out->nPares].chave, sizeof out->pares[0].chave, "%s", nome);
        snprintf(out->pares[out->nPares].valor, sizeof out->pares[0].valor, "%s", bruto);
        out->nPares++;
      }
    }
    if (!strcmp(nome, "watched_at") || !strcmp(nome, "episode_watched_at") ||
        !strcmp(nome, "journal_at")) temBase = 1;
    p = vf;
    while (p < fim && *p != ',' && *p != '}') p++;
    if (p < fim && *p == ',') p++;
  }
  if (!temBase || !out->serverTimeMs) return -1;
  return 0;
}

const char *mdblistsync_atividade(const MdbSyncAtividades *a, const char *chave) {
  int i;
  if (!a) return NULL;
  for (i = 0; i < a->nPares; i++)
    if (!strcmp(a->pares[i].chave, chave)) return a->pares[i].valor;
  return NULL;
}

// Valor para a comparacao do changed: NULL = ausente, "" = null, texto.
static const char *valorDe(const MdbSyncAtividades *a, const char *chave) {
  return mdblistsync_atividade(a, chave);
}

int mdblistsync_mudou(const MdbSyncAtividades *anterior, const MdbSyncAtividades *nova,
                      MdbSyncMudanca qual) {
  int i, j;
  static const char *const chaves[] = {
    "watched_at", "episode_watched_at", "journal_at", "paused_at",
    "rated_at", "dropped_at", "season_dropped_at"
  };
  for (i = 0; i < (int)(sizeof chaves / sizeof chaves[0]); i++) {
    const char *k = chaves[i];
    int casa;
    switch (qual) {
      case MDBSYNC_MUD_ASSISTIDOS: casa = strstr(k, "watched") || !strcmp(k, "journal_at"); break;
      case MDBSYNC_MUD_PAUSADO:    casa = strstr(k, "paused") != NULL; break;
      case MDBSYNC_MUD_NOTAS:      casa = !strcmp(k, "rated_at") || !strcmp(k, "journal_at"); break;
      default:                     casa = strstr(k, "dropped") != NULL; break;
    }
    if (!casa) continue;
    {
      const char *va = valorDe(anterior, k), *vn = valorDe(nova, k);
      if (va == NULL && vn == NULL) continue;
      if (va == NULL || vn == NULL) return 1;         // ausente vs presente
      if (strcmp(va, vn)) return 1;
      (void)j;
    }
  }
  return 0;
}

// ------------------------------------------------------------------ diario

int mdblistsync_decodificar_diario(const char *json, MdbSyncVec *out) {
  const char *fim, *p, *arr;
  char bruto[32];
  if (!json || !out) return -1;
  fim = json + strlen(json);
  // requires_full_sync === true -> null do web.
  if (temChave(json, fim, "requires_full_sync")) {
    const char *vi, *vf;
    chaveEm(json, fim, "requires_full_sync", &vi, &vf);
    if (vf - vi == 4 && !strncmp(vi, "true", 4)) return 1;
  }
  if (!temChave(json, fim, "journal")) return -1;   // journal ausente: invalido
  arr = js_array_raiz_em(json, fim, "journal");
  if (!arr) return 0;                      // journal vazio: valido, zero linhas
  for (p = arr; p && p < fim && *p != ']'; ) {
    const char *rf = js_fim(p);
    char categoria[24], tipo[24], status[24], valorAt[48], actionAt[48];
    MdbSyncDiario linha;
    if (!rf) return -1;
    memset(&linha, 0, sizeof linha);
    if (js_texto_raiz_em(p, rf, "category", categoria, sizeof categoria)) {
      aparar(categoria);
      if (!strcmp(categoria, "rated")) goto proxima;   // rated: pulada no web
    }
    if (!js_texto_raiz_em(p, rf, "category", categoria, sizeof categoria)) return -1;
    aparar(categoria);
    if (strcmp(categoria, "watched")) return -1;
    if (!js_texto_raiz_em(p, rf, "item_type", tipo, sizeof tipo)) return -1;
    aparar(tipo);
    for (char *t = tipo; *t; t++) *t = (char)tolower((unsigned char)*t);
    if (strcmp(tipo, "movie") && strcmp(tipo, "show") &&
        strcmp(tipo, "season") && strcmp(tipo, "episode")) return -1;
    linha.tipo = tipoDe(tipo);
    if (!js_texto_raiz_em(p, rf, "status", status, sizeof status)) return -1;
    aparar(status);
    if (strcmp(status, "added") && strcmp(status, "removed")) return -1;
    linha.removido = !strcmp(status, "removed");
    {
      const char *vi2, *vf2;
      char idsBruto[400];
      if (!chaveEm(p, rf, "ids", &vi2, &vf2) || *vi2 != '{') return -1;
      if (vf2 - vi2 >= (ptrdiff_t)sizeof idsBruto) return -1;
      memcpy(idsBruto, vi2, (size_t)(vf2 - vi2));
      idsBruto[vf2 - vi2] = 0;
      if (!lerIds(idsBruto, NULL, &linha.ids)) return -1;
    }
    if (!coordenadasDiario(linha.tipo, p, rf, &linha.season, &linha.episode)) return -1;
    linha.epTmdb = idPositivo(p, rf, "episode_tmdb_id");
    linha.epTvdb = idPositivo(p, rf, "episode_tvdb_id");
    if (!js_texto_raiz_em(p, rf, "action_at", actionAt, sizeof actionAt)) return -1;
    aparar(actionAt);
    linha.actionAtMs = mdbrecibo_tempo(actionAt);
    if (!linha.actionAtMs) return -1;
    if (js_texto_raiz_em(p, rf, "value_at", valorAt, sizeof valorAt)) {
      aparar(valorAt);
      linha.updatedAtMs = valorAt[0] ? mdbrecibo_tempo(valorAt) : 0;
      if (!linha.updatedAtMs) return -1;
    } else if (!linha.removido) return -1;   // value_at exige quando added
    if (!linha.updatedAtMs) linha.updatedAtMs = linha.actionAtMs;
    if (!mdblistsync_vec_empurra(out, &linha)) return -1;
proxima:
    p = js_prox(rf);
  }
  (void)bruto;
  return 0;
}

// -------------------------------------------------------------------- notas

// ratingRecord do web: qualquer falha PULA a linha (runCatching), nao mata
// a resposta.
static int notaDoRow(MdbTrackTipo tipo, const char *row, const char *rf, MdbSyncNota *out) {
  const char *alvoIni, *alvoFim, *paiIni, *paiFim, *vi, *vf;
  char alvoBruto[600], paiBruto[600], cru[48], ratedAt[48];
  double numero;
  char *depois;
  int season = -1, episode = -1;
  memset(out, 0, sizeof *out);
  alvoIni = row; alvoFim = rf;
  // target = row[type] quando e objeto (movie/show/season/episode), senao o
  // proprio row.
  {
    const char *nome = tipo == MDBT_MOVIE ? "movie" :
                       tipo == MDBT_SHOW ? "show" :
                       tipo == MDBT_SEASON ? "season" : "episode";
    if (chaveEm(row, rf, nome, &vi, &vf) && *vi == '{' &&
        vf - vi < (ptrdiff_t)sizeof alvoBruto) {
      memcpy(alvoBruto, vi, (size_t)(vf - vi));
      alvoBruto[vf - vi] = 0;
      alvoIni = alvoBruto; alvoFim = NULL;
    }
  }
  if (tipo == MDBT_SEASON || tipo == MDBT_EPISODE) {
    // pai = row.show ?? target.show.
    if (!(chaveEm(row, rf, "show", &vi, &vf) && *vi == '{' &&
          vf - vi < (ptrdiff_t)sizeof paiBruto)) {
      if (!(chaveEm(alvoIni, alvoFim, "show", &vi, &vf) && *vi == '{' &&
            vf - vi < (ptrdiff_t)sizeof paiBruto)) return 0;      // sem pai: pula
      memcpy(paiBruto, vi, (size_t)(vf - vi));
      paiBruto[vf - vi] = 0;
    } else {
      memcpy(paiBruto, vi, (size_t)(vf - vi));
      paiBruto[vf - vi] = 0;
    }
    paiIni = paiBruto; paiFim = NULL;
  } else {
    paiIni = alvoIni; paiFim = alvoFim;
  }
  // rating = Number(row.rating_precise ?? row.rating); finito, 0 < x <= 10.
  {
    const char *vri, *vrf;
    if (chaveEm(row, rf, "rating_precise", &vri, &vrf) &&
        !(vrf - vri == 4 && !strncmp(vri, "null", 4))) {
      size_t n = (size_t)(vrf - vri);
      if (n >= sizeof cru) return 0;
      memcpy(cru, vri, n); cru[n] = 0;
      if (cru[0] == '"') {
        char decod[48];
        if (!js_cadeia(vri, decod, sizeof decod)) return 0;
        snprintf(cru, sizeof cru, "%s", decod);
      }
      if (!cru[0]) return 0;                     // "" -> NaN -> pula
    } else if (chaveEm(row, rf, "rating", &vri, &vrf) &&
               !(vrf - vri == 4 && !strncmp(vri, "null", 4))) {
      size_t n = (size_t)(vrf - vri);
      if (n >= sizeof cru) return 0;
      memcpy(cru, vri, n); cru[n] = 0;
      if (cru[0] == '"') {
        char decod[48];
        if (!js_cadeia(vri, decod, sizeof decod)) return 0;
        snprintf(cru, sizeof cru, "%s", decod);
      }
      if (!cru[0]) return 0;
    } else return 0;
    numero = strtod(cru, &depois);
    while (isspace((unsigned char)*depois)) depois++;
    if (*depois || !isfinite(numero) || numero <= 0 || numero > 10) return 0;
  }
  if (tipo == MDBT_SEASON || tipo == MDBT_EPISODE) {
    int v;
    if (inteiroEm(alvoIni, alvoFim, tipo == MDBT_SEASON ? "number" : "season", &v) && v >= 0)
      season = v;
    else if (tipo == MDBT_SEASON &&
             inteiroEm(alvoIni, alvoFim, "season", &v) && v >= 0) season = v;
    else return 0;
    if (tipo == MDBT_EPISODE) {
      if (inteiroEm(alvoIni, alvoFim, "number", &v) && v >= 1) episode = v;
      else if (inteiroEm(alvoIni, alvoFim, "episode", &v) && v >= 1) episode = v;
      else return 0;
    }
  }
  if (!js_texto_raiz_em(row, rf, "rated_at", ratedAt, sizeof ratedAt)) return 0;
  aparar(ratedAt);
  if (!ratedAt[0] || !mdbrecibo_tempo(ratedAt)) return 0;
  // mdbMedia(parent) -> mdbIds(parent.ids ?? parent): o pai normalmente
  // traz "ids" aninhado; sem wrapper, o proprio pai e o objeto de ids.
  if (chaveEm(paiIni, paiFim, "ids", &vi, &vf) && *vi == '{') {
    char idsBruto[600];
    if (vf - vi >= (ptrdiff_t)sizeof idsBruto) return 0;
    memcpy(idsBruto, vi, (size_t)(vf - vi));
    idsBruto[vf - vi] = 0;
    if (!lerIds(idsBruto, NULL, &out->ids)) return 0;
  } else if (!lerIds(paiIni, paiFim, &out->ids)) return 0;
  if (tipo == MDBT_EPISODE) {
    const char *vi2, *vf2;
    char idsBruto[400];
    if (chaveEm(alvoIni, alvoFim, "ids", &vi2, &vf2) && *vi2 == '{' &&
        vf2 - vi2 < (ptrdiff_t)sizeof idsBruto) {
      memcpy(idsBruto, vi2, (size_t)(vf2 - vi2));
      idsBruto[vf2 - vi2] = 0;
      out->epTmdb = idPositivo(idsBruto, NULL, "tmdb");
      if (!out->epTmdb) out->epTmdb = idPositivo(idsBruto, NULL, "tmdbid");
      out->epTvdb = idPositivo(idsBruto, NULL, "tvdb");
      if (!out->epTvdb) out->epTvdb = idPositivo(idsBruto, NULL, "tvdbid");
    }
  }
  out->tipo = tipo;
  out->season = season;
  out->episode = episode;
  out->nota = numero;
  snprintf(out->ratedAt, sizeof out->ratedAt, "%s", ratedAt);
  return 1;
}

int mdblistsync_decodificar_notas(const char *json, MdbSyncVec *out) {
  static const char *const tipos[] = { "movies", "shows", "seasons", "episodes" };
  static const MdbTrackTipo tipoDeIdx[] = { MDBT_MOVIE, MDBT_SHOW, MDBT_SEASON, MDBT_EPISODE };
  const char *fim;
  int i, temAlguma = 0;
  if (!json || !out) return -1;
  fim = json + strlen(json);
  for (i = 0; i < 4; i++)
    if (temChave(json, fim, tipos[i])) { temAlguma = 1; break; }
  if (!temAlguma) return -1;
  for (i = 0; i < 4; i++) {
    const char *arr = js_array_raiz_em(json, fim, tipos[i]), *p;
    if (!arr) continue;                        // ausente = [] no web
    for (p = arr; p && p < fim && *p != ']'; ) {
      const char *rf = js_fim(p);
      MdbSyncNota nota;
      if (!rf) return -1;
      if (notaDoRow(tipoDeIdx[i], p, rf, &nota) && !mdblistsync_vec_empurra(out, &nota))
        return -1;
      p = js_prox(rf);
    }
  }
  return 0;
}

// --------------------------------------------------------------- paginacao

int mdblistsync_vec_empurra(MdbSyncVec *v, const void *linha) {
  char *novo;
  int cap;
  if (!v || !linha || !v->elem) return 0;
  if (v->n >= v->cap) {
    cap = v->cap ? v->cap * 2 : 16;
    novo = realloc(v->dados, (size_t)cap * v->elem);
    if (!novo) return 0;
    v->dados = novo;
    v->cap = cap;
  }
  memcpy((char *)v->dados + (size_t)v->n * v->elem, linha, v->elem);
  v->n++;
  return 1;
}

void mdblistsync_vec_soltar(MdbSyncVec *v) {
  if (!v) return;
  free(v->dados);
  v->dados = NULL;
  v->n = v->cap = 0;
}

// ------------------------------------------------------------------ retrato

void mdblistsync_retrato_limpar(MdbSyncRetrato *r) {
  if (!r) return;
  free(r->assistidos); free(r->playback); free(r->drops); free(r->notas);
  memset(r, 0, sizeof *r);
  r->watermarkMs = -1;
}

// ---------------------------------------------------------------- normalizar

// mdbAliases: imdb gera duas formas ("tt..." e "imdb:tt..."), os demais
// "fonte:valor". Ordem fixa no C (o web segue a ordem do JSON) — mdbContentId
// pega a primeira, e imdb sempre primeiro mantem o mesmo primeiro alias.
static int aliasesDe(const MdbIds *ids, char out[7][96]) {
  int n = 0;
  if (ids->imdb[0]) {
    snprintf(out[n++], 96, "%s", ids->imdb);
    snprintf(out[n++], 96, "imdb:%s", ids->imdb);
  }
  if (ids->tmdb) snprintf(out[n++], 96, "tmdb:%ld", ids->tmdb);
  if (ids->tvdb) snprintf(out[n++], 96, "tvdb:%ld", ids->tvdb);
  if (ids->trakt) snprintf(out[n++], 96, "trakt:%ld", ids->trakt);
  if (ids->mdblist[0]) snprintf(out[n++], 96, "mdblist:%s", ids->mdblist);
  return n;
}

// mdbContentId: imdb || primeiro alias. Chave canonica tipo:conteudo:temp:ep.
static void chaveDe(MdbTrackTipo tipo, const MdbIds *ids, int season, int episode,
                    char *dst, size_t tam) {
  char als[7][96];
  const char *conteudo;
  int n = aliasesDe(ids, als);
  if (ids->imdb[0]) conteudo = ids->imdb;
  else conteudo = n ? als[0] : "";
  snprintf(dst, tam, "%d:%s:%d:%d", (int)tipo, conteudo, season, episode);
}

static void mesclarIdsEm(MdbIds *dst, const MdbIds *src) {
  if (src->imdb[0]) snprintf(dst->imdb, sizeof dst->imdb, "%s", src->imdb);
  if (src->tmdb) dst->tmdb = src->tmdb;
  if (src->tvdb) dst->tvdb = src->tvdb;
  if (src->trakt) dst->trakt = src->trakt;
  if (src->mdblist[0]) snprintf(dst->mdblist, sizeof dst->mdblist, "%s", src->mdblist);
}

// Union-find simples sobre as linhas (cada linha e o no dele).
typedef struct {
  int *pai;
  int n;
} MdbSyncUniao;

static int uniaoAchar(const MdbSyncUniao *u, int i) {
  while (u->pai[i] != i) {
    u->pai[i] = u->pai[u->pai[i]];
    i = u->pai[i];
  }
  return i;
}

static void uniaoJuntar(MdbSyncUniao *u, int a, int b) {
  a = uniaoAchar(u, a);
  b = uniaoAchar(u, b);
  if (a != b) u->pai[b] = a;
}

static MdbTrackLinha *copiaLinhas(const MdbTrackLinha *v, int n) {
  MdbTrackLinha *c = malloc((size_t)(n ? n : 1) * sizeof *c);
  if (c && n) memcpy(c, v, (size_t)n * sizeof *c);
  return c;
}

int mdblistsync_normalizar(MdbTrackLinha *assistidos, int nA,
                           MdbTrackLinha *playback, int nP,
                           MdbTrackLinha **outA, int *nOutA,
                           MdbTrackLinha **outP, int *nOutP) {
  int total = nA + nP, i, j, f;
  MdbSyncUniao u;
  MdbTrackLinha *todas;
  *outA = *outP = NULL;
  *nOutA = *nOutP = 0;
  if (total <= 0) {
    *outA = copiaLinhas(assistidos, nA);
    *outP = copiaLinhas(playback, nP);
    if ((!*outA && nA) || (!*outP && nP)) { free(*outA); free(*outP); return -1; }
    *nOutA = nA; *nOutP = nP;
    return 0;
  }
  todas = malloc((size_t)(total ? total : 1) * sizeof *todas);
  if (!todas) return -1;
  if (nA) memcpy(todas, assistidos, (size_t)nA * sizeof *todas);
  if (nP) memcpy(todas + nA, playback, (size_t)nP * sizeof *todas);
  u.pai = malloc((size_t)total * sizeof *u.pai);
  if (!u.pai) { free(todas); return -1; }
  u.n = total;
  for (i = 0; i < total; i++) u.pai[i] = i;
  // Agrupa por qualquer alias compartilhado: o mapa do web (primeiro grupo
  // que casou) vira uniao direta entre linhas.
  {
    char (*mapa)[128] = malloc((size_t)total * 7 * sizeof *mapa);
    int *linhaDe = malloc((size_t)total * 7 * sizeof *linhaDe);
    int nMapa = 0;
    if (!mapa || !linhaDe) {
      free(mapa); free(linhaDe); free(u.pai); free(todas); return -1;
    }
    for (i = 0; i < total; i++) {
      char als[7][96];
      int nAls = aliasesDe(&todas[i].ids, als), a;
      int eShow = todas[i].tipo != MDBT_MOVIE;
      for (a = 0; a < nAls; a++) {
        // "tipo:alias" sem %s: o gcc nao consegue amarrar a linha de als[7][96].
        int usados = snprintf(mapa[nMapa], sizeof mapa[0], "%d:", eShow);
        strncat(mapa[nMapa] + usados, als[a], sizeof mapa[0] - (size_t)usados - 1);
        for (j = 0; j < nMapa; j++)
          if (!strcmp(mapa[j], mapa[nMapa])) { uniaoJuntar(&u, linhaDe[j], i); break; }
        if (j == nMapa) {
          linhaDe[nMapa] = i;
          nMapa++;
        }
      }
    }
    free(mapa); free(linhaDe);
  }
  // ids/titulo do grupo: percorre na ordem, ultimo valor presente ganha.
  {
    MdbIds *idsGrupo = malloc((size_t)total * sizeof *idsGrupo);
    char (*titulos)[128] = calloc((size_t)total, sizeof *titulos);
    if (!idsGrupo || !titulos) {
      free(idsGrupo); free(titulos); free(u.pai); free(todas); return -1;
    }
    for (i = 0; i < total; i++) idsGrupo[i] = todas[i].ids;
    for (i = 0; i < total; i++) {
      int g = uniaoAchar(&u, i);
      mesclarIdsEm(&idsGrupo[g], &todas[i].ids);
      if (todas[i].title[0]) memcpy(titulos[g], todas[i].title, 128);
    }
    for (i = 0; i < total; i++) {
      int g = uniaoAchar(&u, i);
      todas[i].ids = idsGrupo[g];
      if (titulos[g][0]) memcpy(todas[i].title, titulos[g], 128);
    }
    free(idsGrupo); free(titulos);
  }
  // Dedup por faixa (assistidos, playback): chave canonica; fica a linha de
  // updatedAt mais novo (empate: a de tras), na ORDEM da primeira ocorrencia.
  for (f = 0; f < 2; f++) {
    int ini = f ? nA : 0, fimF = f ? total : nA, nUnicas = 0;
    char (*chaves)[200] = malloc((size_t)(fimF - ini ? fimF - ini : 1) * sizeof *chaves);
    int *escolhida = malloc((size_t)(fimF - ini ? fimF - ini : 1) * sizeof *escolhida);
    MdbTrackLinha *saida;
    if (!chaves || !escolhida) {
      free(chaves); free(escolhida); free(u.pai); free(todas); return -1;
    }
    for (i = ini; i < fimF; i++) {
      char chave[200];
      MdbTrackLinha *linha = &todas[i];
      chaveDe(linha->tipo, &linha->ids, linha->season, linha->episode, chave, sizeof chave);
      for (j = 0; j < nUnicas; j++)
        if (!strcmp(chaves[j], chave)) {
          if (linha->updatedAtMs >= todas[escolhida[j]].updatedAtMs) escolhida[j] = i;
          break;
        }
      if (j == nUnicas) {
        snprintf(chaves[nUnicas], sizeof chaves[0], "%s", chave);
        escolhida[nUnicas] = i;
        nUnicas++;
      }
    }
    saida = malloc((size_t)(nUnicas ? nUnicas : 1) * sizeof *saida);
    if (!saida) {
      free(chaves); free(escolhida); free(u.pai); free(todas); return -1;
    }
    for (i = 0; i < nUnicas; i++) saida[i] = todas[escolhida[i]];
    free(chaves); free(escolhida);
    if (f) { *outP = saida; *nOutP = nUnicas; }
    else { *outA = saida; *nOutA = nUnicas; }
  }
  free(u.pai);
  free(todas);
  return 0;
}

static void escaparQuery(const char *v, char *dst, size_t tam) {
  static const char *seguro = "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
                              "abcdefghijklmnopqrstuvwxyz0123456789-._~";
  size_t usados = 0;
  for (; *v && usados + 4 < tam; v++) {
    if (strchr(seguro, *v)) dst[usados++] = *v;
    else { snprintf(dst + usados, tam - usados, "%%%02X", (unsigned char)*v); usados += 3; }
  }
  dst[usados] = 0;
}

// Query canonica: extras (menos "since" quando cursor), limit e o proximo
// parametro. A ordem fixa permite o dedupe do web (JSON.stringify do objeto
// de query), que quebra o loop infinito de paginacao.
static void montarQuery(const char *const extras[][2], int nExtras, int comSince,
                        const char *proxCursor, const char *proxOffset,
                        char *query, size_t tam) {
  size_t usados = 0;
  int i;
  char esc[300];
  query[0] = 0;
  for (i = 0; i < nExtras && usados + 4 < tam; i++) {
    if (!comSince && !strcmp(extras[i][0], "since")) continue;
    usados += snprintf(query + usados, tam - usados, "%s%s=", i ? "&" : "", extras[i][0]);
    escaparQuery(extras[i][1], esc, sizeof esc);
    usados += snprintf(query + usados, tam - usados, "%s", esc);
  }
  usados += snprintf(query + usados, tam - usados, "%slimit=" MDBSYNC_LIMITE, usados ? "&" : "");
  if (proxCursor && *proxCursor) {
    escaparQuery(proxCursor, esc, sizeof esc);
    snprintf(query + usados, tam - usados, "&cursor=%s", esc);
  } else if (proxOffset && *proxOffset) {
    escaparQuery(proxOffset, esc, sizeof esc);
    snprintf(query + usados, tam - usados, "&offset=%s", esc);
  }
}

int mdblistsync_paginar(const MdbSyncTransporte *t, const char *caminho,
                        const char *const extras[][2], int nExtras,
                        MdbSyncPaginaFn decodificar,
                        MdbSyncVec *out, int *nulo) {
  char query[512], cursorCab[128];
  unsigned long long visitadas[MDBSYNC_PAGINAS];
  int nVisitadas = 0, comSince = 1, pagina;
  char proxCursor[128] = "", proxOffset[32] = "";
  if (!t || !t->pedir || !caminho || !decodificar || !out || !nulo) return -1;
  *nulo = 0;
  for (pagina = 0; pagina < MDBSYNC_PAGINAS; pagina++) {
    unsigned long long h = 1469598103934665603ULL;
    char corpo[2048];
    char *resposta;
    int status = 0, rc;
    size_t i;
    montarQuery(extras, nExtras, comSince, proxCursor, proxOffset, query, sizeof query);
    for (i = 0; query[i]; i++) { h ^= (unsigned char)query[i]; h *= 1099511628211ULL; }
    for (i = 0; i < (size_t)nVisitadas; i++)
      if (visitadas[i] == h) return -1;          // query repetida: invalido
    if (nVisitadas < MDBSYNC_PAGINAS) visitadas[nVisitadas++] = h;
    cursorCab[0] = 0;
    snprintf(corpo, sizeof corpo, "%s?%s", caminho, query);
    resposta = t->pedir(t->ctx, caminho, query, cursorCab, (int)sizeof cursorCab, &status);
    if (!resposta) {
      if (!strcmp(caminho, MDBSYNC_JORNAL) && status == 409) { *nulo = 1; return 1; }
      return -2;
    }
    rc = decodificar(resposta, out);
    if (rc == 1) { free(resposta); *nulo = 1; return 1; }
    if (rc < 0) { free(resposta); return -1; }
    // Proxima pagina: pagination do payload ou o proprio payload.
    {
      const char *pagIni, *pagFim, *vi, *vf;
      char bruto[128];
      int temOffset = 0, temCursor = 0, fimDeTudo = 0, invalido = 0;
      pagIni = NULL;
      if (temChave(resposta, resposta + strlen(resposta), "pagination")) {
        // O payload de linhas pode trazer "pagination" junto; js_bruto pega o
        // valor cru. Reaproveita chaveEm no proprio documento.
        chaveEm(resposta, resposta + strlen(resposta), "pagination", &vi, &vf);
        if (*vi == '{') { pagIni = vi; pagFim = vf; }
      }
      if (!pagIni) { pagIni = pularEspaco(resposta, resposta + strlen(resposta));
                     pagFim = resposta + strlen(resposta); }
      // next_cursor do payload, senao o header.
      if (textoEm(pagIni, pagFim, "next_cursor", bruto, sizeof bruto) && bruto[0]) {
        snprintf(proxCursor, sizeof proxCursor, "%s", bruto);
        temCursor = 1;
      } else if (cursorCab[0]) {
        char limpo[128];
        snprintf(limpo, sizeof limpo, "%s", cursorCab);
        aparar(limpo);
        if (limpo[0]) { snprintf(proxCursor, sizeof proxCursor, "%s", limpo); temCursor = 1; }
      }
      // Journal nao pode paginar por offset (invalido no web).
      if (!temCursor) {
        double off, lim, tot;
        int temTotal;
        char tmp[32];
        off = js_num(pagIni, pagFim, "offset", -1e308);
        lim = js_num(pagIni, pagFim, "limit", -1e308);
        temTotal = temChave(pagIni, pagFim, "total");
        tot = temTotal ? js_num(pagIni, pagFim, "total", -1e308) : -1e308;
        {
          const char *vi2, *vf2;
          int temHasMore = chaveEm(pagIni, pagFim, "has_more", &vi2, &vf2);
          int temOff = chaveEm(pagIni, pagFim, "offset", &vi2, &vf2) &&
                       !(vf2 - vi2 == 4 && !strncmp(vi2, "null", 4));
          int temLim = chaveEm(pagIni, pagFim, "limit", &vi2, &vf2) &&
                       !(vf2 - vi2 == 4 && !strncmp(vi2, "null", 4));
          int mais;
          if (temHasMore) {
            // has_more presente manda: true/false.
            mais = vf2 - vi2 == 4 && !strncmp(vi2, "true", 4);
          } else {
            mais = temOff && temLim && temTotal && off + lim < tot;
          }
          if (mais) {
            if (off < 0 || lim < 1 || off + lim > 2147483647.0 || floor(off) != off ||
                floor(lim) != lim) invalido = 1;
            else {
              snprintf(tmp, sizeof tmp, "%.0f", off + lim);
              snprintf(proxOffset, sizeof proxOffset, "%s", tmp);
              temOffset = 1;
            }
          }
        }
      }
      free(resposta);
      resposta = NULL;
      if (invalido) return -1;
      if (!temCursor && !temOffset) { *nulo = 0; return 0; }   // ultima pagina
      if (!strcmp(caminho, MDBSYNC_JORNAL) && temOffset) return -1;
      if (temCursor) comSince = 0;               // cursor apaga o since
      else { proxCursor[0] = 0; }
      if (temCursor) proxOffset[0] = 0;
      (void)fimDeTudo;
    }
  }
  return -1;                                     // 1000 paginas: invalido
}

// ------------------------------------------------------------- aplicar diario

// Ordem estavel por actionAt (o web ordena o journal antes de aplicar).
static void ordenarDiario(MdbSyncDiario *v, int n) {
  int i, j;
  for (i = 1; i < n; i++) {
    MdbSyncDiario chave = v[i];
    for (j = i - 1; j >= 0 && v[j].actionAtMs > chave.actionAtMs; j--)
      v[j + 1] = v[j];
    v[j + 1] = chave;
  }
}

int mdblistsync_aplicar_diario(const MdbTrackLinha *assistidos, int nA,
                               const MdbTrackLinha *playback, int nP,
                               const MdbSyncDiario *diario, int nD,
                               MdbTrackLinha **outA, int *nOutA) {
  int i, j, rc;
  MdbTrackLinha *normA = NULL, *normP = NULL;
  int nNormA, nNormP;
  MdbSyncDiario *ordenado = NULL;
  // (tipo e show|movie) : alias -> ids, do normalize do journal.
  struct { int eShow; char alias[96]; MdbIds ids; } *mapa = NULL;
  int nMapa = 0;
  // Mapa canonico: chave -> linha de assistidos.
  char (*chaves)[200] = NULL;
  MdbTrackLinha *registros = NULL;
  int nReg = 0;
  *outA = NULL; *nOutA = 0;
  if (nD > 0) {
    ordenado = malloc((size_t)nD * sizeof *ordenado);
    if (!ordenado) return -1;
    memcpy(ordenado, diario, (size_t)nD * sizeof *ordenado);
    ordenarDiario(ordenado, nD);
  }
  // normalize({assistidos, playback + diario}): linhas do diario entram como
  // playback (assistidos do ponto de vista de agrupamento).
  {
    MdbTrackLinha *extra = malloc((size_t)(nD ? nD : 1) * sizeof *extra);
    MdbTrackLinha *juntoP;
    if (!extra) { free(ordenado); return -1; }
    for (i = 0; i < nD; i++) {
      MdbTrackLinha *l = &extra[i];
      memset(l, 0, sizeof *l);
      l->tipo = ordenado[i].tipo;
      l->ids = ordenado[i].ids;
      l->season = ordenado[i].season;
      l->episode = ordenado[i].episode;
      l->epTmdb = ordenado[i].epTmdb;
      l->epTvdb = ordenado[i].epTvdb;
      l->progress = 100.0;                    // assistido
      l->updatedAtMs = ordenado[i].updatedAtMs;
    }
    juntoP = malloc((size_t)(nP + nD ? nP + nD : 1) * sizeof *juntoP);
    if (!juntoP) { free(extra); free(ordenado); return -1; }
    if (nP) memcpy(juntoP, playback, (size_t)nP * sizeof *playback);
    if (nD) memcpy(juntoP + nP, extra, (size_t)nD * sizeof *extra);
    free(extra);
    rc = mdblistsync_normalizar((MdbTrackLinha *)assistidos, nA, juntoP, nP + nD,
                                &normA, &nNormA, &normP, &nNormP);
    free(juntoP);
    if (rc) { free(ordenado); return -1; }
  }
  // media por alias, das linhas normalizadas (ultimo ganha).
  mapa = malloc((size_t)(nNormA + nNormP) * 7 * sizeof *mapa);
  chaves = malloc((size_t)(nNormA + nNormP ? nNormA + nNormP : 1) * sizeof *chaves);
  registros = malloc((size_t)(nNormA + nNormP ? nNormA + nNormP : 1) * sizeof *registros);
  if (!mapa || !chaves || !registros) {
    free(mapa); free(chaves); free(registros);
    free(normA); free(normP); free(ordenado);
    return -1;
  }
  for (i = 0; i < nNormA + nNormP; i++) {
    MdbTrackLinha *l = i < nNormA ? &normA[i] : &normP[i - nNormA];
    char als[7][96];
    int nAls = aliasesDe(&l->ids, als), a;
    int eShow = l->tipo != MDBT_MOVIE;
    for (a = 0; a < nAls; a++) {
      for (j = 0; j < nMapa; j++)
        if (mapa[j].eShow == eShow && !strcmp(mapa[j].alias, als[a])) break;
      if (j == nMapa) {
        mapa[nMapa].eShow = eShow;
        // Copia limitada sem %s (o gcc nao amarra a linha de als[7][96]).
        snprintf(mapa[nMapa].alias, sizeof mapa[0].alias, "%s", "");
        strncat(mapa[nMapa].alias, als[a], sizeof mapa[0].alias - 1);
        nMapa++;
      }
      mapa[j].ids = l->ids;                    // ultimo ganha, como no web
    }
  }
  // registros = assistidos normalizados, chaveados.
  for (i = 0; i < nNormA; i++) {
    chaveDe(normA[i].tipo, &normA[i].ids, normA[i].season, normA[i].episode,
            chaves[nReg], sizeof chaves[0]);
    registros[nReg++] = normA[i];
  }
  // Mudancas por actionAt: removido tira, senao mescla sobre o conhecido.
  for (i = 0; i < nD; i++) {
    const MdbSyncDiario *mud = &ordenado[i];
    MdbIds idsMud;
    char als[7][96];
    int nAls, j2, achou = 0;
    char chave[200];
    int eShow = mud->tipo != MDBT_MOVIE;
    idsMud = mud->ids;
    nAls = aliasesDe(&idsMud, als);
    // O web olha SO o primeiro alias (mdbAliases(ids)[0]); nao achou, fica
    // com os ids da propria mudanca.
    if (nAls > 0)
      for (j2 = 0; j2 < nMapa; j2++)
        if (mapa[j2].eShow == eShow && !strcmp(mapa[j2].alias, als[0])) {
          idsMud = mapa[j2].ids;               // midia resolvida por alias
          achou = 1;
          break;
        }
    (void)achou;
    {
      MdbTrackLinha registro;
      memset(&registro, 0, sizeof registro);
      registro.tipo = mud->tipo;
      registro.ids = idsMud;
      registro.season = mud->season;
      registro.episode = mud->episode;
      registro.epTmdb = mud->epTmdb;
      registro.epTvdb = mud->epTvdb;
      registro.progress = 100.0;
      registro.updatedAtMs = mud->updatedAtMs;
      chaveDe(registro.tipo, &registro.ids, registro.season, registro.episode,
              chave, sizeof chave);
      for (j = 0; j < nReg; j++)
        if (!strcmp(chaves[j], chave)) break;
      if (mud->removido) {
        if (j < nReg) {                        // tira preservando a ordem
          memmove(&registros[j], &registros[j + 1],
                  (size_t)(nReg - j - 1) * sizeof *registros);
          memmove(chaves[j], chaves[j + 1], (size_t)(nReg - j - 1) * sizeof chaves[0]);
          nReg--;
        }
        continue;
      }
      if (j < nReg) {
        MdbTrackLinha conhecido = registros[j];
        registros[j] = registro;               // {...known, ...change}
        if (conhecido.title[0])                // episodeTitle conhecido fica
          memcpy(registros[j].title, conhecido.title, sizeof registros[j].title);
      } else {
        chaveDe(registro.tipo, &registro.ids, registro.season, registro.episode,
                chaves[nReg], sizeof chaves[0]);
        registros[nReg++] = registro;
      }
    }
  }
  {
    MdbTrackLinha *saida = malloc((size_t)(nReg ? nReg : 1) * sizeof *saida);
    if (!saida) {
      free(mapa); free(chaves); free(registros); free(normA); free(normP);
      free(ordenado);
      return -1;
    }
    memcpy(saida, registros, (size_t)nReg * sizeof *saida);
    *outA = saida; *nOutA = nReg;
  }
  free(mapa); free(chaves); free(registros);
  free(normA); free(normP); free(ordenado);
  return 0;
}

// ------------------------------------------------------------ sincronizar

// Adaptadores de pagina: os decodificadores do mdbtrack escrevem num bloco
// fixo (uma pagina vem limitada a 1000 linhas); o adaptador empurra cada
// linha no vetor crescente do paginador.
#define MDBSYNC_POR_PAGINA 1024

static int paginaLinhas(const char *payload, MdbSyncVec *out,
                        int (*dec)(const char *, MdbTrackLinha *, int, int *)) {
  MdbTrackLinha *temp = malloc(MDBSYNC_POR_PAGINA * sizeof *temp);
  int n = 0, i, rc = 0;
  if (!temp) return -1;
  if (dec(payload, temp, MDBSYNC_POR_PAGINA, &n)) rc = -1;
  for (i = 0; rc == 0 && i < n; i++)
    if (!mdblistsync_vec_empurra(out, &temp[i])) rc = -1;
  free(temp);
  return rc;
}

static int paginaWatched(const char *payload, MdbSyncVec *out) {
  return paginaLinhas(payload, out, mdbtrack_decodificar_watched);
}

static int paginaPlayback(const char *payload, MdbSyncVec *out) {
  return paginaLinhas(payload, out, mdbtrack_decodificar_playback);
}

static int paginaDrops(const char *payload, MdbSyncVec *out) {
  MdbTrackDrop *temp = malloc(MDBSYNC_POR_PAGINA * sizeof *temp);
  int n = 0, i, rc = 0;
  if (!temp) return -1;
  if (mdbtrack_decodificar_dropped(payload, 0, temp, MDBSYNC_POR_PAGINA, &n)) rc = -1;
  for (i = 0; rc == 0 && i < n; i++)
    if (!mdblistsync_vec_empurra(out, &temp[i])) rc = -1;
  free(temp);
  return rc;
}

static int paginaDropsSeasons(const char *payload, MdbSyncVec *out) {
  MdbTrackDrop *temp = malloc(MDBSYNC_POR_PAGINA * sizeof *temp);
  int n = 0, i, rc = 0;
  if (!temp) return -1;
  if (mdbtrack_decodificar_dropped(payload, 1, temp, MDBSYNC_POR_PAGINA, &n)) rc = -1;
  for (i = 0; rc == 0 && i < n; i++)
    if (!mdblistsync_vec_empurra(out, &temp[i])) rc = -1;
  free(temp);
  return rc;
}

static int paginaDiario(const char *payload, MdbSyncVec *out) {
  return mdblistsync_decodificar_diario(payload, out);
}

static int paginaNotas(const char *payload, MdbSyncVec *out) {
  return mdblistsync_decodificar_notas(payload, out);
}

int mdblistsync_sincronizar(const MdbSyncTransporte *t,
                            const MdbSyncRetrato *anterior,
                            int incluirNotas, long long agoraMs,
                            long long contaId, MdbSyncRetrato *novo) {
  static const char *const extrasPoster[][2] = { {"append_to_response", "poster"} };
  MdbSyncAtividades ativi;
  MdbSyncRetrato r;
  char watermark[32];
  int cheio, rc;
  long long idade = 0;
  memset(&r, 0, sizeof r);
  r.watermarkMs = anterior ? anterior->watermarkMs : -1;
  r.checadoEmMs = agoraMs;
  r.contaId = contaId;
  if (!t || !t->pedir || !novo) return -1;
  // /sync/last_activities: chamada unica (o web nao pagina aqui).
  {
    char cursorCab[128];
    int status = 0;
    char *corpo = t->pedir(t->ctx, "/sync/last_activities", "", cursorCab,
                           (int)sizeof cursorCab, &status);
    if (!corpo) return -2;
    rc = mdblistsync_decodificar_atividades(corpo, &ativi);
    free(corpo);
    if (rc) return -1;
  }
  // cheio = !inicializado || !activities || invalidated || idade<0 || >=30d
  cheio = !anterior || !anterior->inicializado || anterior->invalidado ||
          r.watermarkMs < 0;
  if (!cheio) {
    idade = ativi.serverTimeMs - r.watermarkMs;
    cheio = idade < 0 || idade >= 30LL * 86400000LL;
  }
  // ---- assistidos
  if (cheio || (anterior && anterior->bucketAssistidos)) {
    MdbSyncVec v = { .elem = sizeof(MdbTrackLinha) };
    int nulo;
    rc = mdblistsync_paginar(t, "/sync/watched", extrasPoster, 1, paginaWatched, &v, &nulo);
    if (rc) { mdblistsync_vec_soltar(&v); return rc == 1 ? -1 : rc; }
    r.assistidos = v.dados; r.nAssistidos = v.n;
  } else if (mdblistsync_mudou(anterior ? &anterior->ativi : NULL, &ativi,
                               MDBSYNC_MUD_ASSISTIDOS)) {
    MdbSyncVec v = { .elem = sizeof(MdbSyncDiario) };
    MdbTrackLinha *aplicados = NULL;
    int nAplicados, nulo;
    snprintf(watermark, sizeof watermark, "%lld", r.watermarkMs);
    {
      const char *const extrasSince[][2] = { {"since", watermark} };
      rc = mdblistsync_paginar(t, MDBSYNC_JORNAL, extrasSince, 1, paginaDiario, &v, &nulo);
    }
    if (rc == 1) {                            // journal nulo: refetch inteiro
      mdblistsync_vec_soltar(&v);
      MdbSyncVec w = { .elem = sizeof(MdbTrackLinha) };
      rc = mdblistsync_paginar(t, "/sync/watched", extrasPoster, 1, paginaWatched, &w, &nulo);
      if (rc) { mdblistsync_vec_soltar(&w); return rc == 1 ? -1 : rc; }
      r.assistidos = w.dados; r.nAssistidos = w.n;
    } else if (rc) {
      mdblistsync_vec_soltar(&v);
      return rc;
    } else if (mdblistsync_aplicar_diario(anterior->assistidos, anterior->nAssistidos,
                                          anterior->playback, anterior->nPlayback,
                                          v.dados, v.n, &aplicados, &nAplicados)) {
      mdblistsync_vec_soltar(&v);
      return -1;
    } else {
      mdblistsync_vec_soltar(&v);
      r.assistidos = aplicados; r.nAssistidos = nAplicados;
    }
  } else if (anterior && anterior->nAssistidos) {
    r.assistidos = copiaLinhas(anterior->assistidos, anterior->nAssistidos);
    r.nAssistidos = anterior->nAssistidos;
    if (!r.assistidos) return -3;
  }
  // ---- playback
  if (cheio || (anterior && anterior->bucketPlayback) ||
      mdblistsync_mudou(anterior ? &anterior->ativi : NULL, &ativi, MDBSYNC_MUD_PAUSADO)) {
    MdbSyncVec v = { .elem = sizeof(MdbTrackLinha) };
    int nulo;
    rc = mdblistsync_paginar(t, "/sync/playback", NULL, 0, paginaPlayback, &v, &nulo);
    if (rc) { mdblistsync_vec_soltar(&v); mdblistsync_retrato_limpar(&r); return rc == 1 ? -1 : rc; }
    r.playback = v.dados; r.nPlayback = v.n;
  } else if (anterior && anterior->nPlayback) {
    r.playback = copiaLinhas(anterior->playback, anterior->nPlayback);
    r.nPlayback = anterior->nPlayback;
    if (!r.playback) { mdblistsync_retrato_limpar(&r); return -3; }
  }
  // ---- notas: so quando o MDBList e a fonte das notas; falha NAO e erro.
  if (incluirNotas) {
    if (!anterior || !anterior->notas || cheio ||
        (anterior && anterior->bucketNotas) ||
        mdblistsync_mudou(anterior ? &anterior->ativi : NULL, &ativi, MDBSYNC_MUD_NOTAS)) {
      MdbSyncVec v = { .elem = sizeof(MdbSyncNota) };
      int nulo;
      if (mdblistsync_paginar(t, "/sync/ratings", NULL, 0, paginaNotas, &v, &nulo)) {
        // catch do web: ratings = previous.ratings ?? null.
        mdblistsync_vec_soltar(&v);
        if (anterior && anterior->notas) {
          r.notas = malloc((size_t)(anterior->nNotas ? anterior->nNotas : 1) *
                           sizeof *r.notas);
          if (!r.notas) { mdblistsync_retrato_limpar(&r); return -3; }
          memcpy(r.notas, anterior->notas,
                 (size_t)anterior->nNotas * sizeof *r.notas);
          r.nNotas = anterior->nNotas;
        }
      } else {
        r.notas = v.dados; r.nNotas = v.n;
        if (!r.notas) {                       // [] e "ja puxado", nao null
          r.notas = malloc(sizeof *r.notas);
          if (!r.notas) { mdblistsync_retrato_limpar(&r); return -3; }
        }
      }
    } else {
      // Array vazio tambem e "ja puxado" (nao e null no web): preserva.
      r.notas = malloc((size_t)(anterior->nNotas ? anterior->nNotas : 1) *
                       sizeof *r.notas);
      if (!r.notas) { mdblistsync_retrato_limpar(&r); return -3; }
      memcpy(r.notas, anterior->notas, (size_t)anterior->nNotas * sizeof *r.notas);
      r.nNotas = anterior->nNotas;
    }
  }
  // ---- drops
  if (cheio || mdblistsync_mudou(anterior ? &anterior->ativi : NULL, &ativi,
                                 MDBSYNC_MUD_DROPPED)) {
    MdbSyncVec a = { .elem = sizeof(MdbTrackDrop) };
    MdbSyncVec b = { .elem = sizeof(MdbTrackDrop) };
    int nulo;
    if (mdblistsync_paginar(t, "/sync/dropped", NULL, 0, paginaDrops, &a, &nulo)) {
      mdblistsync_vec_soltar(&a); mdblistsync_vec_soltar(&b);
      mdblistsync_retrato_limpar(&r);
      return -2;
    }
    if (mdblistsync_paginar(t, "/sync/seasons/dropped", NULL, 0, paginaDropsSeasons, &b, &nulo)) {
      mdblistsync_vec_soltar(&a); mdblistsync_vec_soltar(&b);
      mdblistsync_retrato_limpar(&r);
      return -2;
    }
    r.nDrops = a.n + b.n;
    r.drops = malloc((size_t)(r.nDrops ? r.nDrops : 1) * sizeof *r.drops);
    if (!r.drops) {
      mdblistsync_vec_soltar(&a); mdblistsync_vec_soltar(&b);
      mdblistsync_retrato_limpar(&r);
      return -3;
    }
    if (a.n) memcpy(r.drops, a.dados, (size_t)a.n * sizeof *r.drops);
    if (b.n) memcpy(r.drops + a.n, b.dados, (size_t)b.n * sizeof *r.drops);
    mdblistsync_vec_soltar(&a); mdblistsync_vec_soltar(&b);
  } else if (anterior && anterior->nDrops) {
    r.drops = malloc((size_t)anterior->nDrops * sizeof *r.drops);
    if (!r.drops) { mdblistsync_retrato_limpar(&r); return -3; }
    memcpy(r.drops, anterior->drops, (size_t)anterior->nDrops * sizeof *r.drops);
    r.nDrops = anterior->nDrops;
  }
  // ---- retrato final: normaliza tudo, marca d'agua nova, baldes limpos.
  {
    MdbTrackLinha *nA = NULL, *nP = NULL;
    int nNA = 0, nNP = 0;
    rc = mdblistsync_normalizar(r.assistidos, r.nAssistidos, r.playback, r.nPlayback,
                                &nA, &nNA, &nP, &nNP);
    free(r.assistidos); free(r.playback);
    r.assistidos = nA; r.nAssistidos = nNA;
    r.playback = nP; r.nPlayback = nNP;
    if (rc) { mdblistsync_retrato_limpar(&r); return -3; }
  }
  r.watermarkMs = ativi.serverTimeMs;
  r.ativi = ativi;                             // compara no ciclo seguinte
  r.inicializado = 1;
  r.invalidado = 0;
  r.bucketAssistidos = r.bucketPlayback = r.bucketNotas = 0;
  *novo = r;
  return 0;
}
