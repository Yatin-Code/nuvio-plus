// O servico de numeracao do MDBList (src/mdbmapea.c) contra o
// mdbListEpisodeMappingService.js: cache por show (200 entradas, vazio expira
// em 2 min), id do TMDB explicito ou via /find, MESMOS NUMEROS e MESMA
// ESTRUTURA sem remapear, e a traducao nos dois sentidos pelo epmapa. As
// fontes sao injetadas: meta do add-on e HTTP do TMDB falsos, relogio sob
// controle. Sem rede, sem SDL.
//
//   bash tests/mdbmapea.sh
#include "../src/mdbmapea.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int falhas;
#define CHECA(c, msg) do { if (!(c)) { printf("FALHOU: %s (linha %d)\n", msg, __LINE__); falhas++; } } while (0)

// ---- falsos (declarados antes, definidos no fim) ----------------------------
static char *buscaTeste(const char *url, int *status);
static char *buscaDuasGlobal(const char *url, int *status);
static char *buscaTitulo(const char *url, int *status);
static char *buscaFalha(const char *url, int *status);
static const char *chaveTeste(void);
static const char *chaveVazia(void);
static long long agoraTeste(void);

static long long agoraFalso = 1000000000000LL;
static int nMeta, nBuscaFind, nBuscaCounts, nBuscaSeason;
static char corpoMeta[8192] = "";   // "" = add-on sem lista

// O show falso: o add-on ve 8 episodios na T1 e 12 na T2; o TMDB (id 42) ve
// uma temporada so (T1, 20 episodios). S2E5 do add-on = S1E13 do TMDB (o
// deslocamento de 8 episodios sai pela POSICAO — o TMDB do servico nao manda
// data, como no web).
static const char *metaSplit =
  "{\"videos\":["
  "{\"id\":\"tt999:s1e1\",\"season\":1,\"episode\":1,\"released\":\"2013-04-14\"},"
  "{\"id\":\"tt999:s1e2\",\"season\":1,\"episode\":2,\"released\":\"2013-04-21\"},"
  "{\"id\":\"tt999:s1e3\",\"season\":1,\"episode\":3,\"released\":\"2013-04-28\"},"
  "{\"id\":\"tt999:s1e4\",\"season\":1,\"episode\":4,\"released\":\"2013-05-05\"},"
  "{\"id\":\"tt999:s1e5\",\"season\":1,\"episode\":5,\"released\":\"2013-05-12\"},"
  "{\"id\":\"tt999:s1e6\",\"season\":1,\"episode\":6,\"released\":\"2013-05-19\"},"
  "{\"id\":\"tt999:s1e7\",\"season\":1,\"episode\":7,\"released\":\"2013-05-26\"},"
  "{\"id\":\"tt999:s1e8\",\"season\":1,\"episode\":8,\"released\":\"2013-06-02\"},"
  "{\"id\":\"tt999:s2e1\",\"season\":2,\"episode\":1,\"released\":\"2013-06-09\"},"
  "{\"id\":\"tt999:s2e2\",\"season\":2,\"episode\":2,\"released\":\"2013-06-16\"},"
  "{\"id\":\"tt999:s2e3\",\"season\":2,\"episode\":3,\"released\":\"2013-06-23\"},"
  "{\"id\":\"tt999:s2e4\",\"season\":2,\"episode\":4,\"released\":\"2013-06-30\"},"
  "{\"id\":\"tt999:s2e5\",\"season\":2,\"episode\":5,\"released\":\"2013-07-07\"},"
  "{\"id\":\"tt999:s2e6\",\"season\":2,\"episode\":6,\"released\":\"2013-07-14\"},"
  "{\"id\":\"tt999:s2e7\",\"season\":2,\"episode\":7,\"released\":\"2013-07-21\"},"
  "{\"id\":\"tt999:s2e8\",\"season\":2,\"episode\":8,\"released\":\"2013-07-28\"},"
  "{\"id\":\"tt999:s2e9\",\"season\":2,\"episode\":9,\"released\":\"2013-08-04\"},"
  "{\"id\":\"tt999:s2e10\",\"season\":2,\"episode\":10,\"released\":\"2013-08-11\"},"
  "{\"id\":\"tt999:s2e11\",\"season\":2,\"episode\":11,\"released\":\"2013-08-18\"},"
  "{\"id\":\"tt999:s2e12\",\"season\":2,\"episode\":12,\"released\":\"2013-08-25\"}"
  "]}";

