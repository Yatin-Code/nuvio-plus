#include "mdbmapea.h"
#include "js.h"
#include <ctype.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

// loadMapping do web, na ordem dele: lista do add-on, id do TMDB (explicito ou
// IMDb via /find — requireEnabled:false, a chave do pacote vale com o ajuste
// desligado), contagens por temporada, MESMOS NUMEROS sai sem remapear,
// episodios de cada temporada, MESMA ESTRUTURA sai sem remapear, senao o mapa
// fica com as duas listas. O TMDB do web nao manda data nem id de episodio
// para o nucleo (tvSeasonEpisodes devolve so season/episode/title): as datas
// do casamento sao as do ADD-ON, e o desempate cai no titulo unico e na
// posicao. O web busca as temporadas em paralelo (4); aqui e sequencial sob
// trava, com um teto de parede para a fase nao prender quem espera.
#define MBA_CACHE 200
#define MBA_VAZIA_TTL_MS (2LL * 60 * 1000)
#define MBA_SEG 8
#define MBA_ORCAMENTO_MS 15000LL
#define MBA_MAX_TEMPS 512

typedef struct {
  char chave[80];
  int temValor;      // 1 = mapa pronto (remapeado ou numeros iguais): fica
  int remapeado;     //    para sempre, como o valor nao-nulo do web
  long tmdbId;
  EmapaEp *addon, *tmdb;
  int nAddon, nTmdb;
  long long expiraMs; // so para o resultado VAZIO (falha de rede/sem dados)
} MbaEntrada;

static MbaEntrada tab[MBA_CACHE];
static int tabN;
static pthread_mutex_t trava = PTHREAD_MUTEX_INITIALIZER;

// Producao por padrao; testes trocam com mdbmapea_definir_*.
extern char *metaprov_meta(const char *tipo, const char *id, int seg_cine, int *prov) __attribute__((weak));
extern char *rede_baixar(const char *url, int segundos) __attribute__((weak));
extern const char *desc_chave_tmdb_reserva(void) __attribute__((weak));

static char *(*fMeta)(const char *showId);
static char *(*fBusca)(const char *url, int *status);
static const char *(*fChave)(void);
static long long (*fAgora)(void);

static char *metaProducao(const char *showId) {
  if (!metaprov_meta) return NULL;
  return metaprov_meta("series", showId, MBA_SEG, NULL);
}
static char *buscaProducao(const char *url, int *status) {
  if (!rede_baixar) return NULL;
  if (status) *status = 0;
  return rede_baixar(url, MBA_SEG);
}
static const char *chaveProducao(void) {
  return desc_chave_tmdb_reserva ? desc_chave_tmdb_reserva() : "";
}
static long long agoraProducao(void) { return (long long)time(NULL) * 1000LL; }

static char *pedeMeta(const char *showId) { return fMeta ? fMeta(showId) : metaProducao(showId); }
static char *pedeBusca(const char *url, int *status) { return fBusca ? fBusca(url, status) : buscaProducao(url, status); }
static const char *pedeChave(void) { return fChave ? fChave() : chaveProducao(); }
static long long pedeAgora(void) { return fAgora ? fAgora() : agoraProducao(); }

void mdbmapea_definir_fontes(char *(*meta)(const char *), char *(*busca)(const char *, int *)) {
  pthread_mutex_lock(&trava);
  fMeta = meta; fBusca = busca;
  pthread_mutex_unlock(&trava);
}
void mdbmapea_definir_chave(const char *(*chave)(void)) {
  pthread_mutex_lock(&trava);
  fChave = chave;
  pthread_mutex_unlock(&trava);
}
void mdbmapea_definir_agora(long long (*agora)(void)) {
  pthread_mutex_lock(&trava);
  fAgora = agora;
  pthread_mutex_unlock(&trava);
}

void mdbmapea_limpar(void) {
  int i;
  pthread_mutex_lock(&trava);
  for (i = 0; i < tabN; i++) {
    free(tab[i].addon); free(tab[i].tmdb);
  }
  tabN = 0;
  pthread_mutex_unlock(&trava);
}

// --- chaves e ids ------------------------------------------------------------

// cacheKey do web: o contentId aparado, senao "tmdb:<id>".
static int chaveDe(const char *showId, const MdbIds *ids, char *dst, size_t tam) {
  const char *ini, *fim;
  size_t n;
  if (showId) {
    ini = showId;
    while (*ini == ' ' || *ini == '\t') ini++;
    fim = ini + strlen(ini);
    while (fim > ini && (fim[-1] == ' ' || fim[-1] == '\t')) fim--;
    n = (size_t)(fim - ini);
    if (n > 0) {
      if (n >= tam) n = tam - 1;
      memcpy(dst, ini, n); dst[n] = 0;
      return 1;
    }
  }
  if (ids && ids->tmdb > 0) {
    snprintf(dst, tam, "tmdb:%ld", ids->tmdb);
    return 1;
  }
  return 0;
}

