// Transporte HTTP do sync MDBList, com rede falsa: o mdblistauth real (com
// POST/GET falsos) alimenta o vinculo e o adapter e exercido por um
// rede_pedir falso que grava URL e cabecalhos (tests/mdblistrede.c).
#include "../src/mdblistauth.c"
#include "../src/mdblistrede.c"
#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

// ---- disco em memoria (mesmo conjunto do mdblistauth) ----------------------

#define ARQ_MAX 32
static struct { char nome[208]; char *conteudo; } arqs[ARQ_MAX];
static pthread_mutex_t travaArq = PTHREAD_MUTEX_INITIALIZER;

static int achar(const char *nome) {
  int i;
  for (i = 0; i < ARQ_MAX; i++) if (arqs[i].conteudo && !strcmp(arqs[i].nome, nome)) return i;
  return -1;
}
char *dados_ler(const char *nome) {
  char *r = NULL;
  int i;
  pthread_mutex_lock(&travaArq);
  i = achar(nome);
  if (i >= 0) r = strdup(arqs[i].conteudo);
  pthread_mutex_unlock(&travaArq);
  return r;
}
int dados_gravar(const char *nome, const char *conteudo) {
  int i;
  pthread_mutex_lock(&travaArq);
  i = achar(nome);
  if (i < 0) for (i = 0; i < ARQ_MAX && arqs[i].conteudo; i++);
  if (i >= ARQ_MAX) { pthread_mutex_unlock(&travaArq); return 0; }
  free(arqs[i].conteudo);
  arqs[i].conteudo = strdup(conteudo);
  snprintf(arqs[i].nome, sizeof arqs[i].nome, "%s", nome);
  pthread_mutex_unlock(&travaArq);
  return 1;
}
int dados_gravar_leve(const char *nome, const char *conteudo) { return dados_gravar(nome, conteudo); }
int dados_apagar(const char *nome) {
  int i;
  pthread_mutex_lock(&travaArq);
  i = achar(nome);
  if (i >= 0) { free(arqs[i].conteudo); arqs[i].conteudo = NULL; }
  pthread_mutex_unlock(&travaArq);
  return 1;
}

// ---- rede fixa -------------------------------------------------------------

static char chaveMock[64];
static char respPedir[2048]; static int stPedir;
static char respPoll[2048];  static int stPoll;
static char respUser[1024];  static int userFalha;
static char ultimoCorpo[2048], ultimoUrl[300], getUrl[300], bearer[512];
static int pedidos;

char *rede_postar_st_retry(const char *u, int s, const char *const *c,
                           const char *b, int *st, int *ra) {
  (void)s; (void)c;
  pedidos++;
  snprintf(ultimoUrl, sizeof ultimoUrl, "%s", u);
  snprintf(ultimoCorpo, sizeof ultimoCorpo, "%s", b ? b : "");
  *ra = 0;
  if (strstr(u, "device-authorization")) { *st = stPedir; return strdup(respPedir); }
  *st = stPoll;
  return strdup(respPoll);
}

char *rede_baixar_com(const char *u, int s, const char *const *cab) {
  int i;
  (void)s;
  snprintf(getUrl, sizeof getUrl, "%s", u);
  bearer[0] = 0;
  for (i = 0; cab && cab[i]; i++)
    if (!strncmp(cab[i], "Authorization: Bearer ", 22))
      snprintf(bearer, sizeof bearer, "%s", cab[i] + 22);
  if (userFalha) return NULL;
  return strdup(respUser);
}

const char *nuvem_mdblist_cliente(void) { return chaveMock; }
const char *i18n(const char *s) { return s; }

// ---- rede_pedir falso (o adapter em teste) ---------------------------------

