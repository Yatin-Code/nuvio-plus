// O leitor de Continuar assistindo da fonte MDBList — ver mdblistcw.h.
//
// A ordem e a do deduplicateInProgress do web: filtra ocultas/superadas,
// ordena pelo carimbo (mais novo primeiro) e entao escolhe UMA pausa por
// titulo. Os portoes da fileira (minimo/concluido) correm DEPOIS da escolha,
// sobre a pausa mais nova: se ela cai, a obra sai da fileira — a pausa velha
// nao reaparece ao lado do "a seguir" de verdade.
#include "mdblistcw.h"

#include <stdlib.h>
#include <string.h>

#include "ajustes.h"
#include "mdblistciclo.h"

// A chave de obra: o contentId do web (mdbListTrackingCodec.js) — imdb
// primeiro, senao o primeiro alias na ordem tmdb/tvdb/trakt/mdblist. Apos a
// normalizacao as linhas da mesma obra trazem o MESMO conjunto de ids, entao
// esta chave agrupa as pausas de uma serie inteira. O teto de 44 bytes prove
// a composicao "obra:S:E" abaixo (44+1+4+1+4 < imdb[64]); uma chave mdblist
// maior que isso e ids opaco fora do padrao e trunca, como em todo o app.
#define MDBCW_OBRA_MAX 44

static void chaveObra(const MdbIds *ids, char *dst, unsigned tam) {
  if (ids->imdb[0]) { snprintf(dst, tam, "%s", ids->imdb); return; }
  if (ids->tmdb > 0) { snprintf(dst, tam, "tmdb:%ld", ids->tmdb); return; }
  if (ids->tvdb > 0) { snprintf(dst, tam, "tvdb:%ld", ids->tvdb); return; }
  if (ids->trakt > 0) { snprintf(dst, tam, "trakt:%ld", ids->trakt); return; }
  snprintf(dst, tam, "%s", ids->mdblist);
}

// UMA pausa vira UM CatItem, no formato que trakt_continuar entrega: imdb
// composto "obra:S:E" em serie, tipo, progresso inteiro e o carimbo da pausa
// (retomadoMs — o mesmo campo que o Trakt preenche com paused_at). Devolve 0
// quando a pausa nao vira cartao (sem id, fora dos portoes da fileira).
static int linhaParaCartao(const MdbTrackLinha *l, CatItem *d) {
  char obra[MDBCW_OBRA_MAX];
  int serie;
  memset(d, 0, sizeof *d);
  chaveObra(&l->ids, obra, sizeof obra);
  if (!obra[0]) return 0;
  serie = l->tipo != MDBT_MOVIE;
  d->progresso = (int)l->progress;
  // Portoes da fileira nativa (os mesmos que trakt_continuar aplica). A pausa
  // de provedor no web nunca "completa" pelo percentual; aqui o Concluido do
  // usuario governa a fileira inteira — divergencia assumida, ver mdblistcw.h.
  if (d->progresso < ajustes_cw_minimo() || d->progresso >= ajustes_cw_concluido()) return 0;
  snprintf(d->titulo, sizeof d->titulo, "%s", l->title);
  d->tmdb = l->ids.tmdb;
  d->retomadoMs = l->updatedAtMs;
  if (serie) {
    // Coordenadas fora de 0..9999 sao lixo do decodificador; caem no 1 do
    // Trakt (mesma reserva de trakt_continuar) e cabem na composicao.
    int t = l->season, e = l->episode;
    if (t < 0 || t > 9999) t = 1;
    if (e <= 0 || e > 9999) e = 1;
    snprintf(d->tipo, sizeof d->tipo, "series");
    d->temporada = t;
    d->episodio = e;
    snprintf(d->imdb, sizeof d->imdb, "%s:%d:%d", obra, t, e);
  } else {
    snprintf(d->tipo, sizeof d->tipo, "movie");
    snprintf(d->imdb, sizeof d->imdb, "%s", obra);
  }
  return 1;
}

// Insercao estavel pelo carimbo, mais novo primeiro (empate: fica como veio,
// como o sort estavel do JS).
static void ordenaLinhas(MdbTrackLinha *v, int n) {
  int i;
  for (i = 1; i < n; i++) {
    MdbTrackLinha x = v[i];
    int k = i;
    while (k > 0 && v[k - 1].updatedAtMs < x.updatedAtMs) { v[k] = v[k - 1]; k--; }
    v[k] = x;
  }
}

int mdblistcw_projetar(const MdbTrackLinha *assistidos, int nAssistidos,
                       const MdbTrackLinha *playback, int nPlayback,
                       const MdbTrackDrop *drops, int nDrops,
                       CatItem *saida, int max) {
  MdbTrackLinha *pausas;
  char (*bases)[64];
  int nPausas, n = 0, nBases = 0, i;
  if (!saida || max <= 0 || nPlayback <= 0) return 0;
  pausas = malloc((size_t)nPlayback * sizeof *pausas);
  bases = malloc((size_t)nPlayback * sizeof *bases);
  if (!pausas || !bases) { free(pausas); free(bases); return -1; }
  // Ocultas por dropped e superadas por historico mais novo saem aqui — o
  // filtro exato do projectMdbTracking (mdbtrack.h).
  nPausas = mdbtrack_projetar_playback(assistidos, nAssistidos, playback, nPlayback,
                                       drops, nDrops, pausas, nPlayback);
  ordenaLinhas(pausas, nPausas);
  for (i = 0; i < nPausas && n < max; i++) {
    CatItem d;
    int k, vista = 0;
    char base[64];
    chaveObra(&pausas[i].ids, base, sizeof base);
    if (!base[0]) continue;
    for (k = 0; k < nBases && !vista; k++)
      if (!strcmp(bases[k], base)) vista = 1;
    if (vista) continue;
    // A obra entra no controle de vistos ANTES do portao: a mais nova dela
    // ja foi escolhida, e caindo no portao nenhuma pausa velha volta.
    snprintf(bases[nBases++], sizeof bases[0], "%s", base);
    if (linhaParaCartao(&pausas[i], &d)) saida[n++] = d;
  }
  free(pausas);
  free(bases);
  return n;
}

int mdblist_continuar(CatItem *saida, int max) {
  MdbTrackLinha *a = NULL, *p = NULL;
  MdbTrackDrop *drops = NULL;
  int nA = 0, nP = 0, nD = 0, n;
  if (!mdblistciclo_retrato_copiar(&a, &nA, &p, &nP, &drops, &nD)) return 0;
  n = mdblistcw_projetar(a, nA, p, nP, drops, nD, saida, max);
  free(a); free(p); free(drops);
  return n < 0 ? 0 : n;
}