static int imdbPuro(const char *s) {
  size_t i, n;
  if (!s || s[0] != 't' || s[1] != 't') return 0;
  n = strlen(s);
  if (n < 3) return 0;
  for (i = 2; i < n; i++)
    if (!isdigit((unsigned char)s[i])) return 0;
  return 1;
}

// resolveTmdbId: tmdb explicito, senao imdb (do ids ou do contentId) via /find.
static long tmdbDe(const char *showId, const MdbIds *ids) {
  char imdb[24] = "", url[400], *corpo;
  long id = 0;
  const char *chave;
  const char *v;
  if (ids && ids->tmdb > 0) return ids->tmdb;
  if (ids && imdbPuro(ids->imdb)) snprintf(imdb, sizeof imdb, "%s", ids->imdb);
  else if (imdbPuro(showId)) snprintf(imdb, sizeof imdb, "%s", showId);
  if (!imdb[0]) return 0;
  chave = pedeChave();
  if (!chave || !chave[0]) return 0;
  snprintf(url, sizeof url,
           "https://api.themoviedb.org/3/find/%s?api_key=%s&external_source=imdb_id",
           imdb, chave);
  corpo = pedeBusca(url, NULL);
  if (!corpo) return 0;
  v = js_array(corpo, NULL, "tv_results");
  if (v) {
    double num = js_num(v, js_fim(v), "id", 0.0);
    if (num > 0 && num == (double)(long)num) id = (long)num;
  }
  free(corpo);
  return id;
}

// --- listas -------------------------------------------------------------------

static int compararEp(const void *x, const void *y) {
  const EmapaEp *a = (const EmapaEp *)x, *b = (const EmapaEp *)y;
  if (a->temporada != b->temporada) return a->temporada - b->temporada;
  return a->episodio - b->episodio;
}

// episodeMappingEntries(meta.videos): so episodio com temporada E numero >= 1;
// titulo em "title", id do video em "id", data de exibicao em "released"
// (instante ISO ou data solta). Duplicados de videoId (ou de T:E) saem.
static int listaAddon(const char *corpo, EmapaEp **fora) {
  EmapaEp *lista;
  const char *p;
  int n = 0, cap = 0, i;
  *fora = NULL;
  if (!corpo || js_videos_temporadas_falsas(corpo)) return 0;
  p = js_array(corpo, NULL, "videos");
  if (!p) return 0;
  while (p) { cap++; p = js_prox(js_fim(p)); }
  if (cap <= 0) return 0;
  lista = (EmapaEp *)calloc((size_t)cap, sizeof *lista);
  if (!lista) return 0;
  p = js_array(corpo, NULL, "videos");
  while (p) {
    const char *f = js_fim(p);
    double t = js_num(p, f, "season", -1.0);
    double e = js_num(p, f, "episode", -1.0);
    char titulo[160] = "", videoId[64] = "", lanc[64] = "";
    if (t >= 1 && e >= 1 && t == (double)(int)t && e == (double)(int)e) {
      js_texto(p, f, "title", titulo, sizeof titulo);
      js_texto(p, f, "id", videoId, sizeof videoId);
      js_texto(p, f, "released", lanc, sizeof lanc);
      lista[n].temporada = (int)t;
      lista[n].episodio = (int)e;
      snprintf(lista[n].titulo, sizeof lista[n].titulo, "%s", titulo);
      snprintf(lista[n].videoId, sizeof lista[n].videoId, "%s", videoId);
      lista[n].arMs = epmapa_ar_ms(lanc);
      n++;
    }
    p = js_prox(f);
  }
  if (n <= 0) { free(lista); return 0; }
  qsort(lista, (size_t)n, sizeof *lista, compararEp);
  // Dedupe adjacente: mesmo videoId (ou mesma dupla T:E, sem id) fica uma vez.
  for (i = 1; i < n; i++) {
    int mesmo = lista[i].temporada == lista[i - 1].temporada &&
                lista[i].episodio == lista[i - 1].episodio;
    if (!mesmo && lista[i - 1].videoId[0])
      mesmo = !strcmp(lista[i].videoId, lista[i - 1].videoId);
    if (mesmo) {
      memmove(lista + i - 1, lista + i, sizeof *lista * (size_t)(n - i));
      n--; i--;
    }
  }
  *fora = lista;
  return n;
}

