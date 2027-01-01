// MDBList v2 scrobble client. See mdblistscrobble.h.
#include "mdblistscrobble.h"
#include "mdblistciclo.h"
#include "mdblistrede.h"
#include "mdbmapea.h"
#include "traktscrobble.h"
#include "ajustes.h"
#include "js.h"
#include "jsw.h"
#include "perfisessao.h"
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifndef NV_VERSAO
#define NV_VERSAO "dev"
#endif

extern int ajustes_mdblist_threshold(void) NV_PERFIL_OPCIONAL;

static double clampProgress(double p) {
  if (p < 0.0) return 0.0;
  if (p > 100.0) return 100.0;
  return p;
}

static double floor2(double p) {
  return floor(clampProgress(p) * 100.0) / 100.0;
}

static const char *acaoNome(MdbScrAcao acao) {
  return acao == MDBSCR_START ? "start" : acao == MDBSCR_PAUSE ? "pause" : "stop";
}

int mdblistscrobble_corpo(const MdbScrAlvo *alvo, const char *appVersion,
                          char *out, size_t cap) {
  if (!alvo || !out || cap < 32) return 0;
  if (alvo->tipo != MDBT_MOVIE && alvo->tipo != MDBT_EPISODE) return 0;
  if (alvo->tipo == MDBT_EPISODE && (alvo->season < 0 || alvo->episode <= 0)) return 0;
  if (!isfinite(alvo->progressPercent)) return 0;
  if (!alvo->ids.imdb[0] && alvo->ids.tmdb <= 0 && alvo->ids.tvdb <= 0 &&
      alvo->ids.trakt <= 0 && !alvo->ids.mdblist[0]) return 0;

  Jsw w;
  jsw_iniciar(&w);
  jsw_obj_ini(&w);
  jsw_chave(&w, alvo->tipo == MDBT_MOVIE ? "movie" : "show");
  jsw_obj_ini(&w);
  jsw_chave(&w, "ids");
  jsw_obj_ini(&w);
  if (alvo->ids.imdb[0]) jsw_cs(&w, "imdb", alvo->ids.imdb);
  if (alvo->ids.tmdb > 0) jsw_ci(&w, "tmdb", alvo->ids.tmdb);
  if (alvo->ids.tvdb > 0) jsw_ci(&w, "tvdb", alvo->ids.tvdb);
  if (alvo->ids.trakt > 0) jsw_ci(&w, "trakt", alvo->ids.trakt);
  if (alvo->ids.mdblist[0]) jsw_cs(&w, "mdblist", alvo->ids.mdblist);
  jsw_obj_fim(&w);
  if (alvo->tipo == MDBT_EPISODE) {
    jsw_ci(&w, "season", alvo->season);
    jsw_ci(&w, "episode", alvo->episode);
  }
  jsw_obj_fim(&w);
  {
    char pbuf[32];
    snprintf(pbuf, sizeof pbuf, "%.2f", floor2(alvo->progressPercent));
    // Strip trailing zeros only when harmless? Keep exact valid JSON number.
    jsw_chave(&w, "progress");
    jsw_bruto(&w, pbuf);
  }
  jsw_cs(&w, "app_name", "NuvioTV");
  jsw_cs(&w, "app_version", (appVersion && *appVersion) ? appVersion : "dev");
  jsw_obj_fim(&w);
  const char *s = jsw_texto_final(&w);
  int ok = !w.erro && s && strlen(s) < cap;
  if (ok) memcpy(out, s, strlen(s) + 1);
  jsw_livre(&w);
  return ok;
}

