// MDBList v2 tracking mutation actions. See mdblistacoes.h.
#include "mdblistacoes.h"
#include "mdblistciclo.h"
#include "mdblistrede.h"
#include "js.h"
#include "jsw.h"
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static int temAlgumId(const MdbIds *ids) {
  return ids && (ids->imdb[0] || ids->tmdb > 0 || ids->tvdb > 0 ||
                 ids->trakt > 0 || ids->mdblist[0]);
}

static void escreverIds(Jsw *w, const MdbIds *ids) {
  jsw_chave(w, "ids");
  jsw_obj_ini(w);
  if (ids->imdb[0]) jsw_cs(w, "imdb", ids->imdb);
  if (ids->tmdb > 0) jsw_ci(w, "tmdb", ids->tmdb);
  if (ids->tvdb > 0) jsw_ci(w, "tvdb", ids->tvdb);
  if (ids->trakt > 0) jsw_ci(w, "trakt", ids->trakt);
  if (ids->mdblist[0]) jsw_cs(w, "mdblist", ids->mdblist);
  jsw_obj_fim(w);
}

static void formatarIsoUtc(long long ms, char *out, size_t cap) {
  time_t s = (time_t)(ms / 1000LL);
  struct tm t;
#if defined(_WIN32)
  gmtime_s(&t, &s);
#else
  gmtime_r(&s, &t);
#endif
  snprintf(out, cap, "%04d-%02d-%02dT%02d:%02d:%02dZ",
           t.tm_year + 1900, t.tm_mon + 1, t.tm_mday,
           t.tm_hour, t.tm_min, t.tm_sec);
}

static int jsonArrayLen(const char *p, const char *fim) {
  if (!p || !fim || *p != '[') return -1;
  const char *q = p + 1;
  int count = 0;
  while (q < fim) {
    while (q < fim && isspace((unsigned char)*q)) q++;
    if (q >= fim) return -1;
    if (*q == ']') return count;
    const char *e = js_fim(q);
    if (!e || e <= q || e > fim) return -1;
    count++;
    q = e;
    while (q < fim && isspace((unsigned char)*q)) q++;
    if (q < fim && *q == ',') { q++; continue; }
    if (q < fim && *q == ']') return count;
    return -1;
  }
  return -1;
}

static int contarFalhasNota(const char *json) {
  if (!json || !*json) return 0;
  const char *p = json;
  while (*p && isspace((unsigned char)*p)) p++;
  if (*p != '{') return 0;
  const char *fim = js_fim(p);
  if (!fim || fim <= p) return 0;
  int total = 0;

  // Iterate top-level keys to sum not_found values and errors array length.
  const char *q = p + 1;
  while (q < fim) {
    while (q < fim && isspace((unsigned char)*q)) q++;
    if (q >= fim || *q == '}') break;
    if (*q != '"') break;
    const char *ke = q + 1;
    while (ke < fim) {
      if (*ke == '\\' && ke + 1 < fim) ke += 2;
      else if (*ke == '"') { ke++; break; }
      else ke++;
    }
    if (ke > fim || ke[-1] != '"') break;
    char key[48] = "";
    if ((size_t)(ke - q) < sizeof key) {
      char raw[48];
      memcpy(raw, q, (size_t)(ke - q));
      raw[ke - q] = 0;
      js_cadeia_exata(raw, key, sizeof key);
    }
    q = ke;
    while (q < fim && isspace((unsigned char)*q)) q++;
    if (q >= fim || *q != ':') break;
    q++;
    while (q < fim && isspace((unsigned char)*q)) q++;
    if (q >= fim) break;
    const char *ve = js_fim(q);
    if (!ve || ve <= q || ve > fim) break;

    if (!strcmp(key, "errors") && *q == '[') {
      int n = jsonArrayLen(q, ve);
      if (n > 0) total += n;
    } else if (!strcmp(key, "not_found") && *q == '{') {
      const char *r = q + 1;
      while (r < ve) {
        while (r < ve && isspace((unsigned char)*r)) r++;
        if (r >= ve || *r == '}') break;
        if (*r != '"') break;
        const char *rke = r + 1;
        while (rke < ve) {
          if (*rke == '\\' && rke + 1 < ve) rke += 2;
          else if (*rke == '"') { rke++; break; }
          else rke++;
        }
        if (rke > ve || rke[-1] != '"') break;
        r = rke;
        while (r < ve && isspace((unsigned char)*r)) r++;
        if (r >= ve || *r != ':') break;
        r++;
        while (r < ve && isspace((unsigned char)*r)) r++;
        if (r >= ve) break;
        const char *rve = js_fim(r);
        if (!rve || rve <= r || rve > ve) break;
        if (*r == '[') {
          int n = jsonArrayLen(r, rve);
          if (n > 0) total += n;
        } else {
          char nb[32] = "";
          size_t nl = (size_t)(rve - r);
          if (nl < sizeof nb) {
            memcpy(nb, r, nl);
            nb[nl] = 0;
            char *end = NULL;
            double v = strtod(nb, &end);
            if (end && end != nb && !*end && isfinite(v) && v > 0.0)
              total += (int)v;
          }
        }
        r = rve;
        while (r < ve && isspace((unsigned char)*r)) r++;
        if (r < ve && *r == ',') { r++; continue; }
        if (r < ve && *r == '}') break;
        break;
      }
    }

    q = ve;
    while (q < fim && isspace((unsigned char)*q)) q++;
    if (q < fim && *q == ',') { q++; continue; }
    if (q < fim && *q == '}') break;
    break;
  }
  return total;
}