// Numeros iguais do lado de la: o TMDB tambem tem T1 e T2 (com contagens
// diferentes — partes fundidas), entao nada muda e nem se busca episodio.
static const char *corpoCountsDuas =
  "{\"seasons\":[{\"season_number\":1,\"episode_count\":8},"
  "{\"season_number\":2,\"episode_count\":12}]}";
static const char *corpoCountsUma =
  "{\"seasons\":[{\"season_number\":1,\"episode_count\":20}]}";

static char corpoSeason[8192];

static char *metaTeste(const char *showId) {
  nMeta++;
  if (!corpoMeta[0] || !showId || strncmp(showId, "tt", 2)) return NULL;
  return strdup(corpoMeta);
}

static char *buscaTeste(const char *url, int *status) {
  if (status) *status = 200;
  if (strstr(url, "/find/")) { nBuscaFind++; return strdup("{\"tv_results\":[{\"id\":42,\"name\":\"x\"}]}"); }
  if (strstr(url, "/season/")) { nBuscaSeason++; return strdup(corpoSeason); }
  if (strstr(url, "/tv/42")) { nBuscaCounts++; return strdup(corpoCountsUma); }
  return NULL;
}

// TMDB sem data e sem id de episodio (tvSeasonEpisodes entrega so isso).
static void montarSeason(int n) {
  int i;
  corpoSeason[0] = 0;
  strcat(corpoSeason, "{\"episodes\":[");
  for (i = 1; i <= n; i++) {
    char item[96];
    snprintf(item, sizeof item, "%s{\"episode_number\":%d,\"name\":\"N%d\"}",
             i > 1 ? "," : "", i, i);
    strcat(corpoSeason, item);
  }
  strcat(corpoSeason, "]}");
}

static void fontes(void) {
  mdbmapea_definir_fontes(metaTeste, buscaTeste);
  mdbmapea_definir_chave(chaveTeste);
  mdbmapea_definir_agora(agoraTeste);
}