static int parseStrictPct(const char *raw, double *out) {
  if (!raw || !*raw) return 0;
  const char *p = raw;
  char *end = NULL;
  if (*p == '"') {
    char buf[64];
    if (!js_cadeia(p, buf, sizeof buf)) return 0;
    const char *q = buf;
    while (*q && isspace((unsigned char)*q)) q++;
    if (!*q) return 0;
    double v = strtod(q, &end);
    while (end && *end && isspace((unsigned char)*end)) end++;
    if (!end || *end || !isfinite(v) || v < 0.0 || v > 100.0) return 0;
    *out = v;
    return 1;
  }
  double v = strtod(p, &end);
  if (!end || end == p || *end || !isfinite(v) || v < 0.0 || v > 100.0) return 0;
  *out = v;
  return 1;
}

// Return pointer to the value of top-level `chave` inside JSON object [obj,fim).
static const char *objValor(const char *obj, const char *fim, const char *chave,
                            const char **valFim) {
  if (!obj || !fim || *obj != '{') return NULL;
  const char *p = obj + 1;
  const char *found = NULL, *foundEnd = NULL;
  while (p < fim) {
    while (p < fim && isspace((unsigned char)*p)) p++;
    if (p >= fim || *p == '}') break;
    if (*p != '"') return NULL;
    char key[64];
    const char *ke = p + 1;
    while (ke < fim) {
      if (*ke == '\\' && ke + 1 < fim) ke += 2;
      else if (*ke == '"') { ke++; break; }
      else ke++;
    }
    if (ke > fim || ke == p + 1 || ke[-1] != '"') return NULL;
    int match = 0;
    if ((size_t)(ke - p) < sizeof key) {
      char q[64];
      memcpy(q, p, (size_t)(ke - p));
      q[ke - p] = 0;
      if (js_cadeia_exata(q, key, sizeof key) && !strcmp(key, chave)) match = 1;
    }
    p = ke;
    while (p < fim && isspace((unsigned char)*p)) p++;
    if (p >= fim || *p != ':') return NULL;
    p++;
    while (p < fim && isspace((unsigned char)*p)) p++;
    const char *v = p, *ve = NULL;
    if (p >= fim) return NULL;
    if (*p == '{' || *p == '[') {
      ve = js_fim(p);
      if (!ve || ve > fim) return NULL;
    } else if (*p == '"') {
      ve = p + 1;
      while (ve < fim) {
        if (*ve == '\\' && ve + 1 < fim) ve += 2;
        else if (*ve == '"') { ve++; break; }
        else ve++;
      }
      if (ve > fim || ve[-1] != '"') return NULL;
    } else {
      ve = p;
      while (ve < fim && !strchr(",}] \r\n\t", *ve)) ve++;
      if (ve == v) return NULL;
    }
    if (match) { found = v; foundEnd = ve; }
    p = ve;
    while (p < fim && isspace((unsigned char)*p)) p++;
    if (p < fim && *p == ',') { p++; continue; }
    if (p < fim && *p == '}') break;
    return NULL;
  }
  if (valFim) *valFim = foundEnd;
  return found;
}

static void lerIdsObj(const char *obj, const char *fim, MdbIds *out) {
  memset(out, 0, sizeof *out);
  const char *idsFim = NULL;
  const char *idsObj = objValor(obj, fim, "ids", &idsFim);
  if (!idsObj || *idsObj != '{' || !idsFim || idsFim > fim) return;
  js_texto(idsObj, idsFim, "imdb", out->imdb, sizeof out->imdb);
  long v = (long)js_num(idsObj, idsFim, "tmdb", 0);
  if (v > 0) out->tmdb = v;
  v = (long)js_num(idsObj, idsFim, "tvdb", 0);
  if (v > 0) out->tvdb = v;
  v = (long)js_num(idsObj, idsFim, "trakt", 0);
  if (v > 0) out->trakt = v;
  js_texto(idsObj, idsFim, "mdblist", out->mdblist, sizeof out->mdblist);
}

static int lerIntEstrito(const char *obj, const char *fim, const char *chave,
                         int *presente, int *valor) {
  char bruto[32];
  *presente = 0;
  if (!js_bruto(obj, fim, chave, bruto, sizeof bruto)) return 1;
  if (!strcmp(bruto, "null")) return 1;
  char *end = NULL;
  long n = strtol(bruto, &end, 10);
  if (!end || end == bruto || *end || n < INT_MIN || n > INT_MAX) return 0;
  *presente = 1;
  *valor = (int)n;
  return 1;
}