int mdblistacoes_limpar_progresso(const MbaEscopo *escopo, const MdbIds *ids,
                                  int season, int episode) {
  if (!escopo || !temAlgumId(ids)) return -1;
  int ehEp = (season >= 0 && episode > 0);

  Jsw w;
  jsw_iniciar(&w);
  jsw_obj_ini(&w);
  jsw_chave(&w, ehEp ? "show" : "movie");
  jsw_obj_ini(&w);
  escreverIds(&w, ids);
  if (ehEp) {
    jsw_ci(&w, "season", season);
    jsw_ci(&w, "episode", episode);
  }
  jsw_obj_fim(&w);
  jsw_obj_fim(&w);
  const char *body = jsw_texto_final(&w);
  if (w.erro || !body) { jsw_livre(&w); return -1; }

  int status = 0;
  char *resp = mdblistrede_postar(escopo, "/scrobble/clear", NULL, body, &status);
  jsw_livre(&w);

  int ok = 0;
  if (status == 404) {
    ok = 1;
  } else if (status >= 200 && status < 300 && resp && *resp) {
    const char *p = resp;
    while (*p && isspace((unsigned char)*p)) p++;
    const char *fim = *p == '{' ? js_fim(p) : NULL;
    char act[16] = "", del[16] = "";
    if (fim && js_texto(p, fim, "action", act, sizeof act) &&
        !strcmp(act, "clear") &&
        js_bruto(p, fim, "deleted", del, sizeof del) &&
        (!strcmp(del, "true") || !strcmp(del, "false"))) {
      ok = 1;
    }
  }
  free(resp);
  if (!ok) return -1;
  (void)mdblistciclo_remover_playback(escopo, ids, season, episode);
  return 0;
}