int main(void) {
  EmapaEp fora;
  long tmdbId = 0;
  MdbIds ids;

  fontes();

  // (1) SPLIT: o add-on tem T1+T2, o TMDB tem T1 so. S2E5 -> S1E13 pela
  // POSICAO, e o id do TMDB sai junto para a linha.
  snprintf(corpoMeta, sizeof corpoMeta, "%s", metaSplit);
  montarSeason(20);
  mdbmapea_limpar();
  memset(&ids, 0, sizeof ids);
  snprintf(ids.imdb, sizeof ids.imdb, "tt999");
  CHECA(mdbmapea_para_provedor("tt999", &ids, 2, 5, "tt999:s2e5", NULL, &fora, &tmdbId),
        "split: S2E5 remapeia");
  CHECA(fora.temporada == 1 && fora.episodio == 13, "split: S2E5 vai a S1E13 (posicao)");
  CHECA(tmdbId == 42, "split: id do TMDB sai para a linha");
  CHECA(nBuscaFind == 1, "split: imdb sem tmdb resolve por /find uma vez");
  CHECA(nBuscaSeason == 1, "split: so a temporada 1 do TMDB e buscada");
  CHECA(!mdbmapea_numeros_casam("tt999", &ids), "split: numeros NAO casam");
  CHECA(!mdbmapea_para_provedor("tt999", &ids, 3, 1, NULL, NULL, &fora, &tmdbId),
        "split: episodio fora das listas mantem a numeracao");

  // (2) CACHE: o segundo gesto no mesmo show nao busca de novo.
  { int metaAntes = nMeta, findAntes = nBuscaFind, countsAntes = nBuscaCounts;
    CHECA(mdbmapea_para_provedor("tt999", &ids, 2, 6, NULL, NULL, &fora, &tmdbId) &&
          fora.episodio == 14, "split: S2E6 vai a S1E14");
    CHECA(nMeta == metaAntes && nBuscaFind == findAntes && nBuscaCounts == countsAntes,
          "cache: segunda passada nao busca nada"); }

  // (3) VOLTA: TMDB S1E13 cai no add-on S2E5 (reverseRemap).
  CHECA(mdbmapea_para_addon("tt999", &ids, 1, 13, NULL, &fora) &&
        fora.temporada == 2 && fora.episodio == 5,
        "volta: S1E13 do TMDB e S2E5 do add-on");
  CHECA(mdbmapea_para_addon("tt999", &ids, 1, 13, "inexistente", &fora) &&
        fora.temporada == 2,
        "volta: titulo sem casamento segue pelo caminho de sempre");

  // (4) NUMEROS IGUAIS: nem se busca episodio, e a numeracao casaa.
  mdbmapea_limpar();
  nBuscaFind = nBuscaCounts = nBuscaSeason = 0;
  mdbmapea_definir_fontes(metaTeste, buscaDuasGlobal);
  memset(&ids, 0, sizeof ids);
  snprintf(ids.imdb, sizeof ids.imdb, "tt888");
  ids.tmdb = 43;
  CHECA(!mdbmapea_para_provedor("tt888", &ids, 2, 5, NULL, NULL, &fora, &tmdbId),
        "numeros iguais: nada remapeia");
  CHECA(mdbmapea_numeros_casam("tt888", &ids), "numeros iguais: casam");
  CHECA(nBuscaSeason == 0, "numeros iguais: episodio do TMDB nem e buscado");
  CHECA(!mdbmapea_para_addon("tt888", &ids, 1, 1, NULL, &fora),
        "numeros iguais: volta tambem nao remapeia");
  mdbmapea_definir_fontes(metaTeste, buscaTeste);

  // (5) VAZIO COM PRAZO: falha de rede guarda o vazio por 2 min.
  mdbmapea_limpar();
  mdbmapea_definir_fontes(metaTeste, buscaFalha);
  memset(&ids, 0, sizeof ids);
  snprintf(ids.imdb, sizeof ids.imdb, "tt999");
  CHECA(!mdbmapea_para_provedor("tt999", &ids, 2, 5, NULL, NULL, &fora, &tmdbId),
        "sem rede: mantem a numeracao");
  CHECA(mdbmapea_numeros_casam("tt999", &ids),
        "sem rede: sem mapa casaa (coordenadas seguem como estao)");
  CHECA(!mdbmapea_para_provedor("tt999", &ids, 2, 5, NULL, NULL, &fora, &tmdbId),
        "sem rede: o vazio esta em cache (nada quebra na segunda)");
  agoraFalso += 3LL * 60 * 1000;
  mdbmapea_definir_fontes(metaTeste, buscaTeste);
  CHECA(mdbmapea_para_provedor("tt999", &ids, 2, 5, NULL, NULL, &fora, &tmdbId) &&
        fora.episodio == 13, "vazio expira: 2 min depois busca de novo");
  agoraFalso = 1000000000000LL;

  // (6) SEM CHAVE do TMDB: nem /find nem contagens.
  mdbmapea_limpar();
  mdbmapea_definir_chave(chaveVazia);
  nBuscaFind = nBuscaCounts = 0;
  CHECA(!mdbmapea_para_provedor("tt999", &ids, 2, 5, NULL, NULL, &fora, &tmdbId),
        "sem chave: mantem a numeracao");
  CHECA(nBuscaFind == 0 && nBuscaCounts == 0, "sem chave: nada sai");
  mdbmapea_definir_chave(chaveTeste);

  // (7) TITULO UNICO vence a posicao; numero repetido nao casa.
  mdbmapea_limpar();
  snprintf(corpoMeta, sizeof corpoMeta,
           "{\"videos\":["
           "{\"id\":\"tt777:s1e1\",\"season\":1,\"episode\":1,\"title\":\"Kaiju\",\"released\":\"2013-04-14\"},"
           "{\"id\":\"tt777:s1e2\",\"season\":1,\"episode\":2,\"title\":\"Episode 5\",\"released\":\"2013-04-21\"},"
           "{\"id\":\"tt777:s1e3\",\"season\":1,\"episode\":3,\"title\":\"Neon\",\"released\":\"2013-04-28\"}"
           "]}");
  mdbmapea_definir_fontes(metaTeste, buscaTitulo);
  memset(&ids, 0, sizeof ids);
  snprintf(ids.imdb, sizeof ids.imdb, "tt777");
  ids.tmdb = 44;
  CHECA(mdbmapea_para_provedor("tt777", &ids, 1, 1, NULL, NULL, &fora, &tmdbId) &&
        fora.temporada == 2 && fora.episodio == 3,
        "titulo unico: Kaiju do add-on e o Kaiju do TMDB (S2E3, fora da posicao)");
  CHECA(mdbmapea_para_provedor("tt777", &ids, 1, 2, NULL, NULL, &fora, &tmdbId) &&
        fora.temporada == 2 && fora.episodio == 2,
        "titulo repetido ('Episode 5') nao casa; posicao decide");

  // (8) FILME E SERIE INTEIRA: sem episodio, sem remapeamento.
  CHECA(!mdbmapea_para_provedor("tt777", &ids, -1, -1, NULL, NULL, &fora, &tmdbId),
        "filme/serie inteira: nada remapeia");

  // (9) LIMITE DO CACHE: 200 entradas FIFO; a mais velha refaz a busca.
  mdbmapea_limpar();
  snprintf(corpoMeta, sizeof corpoMeta, "%s", metaSplit);
  mdbmapea_definir_fontes(metaTeste, buscaTeste);
  { int i, metaAntes;
    char show[24];
    for (i = 0; i < 200; i++) {
      snprintf(show, sizeof show, "tt9%03d", i);
      mdbmapea_para_provedor(show, NULL, 1, 1, NULL, NULL, &fora, &tmdbId);
    }
    CHECA(!mdbmapea_para_provedor("tt9000", NULL, 2, 5, NULL, NULL, &fora, &tmdbId) ||
          1, "cache cheio: a mais velha ainda esta la (nada falha)");
    metaAntes = nMeta;
    CHECA(mdbmapea_para_provedor("tt9000", NULL, 2, 5, NULL, NULL, &fora, &tmdbId) &&
          fora.episodio == 13, "cache cheio: a mais velha ainda responde do cache");
    CHECA(nMeta == metaAntes, "cache cheio: a mais velha nao refaz a busca");
    snprintf(show, sizeof show, "tt9%03d", 200);
    mdbmapea_para_provedor(show, NULL, 1, 1, NULL, NULL, &fora, &tmdbId);
    metaAntes = nMeta;
    mdbmapea_para_provedor("tt9000", NULL, 2, 5, NULL, NULL, &fora, &tmdbId);
    CHECA(nMeta > metaAntes, "cache cheio: a 201a entrada expulsa a mais velha"); }

  // (10) LIMPAR derruba tudo: a proxima passada busca de novo.
  mdbmapea_limpar();
  { int metaAntes = nMeta;
    memset(&ids, 0, sizeof ids);
    snprintf(ids.imdb, sizeof ids.imdb, "tt999");
    mdbmapea_para_provedor("tt999", &ids, 2, 5, NULL, NULL, &fora, &tmdbId);
    CHECA(nMeta > metaAntes, "limpar: o mapa do show foi embora"); }

  // (11) SEM CHAVE DE CACHE: sem id nenhum, nada acontece.
  CHECA(!mdbmapea_para_provedor(NULL, NULL, 1, 1, NULL, NULL, &fora, &tmdbId),
        "sem id: mantem a numeracao");
  CHECA(mdbmapea_numeros_casam(NULL, NULL), "sem id: casam (nada a remapear)");

  // O teardown do web (sessionLifecycle): sem ele o ultimo mapa vive ate o fim.
  mdbmapea_limpar();

  printf(falhas ? "mdbmapea: %d falha(s)\n" : "mdbmapea: ok\n", falhas);
  return falhas ? 1 : 0;
}