static void mergeIds(const MdbIds *preferred, const MdbIds *fallback, MdbIds *out) {
  *out = *fallback;
  if (preferred->imdb[0]) snprintf(out->imdb, sizeof out->imdb, "%s", preferred->imdb);
  if (preferred->tmdb > 0) out->tmdb = preferred->tmdb;
  if (preferred->tvdb > 0) out->tvdb = preferred->tvdb;
  if (preferred->trakt > 0) out->trakt = preferred->trakt;
  if (preferred->mdblist[0]) snprintf(out->mdblist, sizeof out->mdblist, "%s", preferred->mdblist);
}

int mdblistscrobble_validar_recibo(const char *json, int status, MdbScrAcao acao,
                                   const MdbScrAlvo *alvo, int minProgress,
                                   long long fallbackMs, MdbScrResultado *out) {
  if (!alvo || !out) return -1;
  memset(out, 0, sizeof *out);
  out->mergedIds = alvo->ids;
  out->updatedAtMs = fallbackMs;

  // MDBList answers a repeated stop within 24 hours with 409: already recorded.
  if (status == 409 && acao == MDBSCR_STOP) {
    out->progress = clampProgress(alvo->progressPercent);
    out->watched = 1;
    return 0;
  }
  if (status < 200 || status >= 300 || !json || !*json) return -1;

  const char *p = json;
  while (*p && isspace((unsigned char)*p)) p++;
  if (*p != '{') return -1;
  const char *fim = js_fim(p);
  if (!fim || fim <= p || fim[-1] != '}') return -1;
  for (const char *q = fim; *q; q++) if (!isspace((unsigned char)*q)) return -1;

  char act[32];
  if (!js_texto(p, fim, "action", act, sizeof act)) return -1;
  if (acao == MDBSCR_START) {
    if (strcmp(act, "start")) return -1;
  } else {
    if (strcmp(act, "pause") && strcmp(act, "stop") &&
        strcmp(act, "scrobble") && strcmp(act, "skip")) return -1;
  }

  char pbuf[64];
  double progress = 0.0;
  if (!js_bruto(p, fim, "progress", pbuf, sizeof pbuf) || !parseStrictPct(pbuf, &progress))
    return -1;
  out->progress = progress;

  // Optional episode validation (top-level only).
  const char *epFim = NULL;
  const char *epObj = objValor(p, fim, "episode", &epFim);
  if (epObj && *epObj == '{' && epFim && epFim <= fim) {
    int hasS = 0, sVal = 0, hasE = 0, eVal = 0;
    if (!lerIntEstrito(epObj, epFim, "season", &hasS, &sVal)) return -1;
    if (hasS && sVal != alvo->season) return -1;
    if (!lerIntEstrito(epObj, epFim, "number", &hasE, &eVal)) return -1;
    if (!hasE && !lerIntEstrito(epObj, epFim, "episode", &hasE, &eVal)) return -1;
    if (hasE && eVal != alvo->episode) return -1;
  }

  // Optional parent validation: movie for movies, show or episode.show for episodes.
  const char *parent = NULL, *parentFim = NULL;
  if (alvo->tipo == MDBT_MOVIE) {
    parent = objValor(p, fim, "movie", &parentFim);
  } else {
    parent = objValor(p, fim, "show", &parentFim);
    if ((!parent || *parent != '{') && epObj && epFim)
      parent = objValor(epObj, epFim, "show", &parentFim);
  }
  if (parent && *parent == '{' && parentFim && parentFim <= fim) {
    MdbIds rIds;
    lerIdsObj(parent, parentFim, &rIds);
    if (!mdbrecibo_casa(&rIds, &alvo->ids) && !mdbrecibo_compativel(&rIds, &alvo->ids))
      return -1;
    mergeIds(&rIds, &alvo->ids, &out->mergedIds);
  }

  if (!strcmp(act, "skip")) {
    out->skip = 1;
    return 0;
  }

  // Timestamp resolution: watched_at ?? paused_at ?? (start ? started_at : null) ?? fallbackMs
  char ts[64] = "";
  long long parsed = 0;
  if (js_texto(p, fim, "watched_at", ts, sizeof ts) && ts[0]) parsed = mdbrecibo_tempo(ts);
  if (!parsed && js_texto(p, fim, "paused_at", ts, sizeof ts) && ts[0]) parsed = mdbrecibo_tempo(ts);
  if (!parsed && acao == MDBSCR_START &&
      js_texto(p, fim, "started_at", ts, sizeof ts) && ts[0]) parsed = mdbrecibo_tempo(ts);
  out->updatedAtMs = parsed ? parsed : fallbackMs;

  out->watched = !strcmp(act, "scrobble") ||
                 (strcmp(act, "pause") && strcmp(act, "start") &&
                  acao != MDBSCR_START && progress >= (double)minProgress);
  return 0;
}

