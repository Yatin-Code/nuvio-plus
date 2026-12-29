// T149 no CONSUMIDOR (listas.c): a aba "Minhas listas" do Trakt guarda copia
// por CONTA + PERFIL, so re-le o que a atividade do Trakt mudou, reaproveita
// lista intocada, preserva a copia quando a leitura falha, publica o INDICE
// antes de baixar os membros e escreve membro so com o que o usuario mudou —
// recusando escrita vencida (logout, troca de conta, credencial trocada).
// Offline: rede falsa, dados em memoria, sem SDL, sem conta de verdade.
//
// Paridade dos cenarios de data/repository/traktLibraryActivityRefresh.test.mjs
// que cabem nesta tela; o nucleo da decisao vem de trakt.h (trakt43).
#include "listas.h"
#include "colecoes.h"
#include "dados.h"
#include "perfis.h"
#include "trakt.h"
#include <assert.h>
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static int falhas;
#define CONFERE(c, ...) do { if (!(c)) { printf("FALHOU: " __VA_ARGS__); printf("\n"); falhas++; } } while (0)

// ---------------------------------------------------------- dados em memoria
// O store falso e thread-safe: a fase B da renovacao grava nele de outro fio.
static struct { char nome[80]; char *txt; } dstore[8];
static int nDstore;
static int dstoreFalhaGravar;
static pthread_mutex_t dstoreTrava = PTHREAD_MUTEX_INITIALIZER;

void dados_zerar(void) {
  pthread_mutex_lock(&dstoreTrava);
  for (int i = 0; i < nDstore; i++) free(dstore[i].txt);
  nDstore = 0; dstoreFalhaGravar = 0;
  pthread_mutex_unlock(&dstoreTrava);
}
static int dstoreAchar(const char *nome) {
  int achado = -1;
  pthread_mutex_lock(&dstoreTrava);
  for (int i = 0; i < nDstore; i++) if (!strcmp(dstore[i].nome, nome)) { achado = i; break; }
  pthread_mutex_unlock(&dstoreTrava);
  return achado;
}
int dados_gravar(const char *nome, const char *conteudo) {
  pthread_mutex_lock(&dstoreTrava);
  if (dstoreFalhaGravar) { pthread_mutex_unlock(&dstoreTrava); return 0; }
  int i = -1;
  for (int k = 0; k < nDstore; k++) if (!strcmp(dstore[k].nome, nome)) { i = k; break; }
  if (i < 0) {
    if (nDstore >= (int)(sizeof dstore / sizeof dstore[0])) {
      pthread_mutex_unlock(&dstoreTrava);
      return 0;
    }
    i = nDstore++;
    snprintf(dstore[i].nome, sizeof dstore[0].nome, "%s", nome);
    // Slot reusado depois de uma remocao: o resto dele nunca existiu para a
    // store — derruba o ponteiro velho antes do free comum la embaixo.
    dstore[i].txt = NULL;
  }
  free(dstore[i].txt);
  dstore[i].txt = strdup(conteudo ? conteudo : "");
  int ok = dstore[i].txt ? 1 : 0;
  pthread_mutex_unlock(&dstoreTrava);
  return ok;
}
char *dados_ler(const char *nome) {
  pthread_mutex_lock(&dstoreTrava);
  char *r = NULL;
  for (int k = 0; k < nDstore; k++)
    if (!strcmp(dstore[k].nome, nome)) { r = strdup(dstore[k].txt ? dstore[k].txt : ""); break; }
  pthread_mutex_unlock(&dstoreTrava);
  return r;
}
int dados_apagar(const char *nome) {
  pthread_mutex_lock(&dstoreTrava);
  int i = -1;
  for (int k = 0; k < nDstore; k++) if (!strcmp(dstore[k].nome, nome)) { i = k; break; }
  if (i < 0) { pthread_mutex_unlock(&dstoreTrava); return 0; }
  free(dstore[i].txt);
  memmove(&dstore[i], &dstore[i + 1], sizeof dstore[0] * (size_t)(nDstore - i - 1));
  nDstore--;
  pthread_mutex_unlock(&dstoreTrava);
  return 1;
}

// ------------------------------------------------------------------- perfil
static int perfilAtivo = 1;
int perfis_ativo(void) { return perfilAtivo; }

// CONTA Nuvio falsa: o nome do arquivo da copia muda com ela. "" = uso local.
static char contaAtiva[32];
static void mudarPerfil(void) { perfilAtivo = 2; }
const char *sessao_usuario(void) { return contaAtiva; }

static const char *LISTAS_DUAS =
  "[{\"name\":\"Terror\",\"ids\":{\"trakt\":1049904},\"user\":{\"username\":\"iqui27\"},"
  "\"item_count\":42,\"likes\":3,\"updated_at\":\"2026-12-01T00:00:00.000Z\","
  "\"description\":\"Classicos\"},"
  "{\"name\":\"Comedia\",\"ids\":{\"trakt\":2200311},\"user\":{\"username\":\"iqui27\"},"
  "\"item_count\":7,\"likes\":0,\"updated_at\":\"2026-12-02T00:00:00.000Z\","
  "\"description\":\"Leves\"}]";
static const char *LISTAS_UMA =
  "[{\"name\":\"Terror\",\"ids\":{\"trakt\":1049904},\"user\":{\"username\":\"iqui27\"},"
  "\"item_count\":50,\"likes\":4,\"updated_at\":\"2026-12-01T00:00:00.000Z\","
  "\"description\":\"Classicos\"}]";