int mdblistacoes_avaliar(const MbaEscopo *escopo, MdbTrackTipo tipo,
                         const MdbIds *ids, int season, int episode,
                         long epTmdb, long epTvdb, double rating,
                         const char *ratedAt) {
  if (!escopo || !temAlgumId(ids)) return -1;
  if (tipo == MDBT_EPISODE && (season < 0 || episode <= 0) && epTmdb <= 0 && epTvdb <= 0)
    return -1;
  int remover = (!isfinite(rating) || rating <= 0.0);
  if (!remover && rating > 10.0) return -1;

  Jsw w;
  jsw_iniciar(&w);
  jsw_obj_ini(&w);
  if (tipo == MDBT_MOVIE) {
    jsw_chave(&w, "movies");
    jsw_arr_ini(&w);
    jsw_obj_ini(&w);
    escreverIds(&w, ids);
    if (!remover) {
      char rbuf[32];
      snprintf(rbuf, sizeof rbuf, "%.2f", rating);
      jsw_chave(&w, "rating");
      jsw_bruto(&w, rbuf);
    }
    jsw_obj_fim(&w);
    jsw_arr_fim(&w);
  } else if (tipo == MDBT_EPISODE && (epTmdb > 0 || epTvdb > 0)) {
    jsw_chave(&w, "episodes");
    jsw_arr_ini(&w);
    jsw_obj_ini(&w);
    jsw_chave(&w, "ids");
    jsw_obj_ini(&w);
    if (epTmdb > 0) jsw_ci(&w, "tmdb", epTmdb);
    if (epTvdb > 0) jsw_ci(&w, "tvdb", epTvdb);
    jsw_obj_fim(&w);
    if (!remover) {
      char rbuf[32];
      snprintf(rbuf, sizeof rbuf, "%.2f", rating);
      jsw_chave(&w, "rating");
      jsw_bruto(&w, rbuf);
    }
    jsw_obj_fim(&w);
    jsw_arr_fim(&w);
  } else if (tipo == MDBT_EPISODE) {
    jsw_chave(&w, "shows");
    jsw_arr_ini(&w);
    jsw_obj_ini(&w);
    escreverIds(&w, ids);
    jsw_chave(&w, "seasons");
    jsw_arr_ini(&w);
    jsw_obj_ini(&w);
    jsw_ci(&w, "number", season);
    jsw_chave(&w, "episodes");
    jsw_arr_ini(&w);
    jsw_obj_ini(&w);
    jsw_ci(&w, "number", episode);
    if (!remover) {
      char rbuf[32];
      snprintf(rbuf, sizeof rbuf, "%.2f", rating);
      jsw_chave(&w, "rating");
      jsw_bruto(&w, rbuf);
    }
    jsw_obj_fim(&w);
    jsw_arr_fim(&w);
    jsw_obj_fim(&w);
    jsw_arr_fim(&w);
    jsw_obj_fim(&w);
    jsw_arr_fim(&w);
  } else {
    jsw_chave(&w, "shows");
    jsw_arr_ini(&w);
    jsw_obj_ini(&w);
    escreverIds(&w, ids);
    if (!remover) {
      char rbuf[32];
      snprintf(rbuf, sizeof rbuf, "%.2f", rating);
      jsw_chave(&w, "rating");
      jsw_bruto(&w, rbuf);
    }
    jsw_obj_fim(&w);
    jsw_arr_fim(&w);
  }
  jsw_obj_fim(&w);
  const char *body = jsw_texto_final(&w);
  if (w.erro || !body) { jsw_livre(&w); return -1; }

  int status = 0;
  char *resp = mdblistrede_postar(escopo,
                                  remover ? "/sync/ratings/remove" : "/sync/ratings",
                                  NULL, body, &status);
  jsw_livre(&w);
  if (status < 200 || status >= 300 || !resp) {
    free(resp);
    return -1;
  }
  int falhas = contarFalhasNota(resp);
  free(resp);
  if (falhas > 0) {
    mdblistciclo_invalidar_balde(escopo, 0, 0, 1);
    return 0;
  }
  MdbSyncNota nota;
  memset(&nota, 0, sizeof nota);
  nota.tipo = tipo;
  nota.ids = *ids;
  nota.season = (tipo == MDBT_EPISODE || tipo == MDBT_SEASON) ? season : -1;
  nota.episode = tipo == MDBT_EPISODE ? episode : -1;
  nota.epTmdb = epTmdb;
  nota.epTvdb = epTvdb;
  nota.nota = remover ? 0.0 : rating;
  if (ratedAt && *ratedAt) {
    snprintf(nota.ratedAt, sizeof nota.ratedAt, "%s", ratedAt);
  } else {
    formatarIsoUtc((long long)time(NULL) * 1000LL, nota.ratedAt, sizeof nota.ratedAt);
  }
  (void)mdblistciclo_aplicar_nota(escopo, &nota, remover);
  return 1;
}

