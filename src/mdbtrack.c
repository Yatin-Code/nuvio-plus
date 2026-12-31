// MDBList tracking-row codec, sibling-group producer, projection, and
// Supabase watched-items bypass guard. See mdbtrack.h.
#include "mdbtrack.h"
#include "idirmaos.h"
#include "js.h"
#include "libstatus.h"
#include <ctype.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *pularEspaco(const char *p, const char *fim) {
  while (p < fim && (unsigned char)*p <= ' ') p++;
  return p;
}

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
  return valorRaiz(ini, fim, chave, &vi, &vf);
}

static int textoEm(const char *ini, const char *fim, const char *chave,
                   char *dst, size_t tam) {
  const char *vi, *vf;
  if (!valorRaiz(ini, fim, chave, &vi, &vf) || *vi != '"') return 0;
  return js_cadeia(vi, dst, tam) && dst[0];
}

static long idPositivo(const char *ini, const char *fim, const char *chave) {
  char nome[24], valor[32];
  const char *vi, *vf, *s, *end;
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
  if (!valorRaiz(ini, fim, chave, &vi, &vf)) return 0;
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

static int porcentagemEm(const char *ini, const char *fim, const char *chave, double *out) {
  char valor[40];
  const char *vi, *vf;
  char *depois;
  double num;
  if (!valorRaiz(ini, fim, chave, &vi, &vf)) return 0;
  if (*vi == '"') {
    if (!js_cadeia(vi, valor, sizeof valor)) return 0;
  } else {
    size_t n = (size_t)(vf - vi);
    if (!n || n >= sizeof valor || (*vi != '-' && *vi != '+' && !isdigit((unsigned char)*vi))) return 0;
    memcpy(valor, vi, n);
    valor[n] = 0;
  }
  {
    const char *s = valor;
    while (isspace((unsigned char)*s)) s++;
    if (!*s) return 0;
    num = strtod(s, &depois);
    while (isspace((unsigned char)*depois)) depois++;
    if (*depois || !isfinite(num) || num < 0.0 || num > 100.0) return 0;
  }
  *out = num;
  return 1;
}

static int tempoEm(const char *ini, const char *fim, const char *chave, long long *out) {
  char s[64];
  long long ms;
  if (!textoEm(ini, fim, chave, s, sizeof s)) return 0;
  ms = js_ms_iso(s);
  if (ms <= 0) return 0;
  *out = ms;
  return 1;
}

static int lerImdbValido(const char *s) {
  size_t i;
  if (!s || s[0] != 't' || s[1] != 't' || !isdigit((unsigned char)s[2])) return 0;
  for (i = 2; s[i]; i++)
    if (!isdigit((unsigned char)s[i])) return 0;
  return 1;
}

// Parses `ids` sub-object if present, otherwise parses ids directly on `obj`.
static int lerIds(const char *ini, const char *fim, MdbIds *out) {
  const char *vi, *vf, *oi = ini, *of = fim;
  char imdb[24];
  int ok = 0;
  memset(out, 0, sizeof *out);
  if (valorRaiz(ini, fim, "ids", &vi, &vf)) {
    if (*vi != '{') return 0;
    oi = vi;
    of = vf;
  }
  if (textoEm(oi, of, "imdb", imdb, sizeof imdb) ||
      textoEm(oi, of, "imdbid", imdb, sizeof imdb)) {
    if (lerImdbValido(imdb)) {
      snprintf(out->imdb, sizeof out->imdb, "%s", imdb);
      ok = 1;
    }
  }
  out->tmdb = idPositivo(oi, of, "tmdb");
  out->tvdb = idPositivo(oi, of, "tvdb");
  out->trakt = idPositivo(oi, of, "trakt");
  if (out->tmdb > 0 || out->tvdb > 0 || out->trakt > 0) ok = 1;
  if (valorRaiz(oi, of, "mdblist", &vi, &vf)) {
    if (*vi == '"') {
      if (js_cadeia(vi, out->mdblist, sizeof out->mdblist) && out->mdblist[0]) ok = 1;
    } else if (isdigit((unsigned char)*vi)) {
      size_t n = (size_t)(vf - vi);
      if (n > 0 && n < sizeof out->mdblist) {
        memcpy(out->mdblist, vi, n);
        out->mdblist[n] = 0;
        ok = 1;
      }
    }
  }
  return ok;
}

static int aliasesDe(const MdbIds *ids, char out[][IDIRMAOS_ALIAS_MAX], int max) {
  int n = 0;
  if (!ids || max <= 0) return 0;
  if (ids->imdb[0] && n + 1 < max) {
    snprintf(out[n++], IDIRMAOS_ALIAS_MAX, "%s", ids->imdb);
    snprintf(out[n++], IDIRMAOS_ALIAS_MAX, "imdb:%s", ids->imdb);
  }
  if (ids->tmdb > 0 && n < max)
    snprintf(out[n++], IDIRMAOS_ALIAS_MAX, "tmdb:%ld", ids->tmdb);
  if (ids->tvdb > 0 && n < max)
    snprintf(out[n++], IDIRMAOS_ALIAS_MAX, "tvdb:%ld", ids->tvdb);
  if (ids->trakt > 0 && n < max)
    snprintf(out[n++], IDIRMAOS_ALIAS_MAX, "trakt:%ld", ids->trakt);
  if (ids->mdblist[0] && n < max && strlen(ids->mdblist) + 8 < IDIRMAOS_ALIAS_MAX)
    snprintf(out[n++], IDIRMAOS_ALIAS_MAX, "mdblist:%.39s", ids->mdblist);
  return n;
}

static int pushLinha(MdbTrackLinha *out, int maxOut, int *nOut, const MdbTrackLinha *row) {
  if (*nOut >= maxOut) return -1;
  out[(*nOut)++] = *row;
  return 0;
}

static int lerRuntime(const char *ini, const char *fim) {
  long r = idPositivo(ini, fim, "runtime");
  return (r > 0 && r <= 2147483647L) ? (int)r : 0;
}

static int lerCoords(MdbTrackTipo tipo, const char *target, const char *tfim,
                     int seasonOverride, int *seasonOut, int *episodeOut) {
  int season = -1, episode = -1;
  if (tipo == MDBT_MOVIE || tipo == MDBT_SHOW) {
    *seasonOut = -1;
    *episodeOut = -1;
    return 0;
  }
  if (seasonOverride >= 0) {
    season = seasonOverride;
  } else if (tipo == MDBT_SEASON) {
    if (!inteiroEm(target, tfim, "number", &season) &&
        !inteiroEm(target, tfim, "season", &season))
      return -1;
  } else {
    if (!inteiroEm(target, tfim, "season", &season))
      return -1;
  }
  if (season < 0) return -1;
  if (tipo == MDBT_EPISODE) {
    if (!inteiroEm(target, tfim, "number", &episode) &&
        !inteiroEm(target, tfim, "episode", &episode))
      return -1;
    if (episode < 1) return -1;
  }
  *seasonOut = season;
  *episodeOut = episode;
  return 0;
}

static int decodificarItemWatched(MdbTrackTipo tipo, const char *row, const char *rfim,
                                  const char *target, const char *tfim,
                                  const char *media, const char *mfim,
                                  int seasonOverride,
                                  MdbTrackLinha *out, int maxOut, int *nOut) {
  MdbTrackLinha rec;
  const char *vi, *vf;
  memset(&rec, 0, sizeof rec);
  rec.tipo = tipo;
  rec.season = -1;
  rec.episode = -1;
  rec.progress = 100.0;
  if (!tempoEm(row, rfim, "last_watched_at", &rec.updatedAtMs) &&
      !tempoEm(row, rfim, "watched_at", &rec.updatedAtMs)) {
    // Missing timestamp is skipped per decodeMdbWatched.
    return 0;
  }
  if (!lerIds(media, mfim, &rec.ids)) return -1;
  if (lerCoords(tipo, target, tfim, seasonOverride, &rec.season, &rec.episode) != 0)
    return -1;
  rec.runtimeMin = lerRuntime(media, mfim);
  if (tipo == MDBT_EPISODE) {
    if (!textoEm(target, tfim, "title", rec.title, sizeof rec.title))
      textoEm(target, tfim, "name", rec.title, sizeof rec.title);
    if (valorRaiz(target, tfim, "ids", &vi, &vf) && *vi == '{') {
      rec.epTmdb = idPositivo(vi, vf, "tmdb");
      rec.epTvdb = idPositivo(vi, vf, "tvdb");
    }
  } else {
    if (!textoEm(media, mfim, "title", rec.title, sizeof rec.title))
      textoEm(media, mfim, "name", rec.title, sizeof rec.title);
  }
  return pushLinha(out, maxOut, nOut, &rec);
}

int mdbtrack_decodificar_watched(const char *json, MdbTrackLinha *out, int maxOut, int *nOut) {
  const char *p, *fim;
  const char *chaves[4] = { "movies", "shows", "seasons", "episodes" };
  int k, achouChave = 0;
  if (!json || !out || maxOut < 0 || !nOut) return -1;
  *nOut = 0;
  fim = json + strlen(json);
  p = pularEspaco(json, fim);
  if (p >= fim || *p != '{') return -1;
  fim = js_fim(p);
  if (!fim || fim <= p) return -1;
  for (k = 0; k < 4; k++)
    if (temChave(p, fim, chaves[k])) achouChave = 1;
  if (!achouChave) return -1;

  for (k = 0; k < 4; k++) {
    const char *vi, *vf, *el;
    const char *targetKey = (k == 0) ? "movie" : (k == 1) ? "show" : (k == 2) ? "season" : "episode";
    if (!valorRaiz(p, fim, chaves[k], &vi, &vf)) continue;
    if (*vi != '[') return -1;
    for (el = pularEspaco(vi + 1, vf); el < vf && *el != ']'; ) {
      const char *ef, *ti, *tf, *mi, *mf;
      if (*el != '{') return -1;
      ef = js_fim(el);
      if (!ef || ef <= el) return -1;
      if (!valorRaiz(el, ef, targetKey, &ti, &tf) || *ti != '{') return -1;
      if (k == 2 || k == 3) {
        if (!valorRaiz(el, ef, "show", &mi, &mf) || *mi != '{') {
          if (!valorRaiz(ti, tf, "show", &mi, &mf) || *mi != '{') return -1;
        }
      } else {
        mi = ti;
        mf = tf;
      }
      if (decodificarItemWatched((MdbTrackTipo)k, el, ef, ti, tf, mi, mf, -1,
                                 out, maxOut, nOut) != 0)
        return -1;
      if (k == 1) {
        const char *si, *sf, *sel;
        if (valorRaiz(el, ef, "seasons", &si, &sf)) {
          if (*si != '[') return -1;
          for (sel = pularEspaco(si + 1, sf); sel < sf && *sel != ']'; ) {
            const char *sef, *ei, *efim, *eel;
            int snum = -1;
            if (*sel != '{') return -1;
            sef = js_fim(sel);
            if (!sef || sef <= sel) return -1;
            if (!inteiroEm(sel, sef, "number", &snum) &&
                !inteiroEm(sel, sef, "season", &snum)) return -1;
            if (snum < 0) return -1;
            if (valorRaiz(sel, sef, "episodes", &ei, &efim)) {
              if (*ei != '[') return -1;
              for (eel = pularEspaco(ei + 1, efim); eel < efim && *eel != ']'; ) {
                const char *eef;
                if (*eel != '{') return -1;
                eef = js_fim(eel);
                if (!eef || eef <= eel) return -1;
                if (decodificarItemWatched(MDBT_EPISODE, eel, eef, eel, eef, mi, mf, snum,
                                           out, maxOut, nOut) != 0)
                  return -1;
                eel = pularEspaco(eef, efim);
                if (eel < efim && *eel == ',') eel = pularEspaco(eel + 1, efim);
              }
            }
            sel = pularEspaco(sef, sf);
            if (sel < sf && *sel == ',') sel = pularEspaco(sel + 1, sf);
          }
        }
      }
      el = pularEspaco(ef, vf);
      if (el < vf && *el == ',') el = pularEspaco(el + 1, vf);
    }
  }
  return 0;
}

int mdbtrack_decodificar_playback(const char *json, MdbTrackLinha *out, int maxOut, int *nOut) {
  const char *p, *fim, *el;
  if (!json || !out || maxOut < 0 || !nOut) return -1;
  *nOut = 0;
  fim = json + strlen(json);
  p = pularEspaco(json, fim);
  if (p >= fim || *p != '[') return -1;
  fim = js_fim(p);
  if (!fim || fim <= p) return -1;
  for (el = pularEspaco(p + 1, fim); el < fim && *el != ']'; ) {
    const char *ef, *mi, *mf, *ei = NULL, *efim = NULL;
    char tbuf[16];
    MdbTrackLinha rec;
    long rowId;
    if (*el != '{') return -1;
    ef = js_fim(el);
    if (!ef || ef <= el) return -1;
    memset(&rec, 0, sizeof rec);
    rec.season = -1;
    rec.episode = -1;
    if (!textoEm(el, ef, "type", tbuf, sizeof tbuf)) return -1;
    if (!strcmp(tbuf, "movie")) rec.tipo = MDBT_MOVIE;
    else if (!strcmp(tbuf, "episode")) rec.tipo = MDBT_EPISODE;
    else return -1;
    if (!porcentagemEm(el, ef, "progress", &rec.progress)) return -1;
    rowId = idPositivo(el, ef, "id");
    if (rowId <= 0) return -1;
    if (rec.tipo == MDBT_MOVIE) {
      if (!valorRaiz(el, ef, "movie", &mi, &mf) || *mi != '{') return -1;
    } else {
      if (!valorRaiz(el, ef, "episode", &ei, &efim) || *ei != '{') return -1;
      if (!valorRaiz(el, ef, "show", &mi, &mf) || *mi != '{') {
        if (!valorRaiz(ei, efim, "show", &mi, &mf) || *mi != '{') return -1;
      }
      if (lerCoords(MDBT_EPISODE, ei, efim, -1, &rec.season, &rec.episode) != 0) return -1;
      textoEm(ei, efim, "title", rec.title, sizeof rec.title);
    }
    if (!lerIds(mi, mf, &rec.ids)) return -1;
    if (!tempoEm(el, ef, "paused_at", &rec.updatedAtMs) &&
        !tempoEm(el, ef, "updated_at", &rec.updatedAtMs)) return -1;
    rec.runtimeMin = lerRuntime(el, ef);
    if (!rec.runtimeMin) rec.runtimeMin = lerRuntime(mi, mf);
    if (rec.tipo == MDBT_MOVIE) {
      if (!textoEm(mi, mf, "title", rec.title, sizeof rec.title))
        textoEm(mi, mf, "name", rec.title, sizeof rec.title);
    }
    if (pushLinha(out, maxOut, nOut, &rec) != 0) return -1;
    el = pularEspaco(ef, fim);
    if (el < fim && *el == ',') el = pularEspaco(el + 1, fim);
  }
  return 0;
}

int mdbtrack_decodificar_dropped(const char *json, int seasons,
                                 MdbTrackDrop *out, int maxOut, int *nOut) {
  const char *p, *fim, *vi, *vf, *el;
  const char *arrKey = seasons ? "seasons" : "shows";
  const char *targetKey = seasons ? "season" : "show";
  if (!json || !out || maxOut < 0 || !nOut) return -1;
  *nOut = 0;
  fim = json + strlen(json);
  p = pularEspaco(json, fim);
  if (p >= fim || *p != '{') return -1;
  fim = js_fim(p);
  if (!fim || fim <= p) return -1;
  if (!valorRaiz(p, fim, arrKey, &vi, &vf) || *vi != '[') return -1;
  for (el = pularEspaco(vi + 1, vf); el < vf && *el != ']'; ) {
    const char *ef, *ti, *tf, *mi, *mf;
    MdbTrackDrop d;
    if (*el != '{') return -1;
    ef = js_fim(el);
    if (!ef || ef <= el) return -1;
    memset(&d, 0, sizeof d);
    d.season = -1;
    if (!valorRaiz(el, ef, targetKey, &ti, &tf) || *ti != '{') return -1;
    if (seasons) {
      if (!valorRaiz(el, ef, "show", &mi, &mf) || *mi != '{') {
        if (!valorRaiz(ti, tf, "show", &mi, &mf) || *mi != '{') return -1;
      }
      if (!inteiroEm(ti, tf, "number", &d.season) &&
          !inteiroEm(ti, tf, "season", &d.season)) return -1;
      if (d.season < 0) return -1;
    } else {
      mi = ti;
      mf = tf;
    }
    if (!lerIds(mi, mf, &d.ids)) return -1;
    if (*nOut >= maxOut) return -1;
    out[(*nOut)++] = d;
    el = pularEspaco(ef, vf);
    if (el < vf && *el == ',') el = pularEspaco(el + 1, vf);
  }
  return 0;
}

static int registrarListaIrmaos(const MdbTrackLinha *rows, int n) {
  int i, reg = 0;
  for (i = 0; i < n; i++) {
    char buf[6][IDIRMAOS_ALIAS_MAX];
    const char *ptrs[6];
    int na, k;
    if (rows[i].tipo == MDBT_MOVIE) continue;
    na = aliasesDe(&rows[i].ids, buf, 6);
    if (na < 2) continue;
    for (k = 0; k < na; k++) ptrs[k] = buf[k];
    idirmaos_adicionar("mdblist", ptrs, na);
    reg++;
  }
  return reg;
}

int mdbtrack_registrar_irmaos(const MdbTrackLinha *watched, int nWatched,
                              const MdbTrackLinha *playback, int nPlayback) {
  int reg = 0;
  if (watched && nWatched > 0) reg += registrarListaIrmaos(watched, nWatched);
  if (playback && nPlayback > 0) reg += registrarListaIrmaos(playback, nPlayback);
  return reg;
}

int mdbtrack_esta_oculto(const MdbIds *ids, int season,
                         const MdbTrackDrop *dropped, int nDropped) {
  int i;
  if (!ids || !dropped || nDropped <= 0) return 0;
  for (i = 0; i < nDropped; i++) {
    if (!mdbrecibo_casa(ids, &dropped[i].ids)) continue;
    if (dropped[i].season < 0 || dropped[i].season == season) return 1;
  }
  return 0;
}

int mdbtrack_projetar_playback(const MdbTrackLinha *watched, int nWatched,
                               const MdbTrackLinha *playback, int nPlayback,
                               const MdbTrackDrop *dropped, int nDropped,
                               MdbTrackLinha *out, int maxOut) {
  int i, j, nOut = 0;
  if (!playback || nPlayback <= 0 || !out || maxOut <= 0) return 0;
  for (i = 0; i < nPlayback; i++) {
    const MdbTrackLinha *pb = &playback[i];
    int superado = 0;
    if (mdbtrack_esta_oculto(&pb->ids, pb->season, dropped, nDropped)) continue;
    for (j = 0; j < nWatched; j++) {
      const MdbTrackLinha *w = &watched[j];
      if (w->tipo != pb->tipo) continue;
      if (w->season != pb->season || w->episode != pb->episode) continue;
      if (!mdbrecibo_casa(&w->ids, &pb->ids)) continue;
      if (w->updatedAtMs >= pb->updatedAtMs) { superado = 1; break; }
    }
    if (superado) continue;
    if (nOut >= maxOut) break;
    out[nOut++] = *pb;
  }
  return nOut;
}

void mdbtrack_classificar_progresso(double posSeg, double durSeg, int progressPct,
                                    int ehProviderPlayback,
                                    int *concluido, int *emAndamento) {
  libstatus_prog_classificar(posSeg, durSeg, progressPct, ehProviderPlayback, 1,
                             concluido, emAndamento);
}

int mdbtrack_completion_threshold(double selected, double contentEnd) {
  double threshold = isfinite(selected) && selected >= 80.0 ? selected : 80.0;
  if (isfinite(contentEnd) && contentEnd >= 80.0) threshold = contentEnd;
  threshold = trunc(threshold);
  if (threshold < 50.0) threshold = 50.0;
  if (threshold > 100.0) threshold = 100.0;
  return (int)threshold;
}

int mdbtrack_deve_pular_supabase(int mdblistSelecionado, int mdblistConectado) {
  return (mdblistSelecionado && mdblistConectado) ? 1 : 0;
}
