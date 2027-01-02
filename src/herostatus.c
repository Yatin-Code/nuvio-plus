#include "herostatus.h"
#include "ajustes.h"
#include "descoberta.h"
#include "idbase.h"
#include "idioma.h"
#include "idiomacod.h"
#include "js.h"
#include "rede.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>

// A tabela do web (homeScreenHelpers-11-build-hero-display-model.js:158-170):
// status cru do TMDB -> chave do rotulo. A chave e a do i18n do web com o
// genero da palavra por tipo de obra (series_status_ended = "Encerrada",
// movie_status_ended = "Encerrado", pt-BR dist/pt-br.json). As chaves que a
// tabela ja tinha ("Cancelada", "Renovada", "Lançado", "Planejado") sao as
// MESMAS que a ficha do detalhe usa (desc_status_chave) — um vocabulario so.
// O TMDB grafia "Canceled" com um L; o web aceita os dois.
static const struct { const char *en, *serie, *filme; } CHAVES[] = {
  { "ended",            "Encerrada",   "Encerrado"    },
  { "continuing",       "Renovada",    "Em Andamento" },
  { "returning series", "Renovada",    "Em Andamento" },
  { "current",          "Em Exibição", "Em Cartaz"    },
  { "cancelled",        "Cancelada",   "Cancelado"    },
  { "canceled",         "Cancelada",   "Cancelado"    },
  { "released",         "Lançada",     "Lançado"      },
  { "planned",          "Planejada",   "Planejado"    },
  { "rumored",          "Rumores",     "Rumores"      },
  { "in production",    "Em Produção", "Em Produção"  },
  { "post production",  "Pós-Produção","Pós-Produção" },
};

const char *herostatus_chave(const char *raw, int serie) {
  size_t i;
  if (!raw || !*raw) return NULL;
  for (i = 0; i < sizeof CHAVES / sizeof *CHAVES; i++)
    if (!strcasecmp(raw, CHAVES[i].en))
      return serie ? CHAVES[i].serie : CHAVES[i].filme;
  return NULL;
}

int herostatus_parse(const char *corpo, char *dst, size_t tam) {
  if (!corpo || !dst || !tam) return 0;
  dst[0] = 0;
  if (!js_texto_raiz(corpo, "status", dst, tam)) return 0;
  if (!dst[0]) return 0;
  return 1;
}

// --- CACHE (o padrao do imdbnota.c: LRU de identidades, janela recente) ------
#define HS_MAX 128
#define HS_RAW 40
static struct { char identity[96]; char raw[HS_RAW]; } hsCache[HS_MAX];
static unsigned hsCount;
static unsigned short hsRecent[HS_MAX];
static pthread_mutex_t hsTrava = PTHREAD_MUTEX_INITIALIZER;

static int hsChave(const char *imdb, int serie, char key[96]) {
  size_t n;
  if (!imdb || !(n = idbase_len(imdb)) || n >= 88) return 0;
  idbase_copiar(imdb, key, 88);
  snprintf(key + n, 96 - n, "|%s", serie ? "tv" : "movie");
  return 1;
}

// Caller holds hsTrava. Acha o slot da chave e o poe na FRENTE da janela
// recente (o padrao do accessRating do imdbnota.c: so indices andam, o
// registro fica). Devolve o slot, ou -1.
static int hsAcheSlot(const char *key) {
  unsigned pos;
  for (pos = 0; pos < hsCount; ++pos)
    if (!strcmp(hsCache[hsRecent[pos]].identity, key)) break;
  if (pos == hsCount) return -1;
  if (pos) {
    unsigned slot = hsRecent[pos];
    memmove(hsRecent + 1, hsRecent, pos * sizeof hsRecent[0]);
    hsRecent[0] = slot;
  }
  return (int)hsRecent[0];
}

void herostatus_publicar(const char *imdb, int serie, const char *raw) {
  char key[96];
  unsigned slot, p2;
  if (!raw || !*raw || strlen(raw) >= HS_RAW || !hsChave(imdb, serie, key)) return;
  pthread_mutex_lock(&hsTrava);
  { int achei = hsAcheSlot(key);
    if (achei >= 0) slot = (unsigned)achei;
    else {
      if (hsCount < HS_MAX) slot = hsCount++;
      else slot = hsRecent[HS_MAX - 1];   // o mais velho da janela sai
      snprintf(hsCache[slot].identity, sizeof hsCache[slot].identity, "%s", key);
    }
  }
  snprintf(hsCache[slot].raw, sizeof hsCache[slot].raw, "%s", raw);
  for (p2 = 0; p2 < hsCount; ++p2)
    if (hsRecent[p2] == slot) break;
  if (p2 < hsCount) {
    if (p2) {
      memmove(hsRecent + 1, hsRecent, p2 * sizeof hsRecent[0]);
      hsRecent[0] = slot;
    }
  } else {
    // Entrada nova: entra na frente da janela.
    memmove(hsRecent + 1, hsRecent, (hsCount - 1) * sizeof hsRecent[0]);
    hsRecent[0] = slot;
  }
  pthread_mutex_unlock(&hsTrava);
}

int herostatus_obter(const char *imdb, int serie, char *dst, size_t cap) {
  char key[96], raw[HS_RAW], rotulo[96];
  const char *chave;
  int slot;
  if (!dst || !cap) return 0;
  dst[0] = 0;
  if (!hsChave(imdb, serie, key)) return 0;
  raw[0] = 0;
  pthread_mutex_lock(&hsTrava);
  slot = hsAcheSlot(key);
  if (slot >= 0) snprintf(raw, sizeof raw, "%s", hsCache[slot].raw);
  pthread_mutex_unlock(&hsTrava);
  if (slot < 0 || !raw[0]) return 0;
  chave = herostatus_chave(raw, serie);
  // O web traduz quando a tabela conhece e mostra o valor CRU quando nao
  // (fallback: rawStatus); os dois caixas-altas (i18n(...).toUpperCase()).
  snprintf(rotulo, sizeof rotulo, "%s", chave ? i18n(chave) : raw);
  idioma_maiusc_em(ajustes_idioma(), dst, cap, rotulo);
  return dst[0] != 0;
}