static int montarCorpoHistorico(const MdbAlvo *lote, int n, int remove,
                                long long agoraMs, Jsw *w) {
  int i, temMovies = 0, temEpisodes = 0, temShows = 0;
  jsw_iniciar(w);
  for (i = 0; i < n; i++) {
    if (!temAlgumId(&lote[i].ids)) return 0;
    // Serie inteira (writeHistory com season/episode nulos) divide com os
    // episodios o MESMO grupo shows do web; filme segue em movies.
    if (!lote[i].episodio && lote[i].serie) temShows = 1;
    else if (!lote[i].episodio) temMovies = 1;
    else if (lote[i].epTmdb > 0 || lote[i].epTvdb > 0) temEpisodes = 1;
    else temShows = 1;
  }
  jsw_obj_ini(w);
  if (temMovies) {
    jsw_chave(w, "movies");
    jsw_arr_ini(w);
    for (i = 0; i < n; i++) {
      if (lote[i].episodio) continue;
      jsw_obj_ini(w);
      escreverIds(w, &lote[i].ids);
      if (!remove) {
        char ts[32];
        formatarIsoUtc(lote[i].watchedAtMs > 0 ? lote[i].watchedAtMs : agoraMs, ts, sizeof ts);
        jsw_cs(w, "watched_at", ts);
      }
      jsw_obj_fim(w);
    }
    jsw_arr_fim(w);
  }
  if (temEpisodes) {
    jsw_chave(w, "episodes");
    jsw_arr_ini(w);
    for (i = 0; i < n; i++) {
      if (!lote[i].episodio || (lote[i].epTmdb <= 0 && lote[i].epTvdb <= 0)) continue;
      jsw_obj_ini(w);
      jsw_chave(w, "ids");
      jsw_obj_ini(w);
      if (lote[i].epTmdb > 0) jsw_ci(w, "tmdb", lote[i].epTmdb);
      if (lote[i].epTvdb > 0) jsw_ci(w, "tvdb", lote[i].epTvdb);
      jsw_obj_fim(w);
      if (!remove) {
        char ts[32];
        formatarIsoUtc(lote[i].watchedAtMs > 0 ? lote[i].watchedAtMs : agoraMs, ts, sizeof ts);
        jsw_cs(w, "watched_at", ts);
      }
      jsw_obj_fim(w);
    }
    jsw_arr_fim(w);
  }
  if (temShows) {
    jsw_chave(w, "shows");
    jsw_arr_ini(w);
    for (i = 0; i < n; i++) {
      // Filmes ficam no grupo movies; episodios com id direto, no episodes.
      if ((!lote[i].episodio && !lote[i].serie) || lote[i].epTmdb > 0 || lote[i].epTvdb > 0)
        continue;
      jsw_obj_ini(w);
      escreverIds(w, &lote[i].ids);
      if (lote[i].episodio) {
        jsw_chave(w, "seasons");
        jsw_arr_ini(w);
        jsw_obj_ini(w);
        jsw_ci(w, "number", lote[i].season);
        jsw_chave(w, "episodes");
        jsw_arr_ini(w);
        jsw_obj_ini(w);
        jsw_ci(w, "number", lote[i].episode);
        if (!remove) {
          char ts[32];
          formatarIsoUtc(lote[i].watchedAtMs > 0 ? lote[i].watchedAtMs : agoraMs, ts, sizeof ts);
          jsw_cs(w, "watched_at", ts);
        }
        jsw_obj_fim(w);
        jsw_arr_fim(w);
        jsw_obj_fim(w);
        jsw_arr_fim(w);
      } else if (!remove) {
        // Serie inteira: so a linha do show com watched_at (o web manda
        // {ids, watched_at} sem seasons no mdbMutationTarget wholeSeries).
        char ts[32];
        formatarIsoUtc(lote[i].watchedAtMs > 0 ? lote[i].watchedAtMs : agoraMs, ts, sizeof ts);
        jsw_cs(w, "watched_at", ts);
      }
      jsw_obj_fim(w);
    }
    jsw_arr_fim(w);
  }
  jsw_obj_fim(w);
  return !w->erro && jsw_texto_final(w) != NULL;
}

int mdblistacoes_historico(const MbaEscopo *escopo, const MdbAlvo *alvos,
                           int nAlvos, int remove, long long agoraMs) {
  if (!escopo || !alvos || nAlvos <= 0) return -1;
  if (agoraMs <= 0) agoraMs = (long long)time(NULL) * 1000LL;
  for (int offset = 0; offset < nAlvos; offset += 100) {
    int n = nAlvos - offset;
    if (n > 100) n = 100;
    const MdbAlvo *lote = alvos + offset;
    Jsw w;
    if (!montarCorpoHistorico(lote, n, remove, agoraMs, &w)) {
      jsw_livre(&w);
      mdblistciclo_invalidar_balde(escopo, 1, 0, 0);
      return -1;
    }
    int status = 0;
    char *resp = mdblistrede_postar(escopo,
                                    remove ? "/sync/watched/remove" : "/sync/watched",
                                    remove ? NULL : "report_added=true",
                                    jsw_texto_final(&w), &status);
    jsw_livre(&w);
    if (status < 200 || status >= 300 || !resp) {
      free(resp);
      mdblistciclo_invalidar_balde(escopo, 1, 0, 0);
      return -1;
    }
    MdbAlvo conf[100];
    int nConf = 0, completo = 0, precisaSnapshot = 0;
    int rc = mdbrecibo_decodificar(resp, lote, n, remove, conf, 100, &nConf,
                                   &completo, &precisaSnapshot);
    free(resp);
    if (rc < 0) {
      mdblistciclo_invalidar_balde(escopo, 1, 0, 0);
      return -1;
    }
    (void)mdblistciclo_aplicar_historico(escopo, lote, n, conf, nConf,
                                         remove, completo, precisaSnapshot);
    if (!completo) return -2;
  }
  return 0;
}