// A Comedia volta com updated_at NOVO: outro aparelho mexeu nela.
static const char *LISTAS_DUAS_COMEDIA_MEXIDA =
  "[{\"name\":\"Terror\",\"ids\":{\"trakt\":1049904},\"user\":{\"username\":\"iqui27\"},"
  "\"item_count\":42,\"likes\":3,\"updated_at\":\"2026-12-01T00:00:00.000Z\"},"
  "{\"name\":\"Comedia\",\"ids\":{\"trakt\":2200311},\"user\":{\"username\":\"iqui27\"},"
  "\"item_count\":8,\"likes\":0,\"updated_at\":\"2026-12-12T00:00:00.000Z\"}]";
// As DUAS mudaram (updated_at novos nas duas): as duas retratos refazem.
static const char *LISTAS_DUAS_MOVIDAS =
  "[{\"name\":\"Terror\",\"ids\":{\"trakt\":1049904},\"user\":{\"username\":\"iqui27\"},"
  "\"item_count\":43,\"likes\":3,\"updated_at\":\"2026-12-13T06:00:00.000Z\"},"
  "{\"name\":\"Comedia\",\"ids\":{\"trakt\":2200311},\"user\":{\"username\":\"iqui27\"},"
  "\"item_count\":9,\"likes\":0,\"updated_at\":\"2026-12-13T07:00:00.000Z\"}]";
// Itens por lista (uma pagina por tipo). A Comedia ganha o mesmo titulo do
// usuario DEPOIS, simulando outro aparelho (cenario 4 do upstream).
static int grande;
static const char *ITENS_TERROR_MOVIE =
  "[{\"movie\":{\"title\":\"M1\",\"ids\":{\"imdb\":\"tt0133093\"}}}]";
static const char *ITENS_TERROR_SHOW = "[]";
static const char *ITENS_COMEDIA_MOVIE = "[]";
static const char *ITENS_COMEDIA_SHOW =
  "[{\"show\":{\"title\":\"S1\",\"ids\":{\"imdb\":\"tt0944947\"}}}]";
// O outro aparelho pos O MESMO titulo do usuario na Comedia (cenario 4 do
// upstream: "another device adds the title to list 2 while the chooser is open").
static const char *ITENS_COMEDIA_MOVIE2 =
  "[{\"movie\":{\"title\":\"M2\",\"ids\":{\"imdb\":\"tt0133093\"}}}]";

// --------------------------------------------------------------- rede falsa
static char reqLog[24][220];
static int nReq;
static pthread_mutex_t redeTrava = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t portaoCond = PTHREAD_COND_INITIALIZER;
static const char *atividadeResposta = "{\"lists\":{\"updated_at\":\"2026-12-01T00:00:00.000Z\"},"
  "\"watchlist\":{\"updated_at\":\"2026-12-01T00:00:00.000Z\"}}";
static const char *listasResposta;    // corpo de /users/me/lists; NULL = falha
static int listasStatus = 200;
static int atividadeFalha, respostaInvalida;
static int itensComedia2;             // outro aparelho mexeu na Comedia
static char postLog[8][240];
static int nPost;
static int postFalhaNumero;
static void (*postGatilho)(void);     // dispara no meio da escrita (logout etc.)

// PORTAO DOS ITENS: segura os pedidos de /items/ ate o teste ABRIR (e conta
// quantos chegaram). Com portaoSegurar=2, as DUAS listas precisam ter pedido
// itens enquanto o portao fecha — se a leitura fosse EM SERIE, o segundo
// pedido nunca chegaria e a prova de paralelismo falhava. Prazo de 3 s mantem
// o suite rapido quando algo da errado.
static int portaoSegurar, portaoAberto, portaoChegados, portaoParaleloOk;

static void portaoAbrir(void) {
  pthread_mutex_lock(&redeTrava);
  portaoAberto = 1;
  pthread_cond_broadcast(&portaoCond);
  pthread_mutex_unlock(&redeTrava);
}
static int portaoParalelo(void) {
  pthread_mutex_lock(&redeTrava);
  int v = portaoParaleloOk;
  pthread_mutex_unlock(&redeTrava);
  return v;
}
static void portaoEsperar(const char *url) {
  struct timespec prazo;
  if (!portaoSegurar || !strstr(url, "/items/")) return;
  pthread_mutex_lock(&redeTrava);
  portaoChegados++;
  if (portaoChegados >= portaoSegurar) portaoParaleloOk = 1;
  while (!portaoAberto) {
    clock_gettime(CLOCK_REALTIME, &prazo);
    prazo.tv_sec += 3;
    if (pthread_cond_timedwait(&portaoCond, &redeTrava, &prazo) == ETIMEDOUT) break;
  }
  pthread_mutex_unlock(&redeTrava);
}