int mdblistscrobble_enviar(const MbaEscopo *escopo, MdbScrAcao acao,
                           const MdbScrAlvo *alvo, double selectedThreshold,
                           long long fallbackMs, MdbScrResultado *out) {
  if (!escopo || !alvo) return -1;
  int minProgress = mdbtrack_completion_threshold(selectedThreshold, alvo->contentEndPercent);
  char path[48], query[48], body[512];
  snprintf(path, sizeof path, "/v2/scrobble/%s", acaoNome(acao));
  snprintf(query, sizeof query, "min_progress=%d", minProgress);
  if (!mdblistscrobble_corpo(alvo, NV_VERSAO, body, sizeof body)) return -1;

  int status = 0;
  char *resp = mdblistrede_postar(escopo, path, query, body, &status);
  MdbScrResultado res;
  int rc = mdblistscrobble_validar_recibo(resp, status, acao, alvo, minProgress, fallbackMs, &res);
  free(resp);
  if (rc < 0) {
    mdblistciclo_invalidar(escopo);
    return -1;
  }
  if (!res.skip) {
    MdbTrackLinha linha;
    memset(&linha, 0, sizeof linha);
    linha.tipo = alvo->tipo;
    linha.ids = res.mergedIds;
    linha.season = alvo->tipo == MDBT_EPISODE ? alvo->season : -1;
    linha.episode = alvo->tipo == MDBT_EPISODE ? alvo->episode : -1;
    linha.progress = res.progress;
    linha.updatedAtMs = res.updatedAtMs;
    mdblistciclo_aplicar_scrobble(escopo, &linha, acao == MDBSCR_START, res.watched, res.updatedAtMs);
  }
  if (out) *out = res;
  return 0;
}

// ------------------------------------------------ serialized background queue

typedef struct {
  MbaEscopo escopo;
  MdbScrAcao acao;
  MdbScrAlvo alvo;
  char id[64];
  double threshold;
  long long ms;
} ScrItem;

#define SCR_FILA_MAX 16
#define SCR_MAX_FALHAS 3
static pthread_mutex_t qTrava = PTHREAD_MUTEX_INITIALIZER;
static ScrItem fila[SCR_FILA_MAX];
static int qIni, qN, qVivo;
static MbaEscopo sessionEscopo;
static char sessionId[64];
static int sessionAtiva;
static int startAtivo;
static int sessionFalhas;

static int mesmoEscopo(const MbaEscopo *a, const MbaEscopo *b) {
  return a->perfil == b->perfil &&
         a->geracao == b->geracao &&
         a->sessao == b->sessao;
}

