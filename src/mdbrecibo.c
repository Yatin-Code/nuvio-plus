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

// Reject malformed transport responses before any partial receipt can confirm
// a mutation. The account API parses JSON before decoding; this bounded parser
// checks the full JSON grammar without allocating or changing the payload.
static const char *mdbJsonWs(const char *p, const char *end) {
  while (p < end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) p++;
  return p;
}
static const char *mdbJsonString(const char *p, const char *end) {
  if (p >= end || *p++ != '"') return NULL;
  while (p < end) {
    unsigned char c = (unsigned char)*p++;
    if (c == '"') return p;
    if (c < 0x20) return NULL;
    if (c == '\\') {
      if (p >= end) return NULL;
      c = (unsigned char)*p++;
      if (c == 'u') {
        for (int i = 0; i < 4; i++) if (p >= end || !isxdigit((unsigned char)*p++)) return NULL;
      } else if (!strchr("\"\\/bfnrt", c)) return NULL;
    }
  }
  return NULL;
}
static const char *mdbJsonValue(const char *p, const char *end, int depth) {
  p = mdbJsonWs(p, end);
  if (p >= end || depth > 64) return NULL;
  if (*p == '"') return mdbJsonString(p, end);
  if (*p == '{' || *p == '[') {
    int object = *p == '{'; char close = object ? '}' : ']';
    const char *keys[64], *keyEnds[64]; int nKeys = 0;
    p = mdbJsonWs(p + 1, end);
    if (p < end && *p == close) return p + 1;
    for (;;) {
      if (object) {
        const char *start = p;
        p = mdbJsonString(p, end); if (!p || nKeys == 64) return NULL;
        // Raw key comparison is unambiguous only without escapes. Refuse an
        // escaped key rather than risk accepting equivalent duplicate names.
        if (memchr(start + 1, '\\', (size_t)(p - start - 2))) return NULL;
        for (int k = 0; k < nKeys; k++)
          if (keyEnds[k] - keys[k] == p - start && !memcmp(keys[k], start, (size_t)(p - start))) return NULL;
        keys[nKeys] = start; keyEnds[nKeys++] = p;
        p = mdbJsonWs(p, end); if (p >= end || *p++ != ':') return NULL;
      }
      p = mdbJsonValue(p, end, depth + 1); if (!p) return NULL;
      p = mdbJsonWs(p, end); if (p >= end) return NULL;
      if (*p == close) return p + 1;
      if (*p++ != ',') return NULL;
      p = mdbJsonWs(p, end);
    }
  }
  if (*p == '-' || (*p >= '0' && *p <= '9')) {
    if (*p == '-') p++;
    if (p >= end) return NULL;
    if (*p == '0') p++;
    else if (*p >= '1' && *p <= '9') { do { p++; } while (p < end && *p >= '0' && *p <= '9'); }
    else return NULL;
    if (p < end && *p == '.') {
      p++; if (p >= end || *p < '0' || *p > '9') return NULL;
      do { p++; } while (p < end && *p >= '0' && *p <= '9');
    }
    if (p < end && (*p == 'e' || *p == 'E')) {
      p++; if (p < end && (*p == '+' || *p == '-')) p++;
      if (p >= end || *p < '0' || *p > '9') return NULL;
      do { p++; } while (p < end && *p >= '0' && *p <= '9');
    }
    return p;
  }
  if (end - p >= 4 && !memcmp(p, "true", 4)) return p + 4;
  if (end - p >= 5 && !memcmp(p, "false", 5)) return p + 5;
  if (end - p >= 4 && !memcmp(p, "null", 4)) return p + 4;
  return NULL;
}
static int mdbJsonValido(const char *json, const char *end) {
  const char *p = mdbJsonValue(json, end, 0);
  return p && mdbJsonWs(p, end) == end;
}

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

// Reject strings that the shared tolerant decoder could truncate or turn
// into a C string with a hidden suffix after an embedded NUL.
static int mdbTextoSeguro(const char *ini, const char *fim, char *out, size_t cap) {
  const char *p;
  if (!ini || !fim || !out || !cap || fim - ini < 2 || *ini != '"' ||
      fim[-1] != '"' || (size_t)(fim - ini - 2) >= cap) return 0;
  if (fim - ini == 2) { out[0] = 0; return 1; }
  for (p = ini + 1; p < fim - 1; p++) {
    if (*p == '\\') {
      if (++p >= fim - 1) return 0;
      if (*p == 'u' && fim - 1 - p >= 5 && !memcmp(p + 1, "0000", 4)) return 0;
    }
  }
  return js_cadeia(ini, out, cap);
}