// tvSeasonCounts: seasons[] com season_number > 0 e episode_count > 0, ordem
// crescente (o web ordena).
static int listaCounts(const char *corpo, int *seasons, int max) {
  const char *p;
  int n = 0;
  p = js_array(corpo, NULL, "seasons");
  while (p && n < max) {
    const char *f = js_fim(p);
    double t = js_num(p, f, "season_number", -1.0);
    double c = js_num(p, f, "episode_count", -1.0);
    if (t >= 1 && t == (double)(int)t && c >= 1 && c == (double)(int)c)
      seasons[n++] = (int)t;
    p = js_prox(f);
  }
  if (n > 1) { int i;
    for (i = 1; i < n; i++) { int v = seasons[i], j = i - 1;
      while (j >= 0 && seasons[j] > v) { seasons[j + 1] = seasons[j]; j--; }
      seasons[j + 1] = v; }
  }
  return n;
}

// tvSeasonEpisodes: episodes[] com episode_number > 0 e titulo em "name"; SEM
// data e SEM videoId (e assim que o web entrega ao nucleo).
static int contarEps(const char *corpo) {
  const char *p = js_array(corpo, NULL, "episodes");
  int n = 0;
  while (p) { n++; p = js_prox(js_fim(p)); }
  return n;
}

static int listaEpsTemporada(const char *corpo, int temporada, EmapaEp *out) {
  const char *p;
  int n = 0;
  p = js_array(corpo, NULL, "episodes");
  while (p) {
    const char *f = js_fim(p);
    double e = js_num(p, f, "episode_number", -1.0);
    char titulo[160] = "";
    if (e >= 1 && e == (double)(int)e) {
      js_texto(p, f, "name", titulo, sizeof titulo);
      memset(out + n, 0, sizeof *out);
      out[n].temporada = temporada;
      out[n].episodio = (int)e;
      snprintf(out[n].titulo, sizeof out[n].titulo, "%s", titulo);
      n++;
    }
    p = js_prox(f);
  }
  return n;
}

// loadTmdbEpisodes, uma temporada por pedido (o web faz 4 em paralelo); teto de
// parede de 15 s para nao prender quem espera a trava.
static int listaTmdb(const char *chave, long tmdbId, const int *seasons, int nS,
                     EmapaEp **fora) {
  EmapaEp *lista = NULL;
  int n = 0, cap = 0, i;
  long long inicio = pedeAgora();
  *fora = NULL;
  for (i = 0; i < nS; i++) {
    char url[400], *corpo;
    int nesta;
    if (pedeAgora() - inicio > MBA_ORCAMENTO_MS) break;
    snprintf(url, sizeof url,
             "https://api.themoviedb.org/3/tv/%ld/season/%d?api_key=%s&language=en-US",
             tmdbId, seasons[i], chave);
    corpo = pedeBusca(url, NULL);
    if (!corpo) continue;
    nesta = contarEps(corpo);
    if (nesta > 0) {
      if (n + nesta > cap) {
        EmapaEp *novo;
        cap = n + nesta;
        novo = (EmapaEp *)realloc(lista, sizeof *novo * (size_t)cap);
        if (!novo) { free(corpo); free(lista); return 0; }
        lista = novo;
      }
      n += listaEpsTemporada(corpo, seasons[i], lista + n);
    }
    free(corpo);
  }
  if (n <= 0) { free(lista); return 0; }
  qsort(lista, (size_t)n, sizeof *lista, compararEp);
  *fora = lista;
  return n;
}

// --- cache --------------------------------------------------------------------

static MbaEntrada *achar(const char *chave) {
  int i;
  for (i = 0; i < tabN; i++)
    if (!strcmp(tab[i].chave, chave)) return tab + i;
  return NULL;
}

static MbaEntrada *vaga(const char *chave) {
  MbaEntrada *en;
  if (tabN < MBA_CACHE) en = tab + tabN++;
  else {                          // FIFO, como o delete da primeira chave do Map
    free(tab[0].addon); free(tab[0].tmdb);
    memmove(tab, tab + 1, sizeof *tab * (size_t)(MBA_CACHE - 1));
    en = tab + MBA_CACHE - 1;
  }
  memset(en, 0, sizeof *en);
  snprintf(en->chave, sizeof en->chave, "%s", chave);
  return en;
}

