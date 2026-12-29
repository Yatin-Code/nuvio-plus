// Saved-library status values shared by local storage and the account journal.
#ifndef NV_LIBSTATUS_H
#define NV_LIBSTATUS_H
#include <ctype.h>
#include <limits.h>
#include <math.h>
#include <string.h>
enum { SALVOS_PLANEJADO = 1, SALVOS_ASSISTINDO, SALVOS_PAUSADO,
       SALVOS_CONCLUIDO, SALVOS_ABANDONADO };
static inline const char *libstatus_nome(int status) {
  switch (status) {
    case SALVOS_PLANEJADO: return "plantowatch";
    case SALVOS_ASSISTINDO: return "watching";
    case SALVOS_PAUSADO: return "hold";
    case SALVOS_CONCLUIDO: return "completed";
    case SALVOS_ABANDONADO: return "dropped";
    default: return NULL;
  }
}
static inline int libstatus_normalizar_token(const char *s, char *out, unsigned cap) {
  unsigned n = 0;
  if (!out || !cap) return 0;
  out[0] = 0;
  if (!s) return 0;
  while (isspace((unsigned char)*s)) s++;
  while (*s && !isspace((unsigned char)*s)) {
    if (n + 1 >= cap) return 0;
    out[n++] = (char)tolower((unsigned char)*s++);
  }
  while (isspace((unsigned char)*s)) s++;
  if (*s) return 0;
  out[n] = 0;
  return (int)n;
}
static inline int libstatus_ler(const char *s) {
  char b[16];
  if (!libstatus_normalizar_token(s, b, sizeof b)) return 0;
  for (int i = SALVOS_PLANEJADO; i <= SALVOS_ABANDONADO; i++)
    if (!strcmp(b, libstatus_nome(i))) return i;
  return 0;
}
static inline int libstatus_eh_serie(const char *tipo) {
  char b[16];
  if (!libstatus_normalizar_token(tipo, b, sizeof b)) return 0;
  return !strcmp(b, "series") || !strcmp(b, "tv") || !strcmp(b, "show") ||
         !strcmp(b, "tvshow") || !strcmp(b, "anime");
}
static inline int libstatus_eh_filme(const char *tipo) {
  char b[16];
  if (!libstatus_normalizar_token(tipo, b, sizeof b)) return 0;
  return !strcmp(b, "movie");
}
// Matches normalized content type. Empty/NULL on either side returns 1 so
// legacy callers that omit contentType stay compatible; explicit mismatch fails.
static inline int libstatus_tipo_igual(const char *a, const char *b) {
  char ka[16], kb[16];
  int na = libstatus_normalizar_token(a, ka, sizeof ka);
  int nb = libstatus_normalizar_token(b, kb, sizeof kb);
  if (!na || !nb) return 1;
  return !strcmp(ka, kb);
}
// Mirrors core/library/libraryStatusRules.js + domain/model/watchProgress.js.
typedef struct {
  long long ultimoConcluidoMs;
  long long ultimoJogadoMs;
  int serieTotalmenteVista;
} LibStatusAtividade;
static inline void libstatus_prog_classificar(double posSeg, double durSeg,
                                              int progressPct,
                                              int ehProviderPlayback,
                                              int ehMdbListRemoto,
                                              int *concluido, int *emAndamento) {
  double frac = 0.0;
  int iniciado = (isfinite(posSeg) && posSeg > 0.0) || progressPct > 0;
  int done = 0;
  if (isfinite(posSeg) && isfinite(durSeg) && posSeg > 0.0 && durSeg > 0.0) {
    frac = posSeg / durSeg;
    if (frac > 1.0) frac = 1.0;
  } else if (progressPct > 0) {
    frac = (double)progressPct / 100.0;
    if (frac > 1.0) frac = 1.0;
  }
  if (!ehProviderPlayback && frac >= (ehMdbListRemoto ? 0.8 : 0.9)) done = 1;
  if (concluido) *concluido = done;
  if (emAndamento) *emAndamento = (!done && iniciado) ? 1 : 0;
}
static inline int libstatus_auto_mudar(const char *tipo, int statusAtual,
                                       long long statusMsAtual,
                                       const LibStatusAtividade *at,
                                       long long *novoMsOut) {
  int ehFilme, ehSerie, target, efetivo;
  long long lastDone, lastPlay, lastAct, curMs, nextMs;
  if (!at) return 0;
  ehFilme = libstatus_eh_filme(tipo);
  ehSerie = libstatus_eh_serie(tipo);
  if (!ehFilme && !ehSerie) return 0;
  lastDone = at->ultimoConcluidoMs > 0 ? at->ultimoConcluidoMs : 0;
  lastPlay = at->ultimoJogadoMs > 0 ? at->ultimoJogadoMs : 0;
  lastAct = lastDone > lastPlay ? lastDone : lastPlay;
  if (lastAct <= 0) return 0;
  target = ehFilme ? (lastDone >= lastPlay ? SALVOS_CONCLUIDO : 0)
                   : (at->serieTotalmenteVista ? SALVOS_CONCLUIDO : SALVOS_ASSISTINDO);
  efetivo = libstatus_nome(statusAtual) ? statusAtual : SALVOS_PLANEJADO;
  if (!target || target == efetivo) return 0;
  curMs = statusMsAtual > 0 ? statusMsAtual : 0;
  if (lastAct > curMs) {
    nextMs = lastAct;
  } else if (lastAct == curMs && efetivo == SALVOS_ASSISTINDO &&
             target == SALVOS_CONCLUIDO && lastAct < LLONG_MAX) {
    nextMs = lastAct + 1;
  } else {
    return 0;
  }
  if (novoMsOut) *novoMsOut = nextMs;
  return target;
}
static inline int libstatus_status_inicial(const char *tipo,
                                           const LibStatusAtividade *at) {
  long long ms = 0;
  int st = libstatus_auto_mudar(tipo, 0, 0, at, &ms);
  return st ? st : SALVOS_PLANEJADO;
}
#endif