// Number(value) for the scalar receipt count forms. Reject malformed or
// unsupported values instead of silently treating them as zero.
static int mdbContagem(const char *ini, const char *fim, long *out) {
  char buf[128], *end, *start;
  size_t n;
  double d;
  while (ini < fim && isspace((unsigned char)*ini)) ini++;
  while (fim > ini && isspace((unsigned char)fim[-1])) fim--;
  if (ini >= fim) return 0;
  if (*ini == '"') {
    if (!mdbTextoSeguro(ini, fim, buf, sizeof buf)) return 0;
  } else {
    n = (size_t)(fim - ini);
    if (n >= sizeof buf) return 0;
    memcpy(buf, ini, n); buf[n] = 0;
    if (!strcmp(buf, "null") || !strcmp(buf, "false")) { *out = 0; return 1; }
    if (!strcmp(buf, "true")) { *out = 1; return 1; }
    if (*ini != '-' && !isdigit((unsigned char)*ini)) return 0;
  }
  start = buf;
  while (isspace((unsigned char)*start)) start++;
  if (!*start) { *out = 0; return 1; }
  // JavaScript Number also accepts unsigned binary and octal string forms.
  if (*ini == '"' && start[0] == '0' &&
      (start[1] == 'b' || start[1] == 'B' || start[1] == 'o' || start[1] == 'O')) {
    unsigned base = start[1] == 'b' || start[1] == 'B' ? 2u : 8u;
    unsigned long long v = 0;
    const unsigned long long limit = LONG_MAX < 9007199254740991LL
                                      ? (unsigned long long)LONG_MAX : 9007199254740991ULL;
    const char *p = start + 2;
    if (*p < '0' || *p >= '0' + (int)base) return 0;
    while (*p >= '0' && *p <= '9') {
      unsigned digit = (unsigned)(*p++ - '0');
      if (digit >= base || v > (limit - digit) / base) return 0;
      v = v * base + digit;
    }
    while (isspace((unsigned char)*p)) p++;
    if (*p) return 0;
    *out = (long)v;
    return 1;
  }
  // C accepts hexadecimal floats and signed hex, while JS Number does not.
  {
    const char *v = start;
    int signedHex = (*v == '+' || *v == '-');
    if (signedHex) v++;
    if (v[0] == '0' && (v[1] == 'x' || v[1] == 'X')) {
      if (signedHex) return 0;
      v += 2;
      if (!isxdigit((unsigned char)*v)) return 0;
      while (isxdigit((unsigned char)*v)) v++;
      while (isspace((unsigned char)*v)) v++;
      if (*v) return 0;
    }
  }
  d = strtod(start, &end);
  if (end == start) return 0;
  while (isspace((unsigned char)*end)) end++;
  if (*end || !isfinite(d) || d < 0 || floor(d) != d ||
      d > 9007199254740991.0 || d > (double)LONG_MAX) return 0;
  *out = (long)d;
  return 1;
}

// Only direct receipt members count; nested names belong to other objects.
// Number(count) permits fractional decimals. Unsupported forms fail closed.
static double mdbContagemDireta(const char *obj, const char *fim, const char *key) {
  const char *v, *f; long n; char buf[128], *start, *end; size_t len; double d;
  if (!valorRaiz(obj, fim, key, &v, &f)) return 0;
  if (mdbContagem(v, f, &n)) return (double)n;
  if (*v == '"') {
    if (!mdbTextoSeguro(v, f, buf, sizeof buf)) return 0;
  } else {
    len = (size_t)(f - v); if (!len || len >= sizeof buf) return 0;
    memcpy(buf, v, len); buf[len] = 0;
  }
  start = buf;
  while (isspace((unsigned char)*start)) start++;
  end = start + strlen(start);
  while (end > start && isspace((unsigned char)end[-1])) *--end = 0;
  if (!*start) return 0;
  // Exclude C-only hexadecimal-float, infinity, NaN and partial parses.
  for (char *p = start; *p; p++)
    if (!isdigit((unsigned char)*p) && !strchr(".+-eE", *p)) return 0;
  d = strtod(start, &end);
  if (end == start || *end || !isfinite(d) || d < 0 || d > 9007199254740991.0) return 0;
  return d;
}