// loadMapping, sob a trava (quem chega junto no mesmo show espera a mesma
// construcao — o in-flight do web). Falha em qualquer passo guarda o vazio com
// o prazo de 2 min; as listas parciais vao embora.
static void construir(MbaEntrada *en, const char *showId, const MdbIds *ids,
                      long long agora) {
  EmapaEp *addon = NULL, *tmdb = NULL, *contagens = NULL;
  int nAddon = 0, nTmdb = 0, seasons[MBA_MAX_TEMPS], nS = 0, i;
  long tmdbId = 0;
  char *corpo;
  const char *chave;
  en->temValor = 0;
  en->remapeado = 0;
  en->tmdbId = 0;
  en->expiraMs = agora + MBA_VAZIA_TTL_MS;
  corpo = showId && *showId ? pedeMeta(showId) : NULL;
  if (corpo) { nAddon = listaAddon(corpo, &addon); free(corpo); }
  if (nAddon <= 0) goto falha;
  tmdbId = tmdbDe(showId, ids);
  if (tmdbId <= 0) goto falha;
  chave = pedeChave();
  if (!chave || !chave[0]) goto falha;
  {
    char url[400];
    snprintf(url, sizeof url, "https://api.themoviedb.org/3/tv/%ld?api_key=%s&language=en-US",
             tmdbId, chave);
    corpo = pedeBusca(url, NULL);
  }
  if (!corpo) goto falha;
  nS = listaCounts(corpo, seasons, MBA_MAX_TEMPS);
  free(corpo);
  if (nS <= 0) goto falha;
  contagens = (EmapaEp *)calloc((size_t)nS, sizeof *contagens);
  if (!contagens) goto falha;
  for (i = 0; i < nS; i++) {         // countEntries: temporada, episodio 1
    contagens[i].temporada = seasons[i];
    contagens[i].episodio = 1;
  }
  // Mesmos numeros de temporada: mantem os numeros mesmo com contagens
  // diferentes (duas partes fundidas), igual ao Android.
  if (epmapa_mesmos_numeros(contagens, nS, addon, nAddon)) {
    free(contagens);
    free(addon);
    en->temValor = 1; en->remapeado = 0; en->tmdbId = tmdbId; en->expiraMs = 0;
    return;
  }
  free(contagens);
  contagens = NULL;
  nTmdb = listaTmdb(chave, tmdbId, seasons, nS, &tmdb);
  if (nTmdb <= 0) goto falha;
  if (epmapa_mesma_estrutura(addon, nAddon, tmdb, nTmdb)) {
    free(addon);
    free(tmdb);
    en->temValor = 1; en->remapeado = 0; en->tmdbId = tmdbId; en->expiraMs = 0;
    return;
  }
  en->temValor = 1; en->remapeado = 1; en->tmdbId = tmdbId;
  en->expiraMs = 0;
  en->addon = addon; en->nAddon = nAddon;
  en->tmdb = tmdb; en->nTmdb = nTmdb;
  return;
falha:
  free(contagens);
  free(addon);
  free(tmdb);
}

// Devolve a entrada viva ou NULL; sem mapa quem chama mantem a numeracao.
static MbaEntrada *resolver(const char *showId, const MdbIds *ids) {
  char chave[80];
  MbaEntrada *en;
  long long agora;
  if (!chaveDe(showId, ids, chave, sizeof chave)) return NULL;
  pthread_mutex_lock(&trava);
  agora = pedeAgora();
  en = achar(chave);
  if (!en || !(en->temValor || en->expiraMs > agora)) {
    if (!en) en = vaga(chave);
    if (en) {
      construir(en, showId, ids, agora);
      if (!en->temValor) en = NULL;
    }
  }
  pthread_mutex_unlock(&trava);
  return en;
}

int mdbmapea_para_provedor(const char *showId, const MdbIds *ids, int temporada,
                           int episodio, const char *videoId, const char *titulo,
                           EmapaEp *fora, long *tmdbIdFora) {
  MbaEntrada *en = resolver(showId, ids);
  int ok;
  if (tmdbIdFora) *tmdbIdFora = 0;
  if (!en || !en->remapeado || !fora || temporada < 1 || episodio < 1) return 0;
  // remapEpisodeByTitleOrIndex do servico: sem preferSameNumberOverIndex.
  ok = epmapa_addon_para_provedor(temporada, episodio, videoId, titulo,
                                  en->addon, en->nAddon, en->tmdb, en->nTmdb,
                                  0, fora);
  if (ok && tmdbIdFora) *tmdbIdFora = en->tmdbId;
  return ok;
}

int mdbmapea_para_addon(const char *showId, const MdbIds *ids, int temporada,
                        int episodio, const char *titulo, EmapaEp *fora) {
  MbaEntrada *en = resolver(showId, ids);
  if (!en || !en->remapeado || !fora || temporada < 1 || episodio < 1) return 0;
  // reverseRemapEpisodeByTitleOrIndex: a FONTE e a lista do TMDB.
  return epmapa_provedor_para_addon(temporada, episodio, NULL, titulo,
                                    en->addon, en->nAddon, en->tmdb, en->nTmdb,
                                    fora);
}

int mdbmapea_numeros_casam(const char *showId, const MdbIds *ids) {
  MbaEntrada *en = resolver(showId, ids);
  return !en || !en->remapeado;
}
