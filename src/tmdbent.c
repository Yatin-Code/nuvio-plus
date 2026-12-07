// Ver tmdbent.h. Tudo aqui e opt-in do pacote Nuvio: sem NV_TPK_NUVIO_HOME o
// arquivo compila vazio e o detalhe segue com a pasta de uma fonte so.
#ifdef NV_TPK_NUVIO_HOME

#include "tmdbent.h"
#include "idioma.h"
#include <stdio.h>
#include <string.h>
#include <time.h>

// A ordem das fileiras e a de ENTITY_RAIL_TYPES no app oficial.
typedef enum { ENT_POPULAR, ENT_TOP, ENT_RECENT, ENT_N } TmdbEntRail;

static void dataDeHoje(char *dst, size_t n) {
  time_t t = time(NULL);
  struct tm tmv;
  if (!dst || !n) return;
  dst[0] = 0;
  if (localtime_r(&t, &tmv) && strftime(dst, n, "%Y-%m-%d", &tmv) > 0) return;
  // Sem relogio local nao ha como recortar "ja saiu": o teto deixa a
  // fileira recente completa em vez de esvazia-la.
  snprintf(dst, n, "9999-12-31");
}

static const char *rotuloFileira(TmdbEntRail rail) {
  if (rail == ENT_TOP) return i18n("Mais bem avaliados");
  if (rail == ENT_RECENT) return i18n("Recentes");
  return i18n("Populares");
}

static const char *ordenarFileira(TmdbEntRail rail, int tv) {
  if (rail == ENT_TOP) return "vote_average.desc";
  if (rail == ENT_RECENT) return tv ? "first_air_date.desc" : "primary_release_date.desc";
  return "popularity.desc";
}

// Uma fonte = uma fileira. O carregador do vertudo traduz estes campos no
// /discover do TMDB (descoberta.c, tmdbMontarUrl/tmdbFiltros); nao ha um
// segundo contrato para manter em paralelo.
static void montarFonte(ColSource *s, long tmdbId, int rede, int tv,
                        TmdbEntRail rail, const char *hoje) {
  memset(s, 0, sizeof *s);
  snprintf(s->prov, sizeof s->prov, "tmdb");
  snprintf(s->tmdbTipo, sizeof s->tmdbTipo, "%s", rede ? "NETWORK" : "COMPANY");
  s->tmdbId = tmdbId;
  snprintf(s->midia, sizeof s->midia, "%s", tv ? "TV" : "MOVIE");
  snprintf(s->type, sizeof s->type, "%s", tv ? "series" : "movie");
  snprintf(s->title, sizeof s->title, "%s", rotuloFileira(rail));
  snprintf(s->ordenar, sizeof s->ordenar, "%s", ordenarFileira(rail, tv));
  if (rail == ENT_TOP) {
    // O piso do app oficial (TOP_RATED_VOTE_COUNT_FLOOR). tmdbFiltros le os
    // valores como texto, por isso o numero vai entre aspas.
    snprintf(s->filtros, sizeof s->filtros, "{\"voteCountGte\":\"200\"}");
  } else if (rail == ENT_RECENT && !rede) {
    // A serie/rede ja ganha first_air_date.lte no montador do discover; aqui
    // o filtro vale tambem para filme (release_date.lte) e para a serie de
    // uma produtora, que nao passa por aquele ramo. Evita repetir o
    // parametro na URL de rede.
    snprintf(s->filtros, sizeof s->filtros,
             "{\"releaseDateLte\":\"%s\"}", hoje);
  }
}

static void montarGrupo(ColSource *fontes, int *n,
                        long tmdbId, int rede, int tv, const char *hoje) {
  for (int r = 0; r < ENT_N; r++)
    montarFonte(&fontes[(*n)++], tmdbId, rede, tv, (TmdbEntRail)r, hoje);
}

int tmdbent_montar(const char *nome, long tmdbId, int rede, const char *midia,
                   const char *logo, ColFolder *pasta, ColSource *fontes) {
  int n = 0;
  char hoje[16];
  int tvPrimeiro;
  if (!pasta || !fontes || tmdbId <= 0) return 0;

  memset(pasta, 0, sizeof *pasta);
  memset(fontes, 0, sizeof(ColSource) * NV_TMDBENT_MAX);
  dataDeHoje(hoje, sizeof hoje);

  snprintf(pasta->title, sizeof pasta->title, "%s",
           nome && nome[0] ? nome : "TMDB");
  snprintf(pasta->id, sizeof pasta->id, "tmdb-%s-%ld",
           rede ? "network" : "company", tmdbId);
  snprintf(pasta->group, sizeof pasta->group, "%s",
           rede ? "Networks" : "Studios");
  if (logo) snprintf(pasta->logo, sizeof pasta->logo, "%s", logo);
  pasta->sources = fontes;
  pasta->editorial = 0;

  // buildEntityMediaOrder do app oficial: rede so tem serie; produtora abre
  // pelo tipo da obra de origem e depois o outro. Assim uma produtora aberta
  // de um filme comeca em Filmes, e a mesma produtora aberta de uma serie
  // comeca em Series.
  tvPrimeiro = midia && !strcmp(midia, "TV");
  if (rede) {
    montarGrupo(fontes, &n, tmdbId, 1, 1, hoje);
  } else if (tvPrimeiro) {
    montarGrupo(fontes, &n, tmdbId, 0, 1, hoje);
    montarGrupo(fontes, &n, tmdbId, 0, 0, hoje);
  } else {
    montarGrupo(fontes, &n, tmdbId, 0, 0, hoje);
    montarGrupo(fontes, &n, tmdbId, 0, 1, hoje);
  }
  pasta->nSources = n;
  return n;
}

#endif