// Reference episode coordinates must be JSON numbers, not numeric strings.
static int mdbNumeroDireto(const char *obj, const char *fim, const char *key, double *out) {
  const char *v, *f; char buf[128], *tail; size_t n; double d;
  if (!valorRaiz(obj, fim, key, &v, &f) || (*v != '-' && !isdigit((unsigned char)*v))) return 0;
  while (f > v && isspace((unsigned char)f[-1])) f--;
  n = (size_t)(f - v); if (!n || n >= sizeof buf) return 0;
  memcpy(buf, v, n); buf[n] = 0;
  d = strtod(buf, &tail);
  if (tail == buf || *tail || !isfinite(d)) return 0;
  *out = d; return 1;
}

// The reference examines every not_found field, including future categories.
// Only zero versus nonzero affects completion; arrays can therefore be
// represented as empty or nonempty without allocating or copying their items.
static int somaNaoEncontrados(const char *ini, const char *fim, long *total) {
  const char *vi, *vf, *p;
  *total = 0;
  if (!valorRaiz(ini, fim, "not_found", &vi, &vf)) return 1;
  if (vf - vi == 4 && !strncmp(vi, "null", 4)) return 1;
  if (*vi != '{' || vf <= vi + 1 || vf[-1] != '}') return 0;
  p = vi + 1;
  for (;;) {
    const char *ci, *cf;
    long count;
    while (p < vf - 1 && isspace((unsigned char)*p)) p++;
    if (p == vf - 1) return 1;
    if (*p++ != '"') return 0;
    while (p < vf - 1 && *p != '"') {
      if (*p == '\\' && ++p >= vf - 1) return 0;
      p++;
    }
    if (p >= vf - 1) return 0;
    p++;
    while (p < vf - 1 && isspace((unsigned char)*p)) p++;
    if (p >= vf - 1 || *p++ != ':') return 0;
    while (p < vf - 1 && isspace((unsigned char)*p)) p++;
    if (p >= vf - 1) return 0;
    ci = p;
    if (*p == '[') {
      const char *item;
      cf = js_fim(p);
      if (!cf || cf <= p + 1 || cf > vf - 1 || cf[-1] != ']') return 0;
      item = p + 1;
      while (item < cf - 1 && isspace((unsigned char)*item)) item++;
      count = item != cf - 1;
      p = cf;
    } else {
      if (*p == '"') {
        p++;
        while (p < vf - 1 && *p != '"') {
          if (*p == '\\' && ++p >= vf - 1) return 0;
          p++;
        }
        if (p >= vf - 1) return 0;
        p++;
      } else {
        while (p < vf - 1 && *p != ',') p++;
      }
      cf = p;
      if (!mdbContagem(ci, cf, &count)) return 0;
    }
    if (count > LONG_MAX - *total) return 0;
    *total += count;
    while (p < vf - 1 && isspace((unsigned char)*p)) p++;
    if (p == vf - 1) return 1;
    if (*p++ != ',') return 0;
    while (p < vf - 1 && isspace((unsigned char)*p)) p++;
    if (p == vf - 1) return 0;
  }
}