static int parseEpisode(const char *p, int *season, int *episode) {
  char *end;
  long s, e;
  if (!p || !isdigit((unsigned char)*p)) return 0;
  errno = 0; s = strtol(p, &end, 10);
  if (errno == ERANGE || s < 0 || s > INT_MAX || *end != ':') return 0;
  p = end + 1;
  if (!isdigit((unsigned char)*p)) return 0;
  errno = 0; e = strtol(p, &end, 10);
  if (errno == ERANGE || e <= 0 || e > INT_MAX || *end) return 0;
  *season = (int)s; *episode = (int)e;
  return 1;
}

static int parseId(const char *id, MdbScrAlvo *out) {
  memset(out, 0, sizeof *out);
  out->season = -1;
  out->episode = -1;
  if (!id || !*id) return 0;
  const char *c1 = strchr(id, ':');
  if (!strncmp(id, "tmdb:", 5) && (id[5] == 'm' || id[5] == 't')) {
    const char *number = id + 6;
    char *end = NULL;
    if (!isdigit((unsigned char)*number)) return 0;
    errno = 0;
    long value = strtol(number, &end, 10);
    if (errno == ERANGE || value <= 0) return 0;
    out->ids.tmdb = value;
    if (id[5] == 'm') {
      if (*end) return 0;
      out->tipo = MDBT_MOVIE;
      return 1;
    }
    int season = -1, episode = -1;
    if (*end != ':' || !parseEpisode(end + 1, &season, &episode)) return 0;
    out->tipo = MDBT_EPISODE;
    out->season = season;
    out->episode = episode;
    return 1;
  }
  if (!strncmp(id, "tt", 2)) {
    size_t len = c1 ? (size_t)(c1 - id) : strlen(id);
    if (len < 3 || len >= sizeof out->ids.imdb) return 0;
    for (size_t i = 2; i < len; i++) {
      if (!isdigit((unsigned char)id[i])) return 0;
    }
    memcpy(out->ids.imdb, id, len);
    out->ids.imdb[len] = 0;
    out->tipo = MDBT_MOVIE;
    if (c1) {
      int s = -1, e = -1;
      if (parseEpisode(c1 + 1, &s, &e)) {
        out->tipo = MDBT_EPISODE;
        out->season = s;
        out->episode = e;
      } else {
        return 0;
      }
    }
    return 1;
  }
  return 0;
}

static void *worker(void *arg) {
  (void)arg;
  for (;;) {
    ScrItem it;
    int skip = 0;
    pthread_mutex_lock(&qTrava);
    if (!qN) { qVivo = 0; pthread_mutex_unlock(&qTrava); return NULL; }
    it = fila[qIni];
    qIni = (qIni + 1) % SCR_FILA_MAX;
    qN--;
    int mesmo = sessionAtiva && mesmoEscopo(&sessionEscopo, &it.escopo) && !strcmp(sessionId, it.id);
    if (mesmo && sessionFalhas >= SCR_MAX_FALHAS)
      skip = 1;
    pthread_mutex_unlock(&qTrava);
    if (!skip && mdblistauth_escopo_atual(&it.escopo)) {
      MdbScrAlvo alvo = it.alvo;
      // O player fala a numeracao do add-on; o MDBList le e escreve a do TMDB
      // (mdbListTracking.scrobble resolveToTmdb). O id de sessao segue o do
      // add-on; so as coordenadas do episodio viajam.
      if (alvo.tipo == MDBT_EPISODE && alvo.season > 0 && alvo.episode > 0) {
        EmapaEp fora;
        long tmdbId = 0;
        const char *showId = alvo.ids.imdb[0] ? alvo.ids.imdb : NULL;
        if (mdbmapea_para_provedor(showId, &alvo.ids, alvo.season, alvo.episode,
                                   it.id, NULL, &fora, &tmdbId)) {
          alvo.season = fora.temporada;
          alvo.episode = fora.episodio;
        }
      }
      int rc = mdblistscrobble_enviar(&it.escopo, it.acao, &alvo, it.threshold, it.ms, NULL);
      pthread_mutex_lock(&qTrava);
      if (sessionAtiva && mesmoEscopo(&sessionEscopo, &it.escopo) && !strcmp(sessionId, it.id)) {
        if (rc == 0) sessionFalhas = 0;
        else sessionFalhas++;
      }
      pthread_mutex_unlock(&qTrava);
    }
  }
}