static char reqUrl[600];
static char reqAccept[64], reqBearer[512], reqType[64], reqMethod[16], reqBody[512];
static char respCab[256];
static char respCorpo[2048];
static int stFake;
static int primeiro401;      // 1 = a PRIMEIRA chamada responde 401, as demais 200
static int transporteMorto;
static int chamadasRede;
static int seguiaRedirect;
static int trocarPerfilNoPedido;
static int trocarSessaoNoPedido;
static int invalidarNoPedido;
static uint64_t sessaoTeste = 1;
uint64_t perfis_sessao_geracao(void) { return sessaoTeste; }
int perfis_sessao_atual(uint64_t g) { return g == sessaoTeste; }

int rede_pedir(const RedePedido *p, RedeResposta *r) {
  int i, st;
  chamadasRede++;
  seguiaRedirect = p->seguir;
  snprintf(reqUrl, sizeof reqUrl, "%s", p->url);
  snprintf(reqMethod, sizeof reqMethod, "%s", p->metodo ? p->metodo : "GET");
  reqBody[0] = 0;
  if (p->corpo && p->n_corpo < sizeof reqBody) { memcpy(reqBody, p->corpo, p->n_corpo); reqBody[p->n_corpo] = 0; }
  reqAccept[0] = reqBearer[0] = reqType[0] = 0;
  for (i = 0; p->cabecalhos && p->cabecalhos[i]; i++) {
    if (!strncmp(p->cabecalhos[i], "Content-Type:", 13))
      snprintf(reqType, sizeof reqType, "%s", p->cabecalhos[i] + 13);
    if (!strncmp(p->cabecalhos[i], "Accept:", 7))
      snprintf(reqAccept, sizeof reqAccept, "%s", p->cabecalhos[i] + 7);
    if (!strncmp(p->cabecalhos[i], "Authorization: Bearer ", 22))
      snprintf(reqBearer, sizeof reqBearer, "%s", p->cabecalhos[i] + 22);
  }
  memset(r, 0, sizeof *r);
  if (transporteMorto) { r->erro = REDE_INDISPONIVEL; return REDE_INDISPONIVEL; }
  st = primeiro401 ? (chamadasRede == 1 ? 401 : 200) : stFake;
  r->status = st;
  r->corpo = strdup(respCorpo);
  r->cabecalhos = strdup(respCab);
  r->n_corpo = strlen(respCorpo);
  if (trocarPerfilNoPedido) { trocarPerfilNoPedido = 0; mdblistauth_carregar_perfil(2); }
  if (trocarSessaoNoPedido) { trocarSessaoNoPedido = 0; ++sessaoTeste; }
  if (invalidarNoPedido) {
    invalidarNoPedido = 0;
    pthread_mutex_lock(&trava);
    token[0] = refresh[0] = 0; /* invalid_grant during the request */
    pthread_mutex_unlock(&trava);
  }
  return REDE_OK;
}

void rede_resposta_limpar(RedeResposta *r) {
  if (!r) return;
  free(r->corpo);
  free(r->cabecalhos);
  memset(r, 0, sizeof *r);
}

static void terminar(void) {
  for (int i = 0; i < 5000 && !fioPronto; i++) usleep(1000);
  assert(fioPronto);
}

static void *solicitarRenovacao(void *arg) {
  mdblistauth_renovar_escopo((const MbaEscopo *)arg);
  return NULL;
}