static void redeIniciar(void) {
  pthread_mutex_lock(&redeTrava);
  nReq = 0; nPost = 0; postFalhaNumero = 0; atividadeFalha = 0; listasStatus = 200;
  listasResposta = NULL; itensComedia2 = 0;
  portaoSegurar = 0; portaoAberto = 0; portaoChegados = 0; portaoParaleloOk = 0;
  postGatilho = NULL;
  memset(reqLog, 0, sizeof reqLog);
  memset(postLog, 0, sizeof postLog);
  pthread_mutex_unlock(&redeTrava);
}
// Conta so o pedido que REALMENTE foi servido: o que o portao segura ainda nao
// aconteceu — e assim que "indice na tela, membros pendentes" fica provavel.
static void pedido(const char *url) {
  pthread_mutex_lock(&redeTrava);
  if (nReq < (int)(sizeof reqLog / sizeof reqLog[0]))
    snprintf(reqLog[nReq++], sizeof reqLog[0], "%s", strstr(url, "/users") ? strstr(url, "/users") : url);
  pthread_mutex_unlock(&redeTrava);
}
char *rede_baixar_com(const char *url, int s, const char *const *cab) {
  (void)s; (void)cab;
  portaoEsperar(url);
  pedido(url);
  if (strstr(url, "/sync/last_activities")) {
    if (atividadeFalha) return NULL;
    return strdup(atividadeResposta);
  }
  // Itens pessoais por lista/tipo (retrato de membros) ANTES do indice: o
  // prefixo /users/me/lists tambem casa com os itens.
  if (respostaInvalida && strstr(url, "/items/")) return strdup("{\"error\":true}");
  if (grande && strstr(url, "/lists/1049904/items/movie")) {
    char *page = calloc(1, 8192);
    int base = strstr(url, "page=1") ? 0 : 100;
    int n = base ? 21 : 100;
    strcpy(page, "[");
    for (int i = 0; i < n; i++)
      sprintf(page + strlen(page), "%s{\"movie\":{\"ids\":{\"imdb\":\"tt%07d\"}}}", i ? "," : "", base+i+1);
    strcat(page, "]");
    return page;
  }
  if (strstr(url, "/lists/1049904/items/movie")) return strdup(ITENS_TERROR_MOVIE);
  if (strstr(url, "/lists/1049904/items/show"))  return strdup(ITENS_TERROR_SHOW);
  if (strstr(url, "/lists/2200311/items/movie"))
    return strdup(itensComedia2 ? ITENS_COMEDIA_MOVIE2 : ITENS_COMEDIA_MOVIE);
  if (strstr(url, "/lists/2200311/items/show"))  return strdup(ITENS_COMEDIA_SHOW);
  if (strstr(url, "/users/me/lists")) {
    if (!listasResposta || listasStatus != 200) return NULL;
    return strdup(listasResposta);
  }
  return NULL;
}
char *rede_baixar(const char *url, int s) { (void)url; (void)s; return NULL; }
char *rede_postar_st(const char *url, int s, const char *const *c, const char *corpo, int *st) {
  (void)s; (void)c;
  pthread_mutex_lock(&redeTrava);
  if (nPost < (int)(sizeof postLog / sizeof postLog[0]))
    snprintf(postLog[nPost++], sizeof postLog[0], "%s %s", url, corpo ? corpo : "");
  pthread_mutex_unlock(&redeTrava);
  if (postGatilho) { void (*g)(void) = postGatilho; postGatilho = NULL; g(); }
  if (st) *st = postFalhaNumero == nPost ? 500 : 201;
  return strdup("{}");
}
char *rede_apagar(const char *url, int s, const char *const *c, int *st) {
  (void)url; (void)s; (void)c; if (st) *st = 204; return strdup("");
}
void rede_avisar_401(void (*cb)(const char *)) { (void)cb; }

// ------------------------------------------------- stubs das outras unidades
static ColFolder colFake[4];
static int nColFake;
int col_n(void) { return nColFake; }
const ColFolder *col_folder(int i) { return i >= 0 && i < nColFake ? &colFake[i] : NULL; }
int col_extra_definir(const ColFolder *v, int n) { (void)v; (void)n; return 1; }
void col_chave_grupo(const char *group, char *dst, unsigned n) {
  if (n) snprintf(dst, n, "%s", group ? group : "");
}
void desc_vertudo_fonte(const ColSource *s) { (void)s; }
void desc_vertudo_filtro(const char *b, const char *t, const char *c, const char *g) {
  (void)b; (void)t; (void)c; (void)g;
}
int desc_vertudo_n_bruto(void) { return 0; }
int desc_vertudo_item_bruto(int i, CatItem *d) { (void)i; (void)d; return 0; }
int desc_vertudo_carregando(void) { return 0; }
void desc_vertudo_mais(void) {}
const char *addons_base_por_id(const char *id) { (void)id; return ""; }
static int nFilFake;
int fil_n(void) { return nFilFake; }
const char *fil_chave(int i) { (void)i; return ""; }
int fil_adicionar(int i, int *e) { (void)i; (void)e; return 0; }
void fil_remover(int i) { (void)i; }
const char *simklauth_token(void) { return ""; }
static const char *clienteFalso = "chave-de-teste";
const char *nuvem_trakt_cliente(void) { return clienteFalso; }
const char *nuvem_simkl_cliente(void) { return "simkl-cliente"; }
const char *nuvem_simkl_app(void) { return "nuvio"; }
void nuvem_url_escapar(const char *v, char *dst, unsigned tam) {
  if (tam) snprintf(dst, tam, "%s", v ? v : "");
}