// --- O FIO (o padrao do trailer do destaque, extras.c lacoHeroTrailer) -------
#define HS_RETRY_S 30
#define HS_TETO (1024L * 1024L)   // a resposta do TMDB details inteira cabe

static char hsPedido[24];
static int hsSerie, hsVivo, hsFio;
static long hsTmdb;
static unsigned hsGer, hsExecutada;
static time_t hsTentativaEm;
static pthread_t hsFioId;
static pthread_cond_t hsCv = PTHREAD_COND_INITIALIZER;
static pthread_mutex_t hsPedidoTrava = PTHREAD_MUTEX_INITIALIZER;

static void *lacoHeroStatus(void *ignorado) {
  (void)ignorado;
  for (;;) {
    char id[24], chave[140], url[640], raw[HS_RAW];
    int serie, tem = 0;
    long tmdb;
    unsigned ger;
    pthread_mutex_lock(&hsPedidoTrava);
    while (hsExecutada == hsGer) pthread_cond_wait(&hsCv, &hsPedidoTrava);
    snprintf(id, sizeof id, "%s", hsPedido);
    serie = hsSerie;
    tmdb = hsTmdb;
    ger = hsGer;
    hsExecutada = ger;
    pthread_mutex_unlock(&hsPedidoTrava);

    snprintf(chave, sizeof chave, "%s", desc_chave_tmdb());
    if (chave[0]) {
      long idT = tmdb;
      if (idT <= 0) {
        // O id do TMDB pelo IMDb, como o trailer faz (extras.c) e o web faz
        // (TmdbService.ensureTmdbId): /find com imdb_id.
        snprintf(url, sizeof url,
                 "https://api.themoviedb.org/3/find/%s?api_key=%s&external_source=imdb_id",
                 id, chave);
        { char *corpo = rede_baixar(url, 4);
          if (corpo) {
            const char *v = js_array(corpo, NULL, serie ? "tv_results" : "movie_results");
            if (v) idT = (long)js_num(v, js_fim(v), "id", 0.0);
            free(corpo);
          } }
      }
      if (idT > 0) {
        // A ficha inteira e o que o web baixa para o heroi
        // (fetchModernHeroTmdbEnrichment); o "status" mora na raiz.
        snprintf(url, sizeof url, "https://api.themoviedb.org/3/%s/%ld?api_key=%s&language=%s",
                 serie ? "tv" : "movie", idT, chave, desc_tmdb_idioma());
        rede_teto = HS_TETO;
        { char *corpo = rede_baixar(url, 5);
          rede_teto = 0;
          if (corpo) {
            tem = herostatus_parse(corpo, raw, sizeof raw);
            free(corpo);
          } }
      }
    }
    if (!tem) printf("[hero-status] %s: sem status do TMDB\n", id);
    fflush(stdout);
    // O cache e POR TITULO: um status vale para o titulo mesmo que o destaque
    // tenha mudado no meio do pedido — publicado sempre.
    if (tem) herostatus_publicar(id, serie, raw);
    pthread_mutex_lock(&hsPedidoTrava);
    // Um pedido NOVO que chegou durante a rede e dono do hsVivo agora; so
    // solto o meu.
    if (hsExecutada == ger) hsVivo = 0;
    pthread_mutex_unlock(&hsPedidoTrava);
  }
  return NULL;
}

void herostatus_pedir(const char *imdb, int serie, long tmdbId) {
  char id[24], key[96];
  time_t agora = time(NULL);
  size_t n;
  if (!imdb || !(n = idbase_len(imdb)) || n >= sizeof id) return;
  idbase_copiar(imdb, id, sizeof id);
  if (!id[0] || !hsChave(id, serie, key) || !desc_chave_tmdb()[0] ||
      !ajustes_tmdb_ficha())
    return;
  // Ja esta no cache: o selo desenha com ele, nenhum pedido de novo. A checa-
  // gem vem ANTES do dedup do pedido — voltar a um titulo que ja respondeu
  // nao repete a rede so porque o pedido do fio andou para outro titulo.
  pthread_mutex_lock(&hsTrava);
  { int noCache = hsAcheSlot(key) >= 0;
    pthread_mutex_unlock(&hsTrava);
    if (noCache) return; }
  pthread_mutex_lock(&hsPedidoTrava);
  if (!strcmp(hsPedido, id) && hsSerie == serie && hsTmdb == tmdbId &&
      (hsVivo || agora - hsTentativaEm < HS_RETRY_S)) {
    pthread_mutex_unlock(&hsPedidoTrava);
    return;
  }
  snprintf(hsPedido, sizeof hsPedido, "%s", id);
  hsSerie = serie;
  hsTmdb = tmdbId;
  hsVivo = 1;
  hsTentativaEm = agora;
  hsGer++;
  if (!hsFio) {
    if (pthread_create(&hsFioId, NULL, lacoHeroStatus, NULL) == 0) {
      pthread_detach(hsFioId);
      hsFio = 1;
    } else {
      hsVivo = 0;
      pthread_mutex_unlock(&hsPedidoTrava);
      return;
    }
  }
  pthread_cond_signal(&hsCv);
  pthread_mutex_unlock(&hsPedidoTrava);
}