int main(void) {
  MdbSyncTransporte t;
  MbaEscopo escopo;
  char *cursor;
  int status, antes;
  char *corpo;
  char linha[200];

  // Vinculo feliz (mesma sequencia do mdblistauth): LIGADO com token at1.
  snprintf(chaveMock, sizeof chaveMock, "chave-app");
  snprintf(respPedir, sizeof respPedir,
           "{\"device_code\":\"dc1\",\"user_code\":\"ABCD-WXYZ\","
           "\"verification_uri\":\"https://mdblist.com/activate\","
           "\"interval\":2,\"expires_in\":600}");
  stPedir = 200;
  mdblistauth_passo(1);
  mdblistauth_comecar(); terminar();
  mdblistauth_passo(1000); terminar();
  assert(mdblistauth_estado() == MBA_AGUARDANDO);
  snprintf(respPoll, sizeof respPoll,
           "{\"access_token\":\"at1\",\"refresh_token\":\"rt1\","
           "\"token_type\":\"Bearer\",\"expires_in\":3600,\"scope\":\"read write\"}");
  stPoll = 200;
  snprintf(respUser, sizeof respUser, "{\"user_id\":42,\"username\":\"ana\"}");
  mdblistauth_passo(17000); terminar();
  assert(mdblistauth_estado() == MBA_LIGADO && !strcmp(mdblistauth_token(), "at1"));

  t = mdblistrede_transporte(&escopo);
  cursor = malloc(64);

  // 1) GET com query: URL certa, Accept + Bearer, corpo e cursor do header.
  snprintf(respCorpo, sizeof respCorpo, "{\"movies\":[{\"movie\":{\"ids\":{\"tmdb\":10}}}}]");
  snprintf(respCab, sizeof respCab, "Content-Type: application/json\nX-Next-Cursor: abc12\n");
  stFake = 200;
  corpo = t.pedir(t.ctx, "/sync/watched", "limit=1000&append_to_response=poster",
                  cursor, 64, &status);
  assert(corpo && !strcmp(corpo, respCorpo));
  assert(status == 200 && !strcmp(cursor, "abc12"));
  assert(seguiaRedirect == 0); /* referência rejeita redirecionamentos */
  assert(!strcmp(reqUrl, "https://api.mdblist.com/sync/watched?limit=1000&append_to_response=poster"));
  assert(!strcmp(reqAccept, " application/json") && !strcmp(reqBearer, "at1"));
  free(corpo);

  // 2) 401: renovacao pelo refresh token e retry com o Bearer novo.
  //    respPoll agora responde o grant de refresh com credencial rotacionada.
  mdblistauth_passo(1);                        // recolhe o fio do poll anterior
  chamadasRede = 0;                            // o roteiro de 401 recomeca aqui
  snprintf(respPoll, sizeof respPoll,
           "{\"access_token\":\"at2\",\"refresh_token\":\"rt2\","
           "\"token_type\":\"Bearer\",\"expires_in\":3600,\"scope\":\"read write\"}");
  snprintf(respCorpo, sizeof respCorpo, "{\"movies\":[]}");
  respCab[0] = 0;
  primeiro401 = 1;                             // 401 na primeira, 200 na retry
  corpo = t.pedir(t.ctx, "/sync/ratings", "", cursor, 64, &status);
  primeiro401 = 0;
  assert(corpo != NULL && !strcmp(corpo, "{\"movies\":[]}"));
  assert(status == 200);
  assert(!strcmp(reqBearer, "at2"));           // segundo pedido com token novo
  assert(!strcmp(getUrl, "https://api.mdblist.com/user"));   // renovacao correu
  assert(!strcmp(mdblistauth_token(), "at2"));
  free(corpo);

  // 3) 401 duas vezes: NULL com status 401 (renovacao nao muda o token).
  mdblistauth_passo(1);                        // recolhe o fio da renovacao
  stPoll = 400;
  snprintf(respPoll, sizeof respPoll, "{\"error\":\"invalid_grant\"}");
  stFake = 401;
  corpo = t.pedir(t.ctx, "/sync/watched", "", cursor, 64, &status);
  assert(!corpo && status == 401);
  // invalid_grant apagou o vinculo no mdblistauth.
  assert(!mdblistauth_ligado());

  // 4) Sem vinculo: nem sai daqui (nenhuma chamada de rede a mais).
  antes = chamadasRede;
  corpo = t.pedir(t.ctx, "/sync/watched", "", cursor, 64, &status);
  assert(!corpo && status == 401 && chamadasRede == antes);

  // 5) Caminho invalido: rejeitado antes da rede.
  corpo = t.pedir(t.ctx, "sync/watched", "", cursor, 64, &status);
  assert(!corpo && status == -1 && chamadasRede == antes);

  // 6) Transporte morto: status 0 e NULL.
  snprintf(linha, sizeof linha, "at5\trt5\t%ld\t42\tana", (long)time(NULL) + 3600);
  assert(dados_gravar("mdblist-v2-anon-p1.txt", linha));
  assert(mdblistauth_carregar_perfil(1) == 1 && mdblistauth_ligado());
  t = mdblistrede_transporte(&escopo);
  transporteMorto = 1;
  corpo = t.pedir(t.ctx, "/sync/watched", "", cursor, 64, &status);
  assert(!corpo && status == 0);
  transporteMorto = 0;

  // 7) Journal 409 atravessa (o paginar decide o nulo).
  stFake = 409;
  snprintf(respCorpo, sizeof respCorpo, "{\"requires_full_sync\":true}");
  corpo = t.pedir(t.ctx, "/sync/journal", "", cursor, 64, &status);
  assert(!corpo && status == 409);

  // A response for profile 1 must not be delivered after switching to 2.
  snprintf(linha, sizeof linha, "at6\trt6\t%ld\t43\toutra", (long)time(NULL) + 3600);
  assert(dados_gravar("mdblist-v2-anon-p2.txt", linha));
  stFake = 200; trocarPerfilNoPedido = 1;
  corpo = t.pedir(t.ctx, "/sync/watched", "", cursor, 64, &status);
  assert(!corpo);
  /* A stale transport cannot fetch another page, even after switching back. */
  antes = chamadasRede;
  corpo = t.pedir(t.ctx, "/sync/watched", "page=2", cursor, 64, &status);
  assert(!corpo && chamadasRede == antes);
  assert(mdblistauth_carregar_perfil(1) == 1);
  corpo = t.pedir(t.ctx, "/sync/watched", "page=2", cursor, 64, &status);
  assert(!corpo && chamadasRede == antes);

  /* A 401 arriving after a switch must not refresh the new profile. */
  t = mdblistrede_transporte(&escopo);
  stFake = 401; trocarPerfilNoPedido = 1; antes = pedidos;
  corpo = t.pedir(t.ctx, "/sync/watched", "", cursor, 64, &status);
  assert(!corpo && pedidos == antes && mdblistauth_perfil() == 2);

  /* Do not accept a response if refresh invalidates this binding in flight. */
  t = mdblistrede_transporte(&escopo);
  stFake = 200; invalidarNoPedido = 1;
  corpo = t.pedir(t.ctx, "/sync/watched", "", cursor, 64, &status);
  assert(!corpo);
  assert(mdblistauth_carregar_perfil(2) == 1);

  /* Reload and session replacement invalidate the old scope too. */
  t = mdblistrede_transporte(&escopo);
  assert(mdblistauth_carregar() == 1);
  antes = chamadasRede;
  corpo = t.pedir(t.ctx, "/sync/watched", "", cursor, 64, &status);
  assert(!corpo && chamadasRede == antes);
  t = mdblistrede_transporte(&escopo);
  stFake = 200; trocarSessaoNoPedido = 1;
  corpo = t.pedir(t.ctx, "/sync/watched", "", cursor, 64, &status);
  assert(!corpo);

  /* Main-loop ticks may overlap a refresh requested by the sync worker. */
  assert(mdblistauth_carregar_perfil(2) == 1);
  mdblistauth_passo(1);
  t = mdblistrede_transporte(&escopo);
  stPoll = 200;
  snprintf(respPoll, sizeof respPoll,
           "{\"access_token\":\"at7\",\"refresh_token\":\"rt7\","
           "\"token_type\":\"Bearer\",\"expires_in\":3600,\"scope\":\"write\"}");
  { pthread_t solicitante;
    assert(pthread_create(&solicitante, NULL, solicitarRenovacao, &escopo) == 0);
    for (unsigned i = 0; i < 1000; i++) mdblistauth_passo(20000 + i);
    assert(pthread_join(solicitante, NULL) == 0);
    if (fioVivo) terminar();
    mdblistauth_passo(22000);
  }

  free(cursor);
  mdblistauth_esquecer();
  printf("PASS mdblistrede: bearer, cursor, 401 com renovacao e falhas\n");
  return 0;
}