// ------------------------------------------------------------- trakt.c link
const char *cat_tipo_por_imdb(const char *imdb) { (void)imdb; return NULL; }
char *rede_baixar_st_retry(const char *url, int s, const char *const *c, int *st, int *rt) {
  (void)url; (void)s; (void)c; if (rt) *rt = 0; if (st) *st = 0; return NULL;
}
int rede_pedir(void *p, void *r) { (void)p; (void)r; return 0; }
void rede_resposta_limpar(void *r) { (void)r; }
unsigned long long cat_historico_geracao(void) { return 1; }
int cat_historico_definir_se_geracao(const char *i, const char *t, int v, unsigned long long g) {
  (void)i; (void)t; (void)v; (void)g; return 1;
}
void cat_historico_definir_id(const char *i, const char *t, int v) { (void)i; (void)t; (void)v; }
const char *i18n(const char *s) { return s; }
const char *ajustes_tmdb_idioma(void) { return "en-US"; }
int ajustes_tmdb_cw(void) { return 0; }
const char *desc_chave_tmdb(void) { return ""; }
const char *desc_tmdb_idioma(void) { return "en"; }
int ajustes_cw_proximo(void) { return 1; }
int cwo_conta_a_seguir(const char *id) { (void)id; return 0; }
void cwo_conta_trocar(const char *a, const char *b) { (void)a; (void)b; }
void cwo_marcar_estreia(const char *id, long long ms) { (void)id; (void)ms; }
int cwo_virada_aceita(long long e, long long a) { (void)e; (void)a; return 1; }
unsigned int SDL_GetTicks(void) { return 0; }
void marco(const char *m) { (void)m; }

// ------------------------------------------------------------------ ajudas
static void espera(void) {
  for (int i = 0; i < 5000 && lst_carregando(); i++) usleep(2000);
}
// Fase B (membros de uma lista) pode rodar DEPOIS de o spinner acabar: espera
// o retrato ficar FINAL na copia (a fase B aplicou e gravou). Quando a lista
// vai sair da copia, o teste nao espera por ela — pronto continua -1 e isso
// se confere direto.
static void esperaLista(long traktId) {
  for (int i = 0; i < 5000 && lst_membro_pronto(traktId) != 1; i++) usleep(2000);
}

static void trocarAtividade(const char *listas, const char *watchlist) {
  static char corpo[300];
  snprintf(corpo, sizeof corpo,
           "{\"lists\":{\"updated_at\":\"%s\"},\"watchlist\":{\"updated_at\":\"%s\"}}",
           listas, watchlist);
  atividadeResposta = corpo;
}