int mdblistscrobble_evento(int evento, const char *id, double posSeg, double durSeg,
                           double contentEndPercent) {
  if (!id || !*id || strlen(id) >= sizeof sessionId) return 0;
  if (!isfinite(posSeg) || !isfinite(durSeg) || durSeg <= 0.0) return 0;
  MdbScrAcao acao;
  if (evento == SCR_EV_TOCANDO) acao = MDBSCR_START;
  else if (evento == SCR_EV_PAUSOU) acao = MDBSCR_PAUSE;
  else if (evento == SCR_EV_SAIU) acao = MDBSCR_STOP;
  else return 0; // SCR_EV_PONTO is not a pause in MDBList scrobble semantics

  MbaEscopo escopo;
  if (!mdblistauth_escopo(&escopo)) return 0;
  MdbScrAlvo alvo;
  if (!parseId(id, &alvo)) return 0;
  alvo.progressPercent = 100.0 * posSeg / durSeg;
  alvo.contentEndPercent = contentEndPercent;

  ScrItem it;
  memset(&it, 0, sizeof it);
  it.escopo = escopo;
  it.acao = acao;
  it.alvo = alvo;
  snprintf(it.id, sizeof it.id, "%s", id);
  it.threshold = ajustes_mdblist_threshold ? (double)ajustes_mdblist_threshold() : 80.0;
  it.ms = (long long)time(NULL) * 1000LL;

  pthread_mutex_lock(&qTrava);
  if (acao == MDBSCR_START) {
    int same = sessionAtiva && mesmoEscopo(&sessionEscopo, &escopo) && !strcmp(sessionId, id);
    if (same && startAtivo) {
      pthread_mutex_unlock(&qTrava);
      return 0;
    }
    if (!same) {
      sessionEscopo = escopo;
      snprintf(sessionId, sizeof sessionId, "%s", id);
      sessionAtiva = 1;
      sessionFalhas = 0;
    } else if (sessionFalhas >= SCR_MAX_FALHAS) {
      pthread_mutex_unlock(&qTrava);
      return 0;
    }
    startAtivo = 1;
  } else {
    int same = sessionAtiva && mesmoEscopo(&sessionEscopo, &escopo) && !strcmp(sessionId, id);
    if (!same) {
      if (acao == MDBSCR_STOP) {
        sessionAtiva = 0;
        startAtivo = 0;
        sessionId[0] = 0;
        sessionFalhas = 0;
      }
      pthread_mutex_unlock(&qTrava);
      return 0;
    }
    startAtivo = 0;
    if (sessionFalhas >= SCR_MAX_FALHAS) {
      if (acao == MDBSCR_STOP) {
        sessionAtiva = 0;
        sessionId[0] = 0;
        sessionFalhas = 0;
      }
      pthread_mutex_unlock(&qTrava);
      return 0;
    }
    if (acao == MDBSCR_STOP) {
      sessionAtiva = 0;
      sessionId[0] = 0;
      sessionFalhas = 0;
    }
  }
  if (qN >= SCR_FILA_MAX) {
    pthread_mutex_unlock(&qTrava);
    return 0;
  }
  fila[(qIni + qN) % SCR_FILA_MAX] = it;
  qN++;
  if (!qVivo) {
    pthread_t th;
    qVivo = 1;
    if (pthread_create(&th, NULL, worker, NULL) == 0) pthread_detach(th);
    else { qVivo = 0; qN--; pthread_mutex_unlock(&qTrava); return 0; }
  }
  pthread_mutex_unlock(&qTrava);
  return 1;
}

int mdblistscrobble_ocioso(void) {
  pthread_mutex_lock(&qTrava);
  int ok = !qVivo && qN == 0;
  pthread_mutex_unlock(&qTrava);
  return ok;
}
