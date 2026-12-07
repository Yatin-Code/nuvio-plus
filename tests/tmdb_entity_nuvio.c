// 21: a pasta sintetica do detalhe para produtora/rede do TMDB. Sem rede e
// sem tela: mede so a montagem que o vertudo consome.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../src/tmdbent.h"

// O modulo so usa i18n() para os rotulos; aqui a chave e o proprio texto.
const char *i18n(const char *s) { return s; }

static int mesmaData(const char *s) {
  for (int i = 0; i < 10; i++) {
    if (i == 4 || i == 7) { if (s[i] != '-') return 0; }
    else if (s[i] < '0' || s[i] > '9') return 0;
  }
  return 1;
}

static void checarFonte(const ColSource *s, long id, const char *tipo,
                        const char *midia, const char *title, const char *ordem) {
  assert(!strcmp(s->prov, "tmdb"));
  assert(!strcmp(s->tmdbTipo, tipo));
  assert(s->tmdbId == id);
  assert(!strcmp(s->midia, midia));
  assert(!strcmp(s->type, !strcmp(midia, "TV") ? "series" : "movie"));
  assert(!strcmp(s->title, title));
  assert(!strcmp(s->ordenar, ordem));
}

int main(void) {
  ColFolder pasta;
  ColSource fontes[NV_TMDBENT_MAX];
  int n;

  // Filme: produz primeiro as fileiras de filme. A ordem das tres e a do app
  // oficial (popular, top rated, recentes).
  n = tmdbent_montar("Sample Studios", 42, 0, "MOVIE",
                     "https://image.tmdb.org/t/p/w185/logo.png",
                     &pasta, fontes);
  assert(n == 6 && pasta.nSources == 6);
  assert(pasta.sources == fontes);
  assert(!strcmp(pasta.title, "Sample Studios"));
  assert(!strcmp(pasta.id, "tmdb-company-42"));
  assert(!strcmp(pasta.group, "Studios"));
  assert(!strcmp(pasta.logo, "https://image.tmdb.org/t/p/w185/logo.png"));
  checarFonte(&fontes[0], 42, "COMPANY", "MOVIE", "Populares", "popularity.desc");
  checarFonte(&fontes[1], 42, "COMPANY", "MOVIE", "Mais bem avaliados", "vote_average.desc");
  checarFonte(&fontes[2], 42, "COMPANY", "MOVIE", "Recentes", "primary_release_date.desc");
  checarFonte(&fontes[3], 42, "COMPANY", "TV", "Populares", "popularity.desc");
  checarFonte(&fontes[4], 42, "COMPANY", "TV", "Mais bem avaliados", "vote_average.desc");
  checarFonte(&fontes[5], 42, "COMPANY", "TV", "Recentes", "first_air_date.desc");
  for (int i = 0; i < n; i++) {
    assert(!strcmp(fontes[i].prov, "tmdb"));
    assert(fontes[i].tmdbId == 42 && fontes[i].tmdbTipo[0]);
  }
  assert(strstr(fontes[0].filtros, "voteCount") == NULL);
  assert(strstr(fontes[1].filtros, "\"voteCountGte\":\"200\""));
  { const char *p = strstr(fontes[2].filtros, "\"releaseDateLte\":\"");
    assert(p && mesmaData(p + strlen("\"releaseDateLte\":\"")));
    p = strstr(fontes[5].filtros, "\"releaseDateLte\":\"");
    assert(p && mesmaData(p + strlen("\"releaseDateLte\":\""))); }

  // A mesma produtora aberta de uma serie comeca por Series, mas continua a
  // mesma entidade — e o que o Voltar precisa reencontrar.
  {
    ColFolder serie;
    ColSource sf[NV_TMDBENT_MAX];
    assert(tmdbent_montar("Sample Studios", 42, 0, "TV", "",
                          &serie, sf) == 6);
    assert(!strcmp(serie.id, pasta.id));
    assert(!strcmp(sf[0].midia, "TV"));
    assert(!strcmp(sf[3].midia, "MOVIE"));
  }

  // Rede: o app oficial so monta fileiras de serie, mesmo que a obra de
  // origem seja filme.
  n = tmdbent_montar("Sample Network", 99, 1, "MOVIE", "",
                     &pasta, fontes);
  assert(n == 3 && pasta.nSources == 3);
  assert(!strcmp(pasta.id, "tmdb-network-99"));
  assert(!strcmp(pasta.group, "Networks"));
  checarFonte(&fontes[0], 99, "NETWORK", "TV", "Populares", "popularity.desc");
  checarFonte(&fontes[1], 99, "NETWORK", "TV", "Mais bem avaliados", "vote_average.desc");
  checarFonte(&fontes[2], 99, "NETWORK", "TV", "Recentes", "first_air_date.desc");
  // A rede ja recebe first_air_date.lte do montador do discover: repetir o
  // parametro no JSON daria duas chaves iguais na URL.
  assert(!fontes[2].filtros[0]);

  // Sem id numerico nao ha endpoint: nada e montado e o OK do detalhe nao
  // abre uma grade inventada.
  assert(tmdbent_montar("No id", 0, 0, "MOVIE", "", &pasta, fontes) == 0);
  assert(tmdbent_montar("No id", -1, 0, "TV", "", &pasta, fontes) == 0);

  puts("PASS tmdb entity folder: company/network rails, ordering and filters");
  return 0;
}