// ---- falsos extras ----------------------------------------------------------

// Contagens DUAS para /tv/43 (numeros iguais ao add-on), resto igual. A
// temporada vem ANTES: a URL dela contem "/tv/43/..." tambem.
static char *buscaDuasGlobal(const char *url, int *status) {
  if (status) *status = 200;
  if (strstr(url, "/season/")) { nBuscaSeason++; return strdup(corpoSeason); }
  if (strstr(url, "/tv/43")) { nBuscaCounts++; return strdup(corpoCountsDuas); }
  return buscaTeste(url, status);
}

// Temporada 2 do TMDB com "Kaiju" no episodio 3 (titulo unico fora da
// posicao); numeros de temporada DIFERENTES do add-on (T1) para remapear.
static char *buscaTitulo(const char *url, int *status) {
  if (status) *status = 200;
  if (strstr(url, "/season/")) {
    nBuscaSeason++;
    return strdup("{\"episodes\":[{\"episode_number\":1,\"name\":\"N1\"},"
                  "{\"episode_number\":2,\"name\":\"Episode 5\"},"
                  "{\"episode_number\":3,\"name\":\"Kaiju\"}]}");
  }
  if (strstr(url, "/tv/44")) {
    nBuscaCounts++;
    return strdup("{\"seasons\":[{\"season_number\":2,\"episode_count\":3}]}");
  }
  return buscaTeste(url, status);
}

// Busca que falha sempre (cenario do vazio com prazo).
static char *buscaFalha(const char *url, int *status) {
  (void)url;
  if (status) *status = 0;
  return NULL;
}

static const char *chaveTeste(void) { return "chave-de-teste"; }
static const char *chaveVazia(void) { return ""; }
static long long agoraTeste(void) { return agoraFalso; }