// Strict MDBList receipt timestamp, independent of the shared tolerant ISO
// parser. Return success separately so the Unix epoch remains a valid value.
static int mdbTempo(const char *s, long long *saida) {
  const char *p, *fim;
  int y, m, d, h, min, sec, diasMes, frac = 0, nfrac = 0, offset = 0;
  int era, yoe, mp, doy, doe;
  long long dias;
  if (!s || !saida) return 0;
  while (isspace((unsigned char)*s)) s++;
  fim = s + strlen(s);
  while (fim > s && isspace((unsigned char)fim[-1])) fim--;
  if (fim - s < 19) return 0;
  for (int i = 0; i < 19; i++) {
    if (i == 4 || i == 7) { if (s[i] != '-') return 0; }
    else if (i == 10) { if (s[i] != 'T' && s[i] != 't' && s[i] != ' ') return 0; }
    else if (i == 13 || i == 16) { if (s[i] != ':') return 0; }
    else if (!isdigit((unsigned char)s[i])) return 0;
  }
  y = (s[0]-'0')*1000 + (s[1]-'0')*100 + (s[2]-'0')*10 + s[3]-'0';
  m = (s[5]-'0')*10 + s[6]-'0'; d = (s[8]-'0')*10 + s[9]-'0';
  h = (s[11]-'0')*10 + s[12]-'0'; min = (s[14]-'0')*10 + s[15]-'0';
  sec = (s[17]-'0')*10 + s[18]-'0';
  if (y < 1 || m < 1 || m > 12 || h > 23 || min > 59 || sec > 59) return 0;
  { static const int meses[] = {31,28,31,30,31,30,31,31,30,31,30,31};
    diasMes = meses[m-1] + (m == 2 && (y % 4 == 0 && (y % 100 != 0 || y % 400 == 0)));
  }
  if (d < 1 || d > diasMes) return 0;
  p = s + 19;
  if (p < fim && *p == '.') {
    p++;
    while (p < fim && isdigit((unsigned char)*p)) {
      if (nfrac < 3) frac = frac * 10 + (*p - '0');
      nfrac++; p++;
    }
    if (nfrac < 1 || nfrac > 9) return 0;
    for (int i = nfrac; i < 3; i++) frac *= 10;
  }
  if (s[10] == ' ') { if (p != fim) return 0; }
  else if (p < fim && (*p == 'Z' || *p == 'z')) { if (++p != fim) return 0; }
  else if (p < fim && (*p == '+' || *p == '-')) {
    int sign = *p++ == '+' ? 1 : -1, zh, zm;
    if (fim - p != 5 || !isdigit((unsigned char)p[0]) || !isdigit((unsigned char)p[1]) ||
        p[2] != ':' || !isdigit((unsigned char)p[3]) || !isdigit((unsigned char)p[4])) return 0;
    zh = (p[0]-'0')*10 + p[1]-'0'; zm = (p[3]-'0')*10 + p[4]-'0';
    if (zh > 18 || zm > 59 || (zh == 18 && zm)) return 0;
    offset = sign * (zh * 3600 + zm * 60); p = fim;
  } else return 0;
  // Gregorian civil date to days since 1970-01-01, including pre-epoch dates.
  y -= m <= 2; era = y / 400; yoe = y - era * 400;
  mp = m + (m > 2 ? -3 : 9); doy = (153 * mp + 2) / 5 + d - 1;
  doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  dias = (long long)era * 146097 + doe - 719468;
  *saida = ((dias * 86400 + h * 3600 + min * 60 + sec - offset) * 1000) + frac;
  return 1;
}

long long mdbrecibo_tempo(const char *s) {
  long long ms;
  return mdbTempo(s, &ms) ? ms : 0;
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
  json = mdbJsonWs(json, fim);
  if (*json != '{' || !mdbJsonValido(json, fim)) return -1;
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
        contagem = mdbContagemDireta(ci, cf, "movies");
        if (contagem < esperadosFilmes) *completo = 0;
      }
      if (esperadosEpis) {
        contagem = mdbContagemDireta(ci, cf, "episodes");
        if (contagem < esperadosEpis) *completo = 0;
      }
    } else if (remove && valorRaiz(json, fim, "removed", &ci, &cf) && *ci == '{') {
      if (esperadosFilmes && mdbContagemDireta(ci, cf, "movies") < esperadosFilmes)
        *completo = 0;
      if (esperadosEpis && mdbContagemDireta(ci, cf, "episodes") < esperadosEpis)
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
        if (!mdbNumeroDireto(p, pfim, "season", &d) || d < 0 || d > INT_MAX || floor(d) != d) return -1;
        season = (int)d;
        if (!valorRaiz(p, pfim, "number", &ii, &ifim) ||
            ((ifim - ii >= 4) && !strncmp(ii, "null", 4))) {
          if (!valorRaiz(p, pfim, "episode", &ii, &ifim)) return -1;
        }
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
        const char *qi, *qf;
        long long ms;
        if (!valorRaiz(p, pfim, "watched_at", &qi, &qf) ||
            !mdbTextoSeguro(qi, qf, quando, sizeof quando) ||
            !mdbTempo(quando, &ms)) return -1;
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
      if (nMud > maxOut) { *completo = 0; return -1; }
      for (i = 0; i < nMud; i++) out[nConf++] = mudancas[i];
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