int main(void) {
  setbuf(stdout, NULL);   // sem buffer: o que passou fica no log mesmo ao abortar
  trakt_definir("token-fixo", "cliente-fixo");
  lst_iniciar();

  // ---- 1. PRIMEIRA LEITURA: sem copia, le tudo e GUARDA por conta+perfil. ----
  printf("== 1. primeira leitura guarda a copia\n");
  redeIniciar();
  listasResposta = LISTAS_DUAS;
  lst_pedir(LST_TRAKT);
  espera();                          // fase A: indice ja na tela
  esperaLista(1049904); esperaLista(2200311);
  CONFERE(lst_n() == 2, "duas listas na tela (veio %d)", lst_n());
  CONFERE(nReq == 6, "atividade + indice + 2 itens por lista (veio %d)", nReq);
  CONFERE(lst_remotas_n() == 2, "copia guardada com 2 listas (veio %d)", lst_remotas_n());
  CONFERE(dstoreAchar("listas-remotas-local-p1.txt") >= 0, "arquivo e da conta local, perfil 1");
  { const LstLista *a = lst_lista(0);
    CONFERE(a && !strcmp(a->titulo, "Terror") && a->traktId == 1049904 &&
            !strcmp(a->atualizadaEm, "2026-12-01T00:00:00.000Z"),
            "definicao com updated_at"); }
  CONFERE(lst_membro_inicial(1049904, "tt0133093") == 1 &&
          lst_membro_inicial(1049904, "tt0944947") == 0 &&
          lst_membro_inicial(2200311, "tt0944947") == 1 &&
          lst_membro_inicial(2200311, "tt0133093") == 0,
          "retrato de membros guardado");
  CONFERE(lst_membro_inicial(999, "tt0133093") == -1 &&
          lst_membro_inicial(1049904, NULL) == -1,
          "lista e item desconhecidos: -1");
  CONFERE(lst_membro_pronto(1049904) == 1 && lst_membro_pronto(999) == -1,
          "retrato pronto; lista fora da copia: -1");
  {
    LstMembroRetrato retratos[2];
    memset(retratos, 0, sizeof retratos);
    CONFERE(lst_membros_copiar("tt0133093", retratos, 1) == 1 &&
            retratos[0].lista.traktId == 1049904 && retratos[0].membro == 1 &&
            retratos[1].lista.traktId == 0, "copia limitada do retrato pessoal");
    CONFERE(lst_membros_copiar("tt0133093", retratos, 2) == 2 &&
            retratos[1].lista.traktId == 2200311 && retratos[1].membro == 0,
            "copia estados distintos no mesmo retrato");
    CONFERE(lst_membros_copiar("ttbad", retratos, 2) == -1 &&
            lst_membros_copiar("tt0133093", NULL, 2) == -1,
            "copia rejeita entradas invalidas");
  }

  // ---- 2. ATIVIDADE PARADA: copia guardada, NENHUM pedido de listas. ----
  printf("== 2. atividade parada serve a copia\n");
  redeIniciar();
  lst_pedir(LST_TRAKT);
  espera();
  CONFERE(lst_n() == 2, "copia publicada (veio %d)", lst_n());
  CONFERE(nReq == 1, "so last_activities (veio %d)", nReq);
  CONFERE(!strstr(reqLog[0], "/users/me/lists"), "nenhuma releitura de listas");
  { const LstLista *a = lst_lista(0);
    CONFERE(a && !strcmp(a->titulo, "Terror"), "copia preserva o conteudo"); }
  CONFERE(lst_membro_inicial(1049904, "tt0133093") == 1, "retrato intacto");

  // ---- 3. LISTAS MUDARAM: indice sai na hora, intocada reaproveita. ----
  printf("== 3. lista mudada re-le, intocada reaproveita\n");
  redeIniciar();
  trocarAtividade("2026-12-09T00:00:00.000Z", "2026-12-01T00:00:00.000Z");
  listasResposta = LISTAS_UMA;   // Comedia apagada no Trakt; Terror intocada
  lst_pedir(LST_TRAKT);
  espera();
  CONFERE(lst_n() == 1, "lista apagada sai da tela (veio %d)", lst_n());
  CONFERE(nReq == 2, "atividade + indice; itens da intocada NAO (veio %d)", nReq);
  CONFERE(lst_membro_pronto(1049904) == 1, "retrato da intocada pronto na hora");
  CONFERE(lst_membro_pronto(2200311) == -1, "apagada: nem retrato tem");
  { const LstLista *a = lst_lista(0);
    CONFERE(a && !strcmp(a->titulo, "Terror"), "lista que ficou continua");
    CONFERE(a && !strcmp(a->atualizadaEm, "2026-12-01T00:00:00.000Z"),
            "updated_at da intocada preservado"); }
  CONFERE(nReq == 2, "a Comedia apagada nao custa item nenhum (veio %d)", nReq);
  CONFERE(lst_remotas_n() == 1, "copia agora tem 1 lista (veio %d)", lst_remotas_n());
  CONFERE(lst_membro_inicial(1049904, "tt0133093") == 1,
          "retrato da intocada reaproveitado, nao relido");
  CONFERE(lst_membro_inicial(2200311, "tt0944947") == -1, "apagada: desconhecida");

  // ---- 4. FALHA: a copia guardada fica intacta, marcador tambem. ----
  printf("== 4. leitura falha preserva copia e marcadores\n");
  redeIniciar();
  trocarAtividade("2026-12-10T00:00:00.000Z", "2026-12-01T00:00:00.000Z");
  listasResposta = NULL;         // 503 simulado
  lst_pedir(LST_TRAKT);
  espera();
  CONFERE(lst_n() == 1, "tela segue com a copia (veio %d)", lst_n());
  CONFERE(lst_remotas_n() == 1, "copia intacta (veio %d)", lst_remotas_n());
  { const LstLista *a = lst_lista(0);
    CONFERE(a && !strcmp(a->atualizadaEm, "2026-12-01T00:00:00.000Z"),
            "marcador da lista nao avancou"); }
  CONFERE(strstr(lst_aviso(), "guardada") != NULL, "aviso diz que e copia guardada");
  // A proxima checada REPETE a leitura: o marcador falho nao travou a sincronia.
  redeIniciar();
  listasResposta = LISTAS_UMA;
  lst_pedir(LST_TRAKT);
  espera();
  CONFERE(nReq == 2, "falha anterior nao trava a proxima (veio %d)", nReq);
  CONFERE(lst_remotas_n() == 1, "copia recuperada");

  // ---- 5. ATIVIDADE ILEGIVEL nao e mudanca. ----
  printf("== 5. atividade ilegivel nao e mudanca\n");
  redeIniciar();
  atividadeFalha = 1;
  lst_pedir(LST_TRAKT);
  espera();
  CONFERE(nReq == 1, "so a tentativa de atividade (veio %d)", nReq);
  CONFERE(lst_n() == 1, "copia segue na tela");

  // ---- 6. PERFIL ISOLADO: perfil 2 comeca vazio e nao le a copia de 1. ----
  lst_esquecer();
  CONFERE(lst_membro_inicial(1049904, "tt0133093") == 1, "recarrega membros do disco");
  printf("== 6. isolamento por perfil\n");
  redeIniciar();
  perfilAtivo = 2;
  trocarAtividade("2026-12-01T00:00:00.000Z", "2026-12-01T00:00:00.000Z");
  listasResposta = LISTAS_UMA;
  lst_pedir(LST_TRAKT);
  espera();
  esperaLista(1049904);
  CONFERE(nReq == 4, "perfil novo le tudo, inclusive itens (veio %d)", nReq);
  CONFERE(lst_n() == 1 && lst_remotas_n() == 1, "copia propria montada");
  CONFERE(dstoreAchar("listas-remotas-local-p2.txt") >= 0, "arquivo e do perfil 2");
  // Voltando ao perfil 1: a atividade la (2026-12-10, ja lida no teste 4)
  // continua parada -> copia, sem releitura.
  redeIniciar();
  perfilAtivo = 1;
  atividadeResposta = "{\"lists\":{\"updated_at\":\"2026-12-10T00:00:00.000Z\"},"
    "\"watchlist\":{\"updated_at\":\"2026-12-01T00:00:00.000Z\"}}";
  lst_pedir(LST_TRAKT);
  espera();
  CONFERE(nReq == 1, "perfil 1 nao herdou leitura (veio %d)", nReq);
  CONFERE(lst_n() == 1, "copia do perfil 1 de volta");
  // Desconectar a conta apaga a copia DESTE perfil.
  perfilAtivo = 2;
  lst_esquecer_conta();
  CONFERE(dstoreAchar("listas-remotas-local-p2.txt") < 0, "copia do perfil 2 apagada");
  CONFERE(dstoreAchar("listas-remotas-local-p1.txt") >= 0, "copia do perfil 1 fica");
  perfilAtivo = 1;

  // ---- 7. RENOVACAO COMPLETA DIARIA: tudo pendente; erro deixa "desconhecido". ----
  printf("== 7. renovacao completa diaria\n");
  redeIniciar();
  listasResposta = LISTAS_UMA;
  lst_teste_hora(lst_hora_ms() + (24LL * 60 * 60 * 1000) + 1000);
  respostaInvalida = 1;
  lst_pedir(LST_TRAKT);
  espera();
  CONFERE(lst_membro_pronto(1049904) == 0, "falhou: retrato segue pendente (renovada depois)");
  CONFERE(lst_remotas_n() == 1, "copia fica de pe no erro de JSON");
  CONFERE(lst_membro_inicial(1049904, "tt0133093") == -1,
          "erro JSON: retrato vira desconhecido, nunca falso 'fora'");
  respostaInvalida = 0;
  redeIniciar();
  listasResposta = LISTAS_UMA;
  lst_pedir(LST_TRAKT);
  espera();
  esperaLista(1049904);
  CONFERE(nReq == 4, "um dia depois, indice + itens de novo (veio %d)", nReq);
  CONFERE(lst_membro_inicial(1049904, "tt0133093") == 1, "retrato refeito");
  lst_teste_hora(0);

  // ---- 8. OUTRO APARELHO MEXEU: escreve SO contra o retrato inicial. ----
  printf("== 8. escrita conta contra o retrato inicial\n");
  { // As duas listas ficam conhecidas primeiro (e o escolhedor teria aberto
    // com este retrato): Terror com o filme, Comedia sem.
    redeIniciar();
    trocarAtividade("2026-12-11T00:00:00.000Z", "2026-12-01T00:00:00.000Z");
    listasResposta = LISTAS_DUAS;
    lst_pedir(LST_TRAKT);
    espera();
    esperaLista(2200311);
    int inicial1 = lst_membro_inicial(1049904, "tt0133093");
    int inicial2 = lst_membro_inicial(2200311, "tt0133093");
    CONFERE(inicial1 == 1 && inicial2 == 0, "retrato antes do outro aparelho");
    // Enquanto a tela estava aberta, outro aparelho pôs o filme na Comedia.
    redeIniciar();
    trocarAtividade("2026-12-12T00:00:00.000Z", "2026-12-01T00:00:00.000Z");
    listasResposta = LISTAS_DUAS_COMEDIA_MEXIDA;
    itensComedia2 = 1;
    lst_pedir(LST_TRAKT);
    espera();
    esperaLista(2200311);
    CONFERE(lst_membro_inicial(2200311, "tt0133093") == 1,
            "copia guarda o que o outro aparelho fez");
    redeIniciar();
    { LstMembro m[2] = { { 1049904, inicial1, 0 }, { 2200311, inicial2, 0 } };
      int saidos = lst_membro_aplicar("tt0133093", "movie", m, 2);
      CONFERE(saidos == 1 && nPost == 1,
              "so o que o usuario decidiu sai (veio %d)", saidos);
      CONFERE(strstr(postLog[0], "lists/1049904/items/remove") &&
              strstr(postLog[0], "movies"),
              "remove da lista 1 com corpo de filme: %.200s", postLog[0]);
      CONFERE(!strstr(postLog[0], "2200311"),
              "a lista que so o outro aparelho mexeu nao e regravada");
    }
  }

  { LstMembro m[2] = { { 1049904, 1, 0 }, { 2200311, 0, 1 } };
    redeIniciar();
    int r = lst_membro_aplicar("tt0133093", "movie", m, 2);
    CONFERE(r == 0 && nPost == 0, "nao escreve se o estado atual ja e o desejado (r=%d posts=%d)", r, nPost);
    redeIniciar();
    r = lst_membro_aplicar_escopo("tt0133093", "movie", m, 2,
        perfis_sessao_geracao(), trakt_credencial_geracao() ^ 1ULL);
    CONFERE(r == -1 && nPost == 0, "worker antigo nao adota outra credencial");
    r = lst_membro_aplicar_escopo("tt0133093", "movie", m, 2,
        perfis_sessao_geracao() ^ 1ULL, trakt_credencial_geracao());
    CONFERE(r == -1 && nPost == 0, "worker antigo nao adota outro perfil");
  }
  // ---- 9. MEMBRO: diferenca simples e guardas. ----
  printf("== 9. membro: diferenca e guardas\n");
  redeIniciar();
  { LstMembro m[3] = { { 1049904, 0, 1 }, { 2200311, 1, 0 }, { 999000, 0, 0 } };
    int saidos = lst_membro_aplicar("tt0133093", "movie", m, 3);
    CONFERE(saidos == 2, "dois pedidos, nao tres (veio %d)", saidos);
    // PARIDADE DO WEB: add e POST /items (sem "/add"); remove e /items/remove.
    CONFERE(strstr(postLog[0], "lists/1049904/items") &&
            !strstr(postLog[0], "/remove"),
            "add na lista 1 e POST /items: %.200s", postLog[0]);
    CONFERE(strstr(postLog[1], "/remove"), "remove continua /items/remove");
  }
  { LstMembro m[2] = { { 1049904, 1, 0 }, { 2200311, 0, 1 } };
    redeIniciar(); postFalhaNumero = 1;
    int r = lst_membro_aplicar("tt0133093", "movie", m, 2);
    CONFERE(r == -1 && nPost == 1, "falha no primeiro POST interrompe sem sucesso parcial (r=%d posts=%d)", r, nPost);
    redeIniciar(); postFalhaNumero = 2;
    r = lst_membro_aplicar("tt0133093", "movie", m, 2);
    CONFERE(r == -1 && nPost == 2, "falha no segundo POST e comunicada (r=%d posts=%d)", r, nPost);
    redeIniciar();
    r = lst_membro_aplicar("tt0133093", "movie", m, 2);
    CONFERE(r == 1 && nPost == 1 && strstr(postLog[0], "lists/2200311/items"),
            "nova tentativa envia apenas a mudanca que falhou (r=%d posts=%d)", r, nPost);
    redeIniciar();
    { LstMembro vencida[2] = { { 999000, 0, 1 }, { 2200311, 0, 1 } };
      r = lst_membro_aplicar("tt0133093", "movie", vencida, 2);
      CONFERE(r == -1 && nPost == 0, "lista vencida nao vira sucesso parcial (r=%d posts=%d)", r, nPost);
    }
  }
  // Serie usa o corpo "shows"; nada a mudar = nenhum pedido.
  redeIniciar();
  { LstMembro m[2] = { { 1049904, 1, 1 }, { 2200311, 0, 0 } };
    CONFERE(lst_membro_aplicar("tt0944947", "series", m, 2) == 0 && nPost == 0,
            "sem diferenca, nenhum pedido");
    CONFERE(lst_membro_aplicar("tt0944947", "series", m, 0) == -1,
            "sem vetores, recusa");
  }
  // Sem credencial nao sai pedido.
  redeIniciar();
  trakt_esquecer();
  { LstMembro m[1] = { { 1049904, 0, 1 } };
    CONFERE(lst_membro_aplicar("tt0133093", "movie", m, 1) < 0 && nPost == 0,
            "sem credencial recusa"); }
  trakt_definir("token-fixo", "cliente-fixo");

  // ---- 10. O INDICE NAO ESPERA: membros baixam em paralelo, depois. ----
  printf("== 10. indice nao espera pelos membros\n");
  redeIniciar();
  trocarAtividade("2026-12-13T05:00:00.000Z", "2026-12-01T00:00:00.000Z");
  listasResposta = LISTAS_DUAS_MOVIDAS;   // as duas mudaram
  portaoSegurar = 2;                       // 1o pedido de itens de CADA lista
  lst_pedir(LST_TRAKT);
  espera();                                // fase A so: o portao segura a fase B
  CONFERE(lst_n() == 2, "indice na tela com membros ainda baixando (veio %d)", lst_n());
  CONFERE(nReq == 2, "so atividade + indice servidos (veio %d)", nReq);
  CONFERE(lst_membro_pronto(1049904) == 0 && lst_membro_pronto(2200311) == 0,
          "retratos das duas pendentes");
  CONFERE(lst_membro_inicial(1049904, "tt0133093") == -1,
          "pendente: o escolhedor nao chuta");
  CONFERE(portaoParalelo(), "as duas listas baixam ao mesmo tempo (2 fios no portao)");
  portaoAbrir();
  esperaLista(1049904); esperaLista(2200311);
  CONFERE(nReq == 6, "membros das duas listas vieram depois (veio %d)", nReq);
  CONFERE(lst_membro_pronto(1049904) == 1 && lst_membro_pronto(2200311) == 1,
          "retratos prontos no fim");
  CONFERE(lst_membro_inicial(1049904, "tt0133093") == 1 &&
          lst_membro_inicial(2200311, "tt0944947") == 1, "membros corretos");

  // ---- 11. OUTRO DONO NO MESMO PERFIL: nada da copia do anterior. ----
  printf("== 11. dono diferente no mesmo perfil\n");
  snprintf(contaAtiva, sizeof contaAtiva, "alice");
  trakt_definir("token-alice", "cliente-fixo");
  lst_esquecer();
  redeIniciar();
  trocarAtividade("2026-12-01T00:00:00.000Z", "2026-12-01T00:00:00.000Z");
  listasResposta = LISTAS_DUAS;
  lst_pedir(LST_TRAKT);
  espera();
  esperaLista(1049904); esperaLista(2200311);
  CONFERE(lst_n() == 2 && lst_remotas_n() == 2, "copia da alice montada");
  CONFERE(dstoreAchar("listas-remotas-u616c696365-p1.txt") >= 0, "arquivo e da alice");
  strcpy(contaAtiva, "shared");
  CONFERE(lst_remotas_n() == 0, "mesmo Trakt, outra conta Nuvio");
  strcpy(contaAtiva, "alice");
  CONFERE(lst_remotas_n() == 2, "restaura copia da alice");
  // BOB entra no MESMO perfil, com o Trakt offline: o indice falha e NADA da
  // alice aparece — nem tela, nem copia, nem aviso emprestado.
  snprintf(contaAtiva, sizeof contaAtiva, "bob");
  trakt_definir("token-bob", "cliente-fixo");
  lst_esquecer();
  redeIniciar();
  listasResposta = NULL;
  lst_pedir(LST_TRAKT);
  espera();
  CONFERE(lst_n() == 0, "nada da alice na tela (veio %d)", lst_n());
  CONFERE(strstr(lst_aviso(), "Não foi possível") != NULL,
          "aviso de falha, sem copia alheia: %.80s", lst_aviso());
  CONFERE(lst_remotas_n() == 0, "copia do bob nao nasceu da alheia");
  CONFERE(lst_membro_inicial(1049904, "tt0133093") == -1, "retrato alheio: desconhecido");
  CONFERE(dstoreAchar("listas-remotas-u616c696365-p1.txt") >= 0, "arquivo da alice intacto");
  CONFERE(dstoreAchar("listas-remotas-u626f62-p1.txt") < 0, "nenhum arquivo do bob");
  // BOB online: le tudo DELE.
  redeIniciar();
  listasResposta = LISTAS_DUAS;
  lst_pedir(LST_TRAKT);
  espera();
  esperaLista(1049904); esperaLista(2200311);
  CONFERE(lst_n() == 2 && lst_remotas_n() == 2, "copia do bob montada");
  CONFERE(dstoreAchar("listas-remotas-u626f62-p1.txt") >= 0, "arquivo e do bob");

  // ---- 12. TOKEN TROCADO NA MESMA CONTA: copia refeita; disco sem segredo. ----
  printf("== 12. token trocado, disco sem material de credencial\n");
  trakt_definir("token-bob-2", "cliente-fixo");   // renovacao/troca de token
  lst_esquecer();
  redeIniciar();
  trocarAtividade("2026-12-01T00:00:00.000Z", "2026-12-01T00:00:00.000Z"); // parada
  listasResposta = LISTAS_DUAS;
  lst_pedir(LST_TRAKT);
  espera();
  esperaLista(1049904); esperaLista(2200311);
  CONFERE(nReq == 6, "ligacao nova rele TUDO mesmo com atividade parada (veio %d)", nReq);
  CONFERE(lst_membro_inicial(1049904, "tt0133093") == 1, "retrato refeito");
  { int i = dstoreAchar("listas-remotas-u626f62-p1.txt");
    const char *conteudo = i >= 0 ? dstore[i].txt : "";
    CONFERE(i >= 0, "arquivo do bob regravado");
    CONFERE(!strstr(conteudo, "token-fixo") && !strstr(conteudo, "token-alice") &&
            !strstr(conteudo, "token-bob") && !strstr(conteudo, "Bearer") &&
            !strstr(conteudo, "Authorization"),
            "disco sem NENHUM material de credencial");
    CONFERE(strstr(conteudo, "#") == conteudo, "cabecalho comentado para quem ler");
  }

  // ---- 13. ESCRITA VENCIDA: logout no meio; escolhedor de outro dono. ----
  printf("== 13. escrita vencida\n");
  {
    LstMembro m[2] = { { 1049904, 1, 0 }, { 2200311, 0, 1 } };
    redeIniciar();
    CONFERE(lst_membro_aplicar("ttbad", "movie", m, 2) < 0 && !nPost,
            "identificador invalido nao gera POST");
    redeIniciar();
    postGatilho = mudarPerfil;
    int r = lst_membro_aplicar("tt0133093", "movie", m, 2);
    CONFERE(r == -1 && nPost == 1, "troca de perfil invalida a escrita em voo");
    CONFERE(dstoreAchar("listas-remotas-u626f62-p2.txt") < 0,
            "escrita antiga nao cria copia para o novo perfil");
    perfilAtivo = 1;
  }
  redeIniciar();
  { // (a) logout DURANTE os POSTs: o primeiro sai, o segundo nao.
    LstMembro m[2] = { { 1049904, 1, 0 }, { 2200311, 0, 1 } };
    postGatilho = trakt_esquecer;
    int saidos = lst_membro_aplicar("tt0133093", "movie", m, 2);
    CONFERE(saidos == -1 && nPost == 1,
            "logout no meio: para no primeiro (veio %d, %d posts)", saidos, nPost);
    postGatilho = NULL;
  }
  trakt_definir("token-bob-2", "cliente-fixo");
  redeIniciar();
  // (b) escolhedor aberto na conta anterior, aplicado depois da troca: recusa.
  snprintf(contaAtiva, sizeof contaAtiva, "carol");
  trakt_definir("token-carol", "cliente-fixo");
  lst_esquecer();                    // carol ainda nao tem copia nenhuma
  redeIniciar();
  { LstMembro m[1] = { { 1049904, 1, 0 } };   // diferenca de verdade
    int saidos = lst_membro_aplicar("tt0133093", "movie", m, 1);
    CONFERE(saidos == -1 && nPost == 0,
            "escolhedor de outro dono recusa (veio %d)", saidos);
  }
  // (c) inicial desconhecido nao vira pedido nenhum.
  { LstMembro m[2] = { { 1049904, -1, 1 }, { 2200311, -1, 0 } };
    CONFERE(lst_membro_aplicar("tt0133093", "movie", m, 2) == 0 && nPost == 0,
            "inicial desconhecido: sem pedido");
  }

  // Fim: volta ao estado base e deixa tudo assentado (nenhum fio a correr).
  contaAtiva[0] = 0;
  trakt_definir("token-fixo", "cliente-fixo");
  redeIniciar();
  trocarAtividade("2026-12-13T05:00:00.000Z", "2026-12-01T00:00:00.000Z");
  listasResposta = LISTAS_DUAS_MOVIDAS;
  lst_pedir(LST_TRAKT);
  espera();
  esperaLista(1049904); esperaLista(2200311);

  grande = 1;
  redeIniciar();
  listasResposta = LISTAS_UMA;
  lst_teste_hora(lst_hora_ms() + 2LL * 86400000);
  lst_pedir(LST_TRAKT);
  espera();
  esperaLista(1049904);
  CONFERE(lst_membro_inicial(1049904, "tt0000120") == 1, "segunda pagina lida");
  CONFERE(lst_membro_inicial(1049904, "tt0000121") == -1, "pagina curta excede teto");
  lst_esquecer();
  CONFERE(lst_membro_inicial(1049904, "tt0000121") == -1, "teto persiste no disco");

  if (falhas) { printf("listas43: %d falha(s)\n", falhas); return 1; }
  printf("listas43: ok\n");
  return 0;
}
