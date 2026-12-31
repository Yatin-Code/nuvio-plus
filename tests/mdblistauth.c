// Vinculo MDBList por perfil: fluxo de dispositivo, tokens, renovacao,
// revogacao e isolamento. Sem rede e sem disco: respostas fixas e "disco" em
// memoria, como o trakt610_auth. Os tokens sao de mentira.
#include "../src/mdblistauth.c"
#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

// Profile-session double uses the same generation and lock contract as perfis.
static pthread_mutex_t sessaoTesteTrava = PTHREAD_MUTEX_INITIALIZER;
static _Atomic uint64_t sessaoTesteGeracao;
static pthread_mutex_t observadorTrava = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t observadorCond = PTHREAD_COND_INITIALIZER;
static int observarSoltura, soltouSessao;
#ifndef MDB_TEST_REAL_SESSION
uint64_t perfis_sessao_geracao(void) { return atomic_load(&sessaoTesteGeracao); }
int perfis_sessao_atual(uint64_t g) { return g == atomic_load(&sessaoTesteGeracao); }
int perfis_sessao_travar(uint64_t g) {
  pthread_mutex_lock(&sessaoTesteTrava);
  if (perfis_sessao_atual(g)) return 1;
  pthread_mutex_unlock(&sessaoTesteTrava);
  return 0;
}
void perfis_sessao_destravar(void) {
  pthread_mutex_unlock(&sessaoTesteTrava);
  pthread_mutex_lock(&observadorTrava);
  if (observarSoltura) { soltouSessao = 1; pthread_cond_signal(&observadorCond); }
  pthread_mutex_unlock(&observadorTrava);
}
#endif
static void *testarGuardOcupado(void *arg) {
  MbaEscopo *s = arg; char nome[208];
  int ok = mdblistauth_escopo_travar(s, nome, sizeof nome);
  if (ok) mdblistauth_escopo_destravar();
  return (void *)(uintptr_t)ok;
}

// Fail only the entropy source; the test disk and network are already fake.
static int falhaEntropia;
FILE *__real_fopen(const char *, const char *);
FILE *__wrap_fopen(const char *nome, const char *modo) {
  if (falhaEntropia && !strcmp(nome, "/dev/urandom")) return NULL;
  return __real_fopen(nome, modo);
}

// ---- disco em memoria ---------------------------------------------------

#define ARQ_MAX 32
static struct { char nome[208]; char *conteudo; } arqs[ARQ_MAX];
static pthread_mutex_t travaArq = PTHREAD_MUTEX_INITIALIZER;
static int falhaGravarToken;
static _Atomic int gravacoesRecusadas;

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
  if (falhaGravarToken && !strncmp(nome, "mdblist-v2-", 11) && !strstr(nome, "-fluxo-")) { gravacoesRecusadas++; return 0; }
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

// ---- rede fixa ------------------------------------------------------------

static char chaveMock[64];
static char respPedir[2048]; static int stPedir;
static char respToken[2048]; static int stToken;
static char respUser[1024];  static int userFalha;
static int transporteMorto;
static int atrasaToken;
static pthread_mutex_t tokenGate = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t tokenCond = PTHREAD_COND_INITIALIZER;
static int bloquearToken, tokenEntrou, liberarToken;
static char ultimoCorpo[2048], ultimoUrl[300], revogaCorpo[2048], getUrl[300], bearer[512];
static _Atomic int pedidos;

char *rede_postar_st_retry(const char *u, int s, const char *const *c,
                           const char *b, int *st, int *ra) {
  (void)s; (void)c;
  pedidos++;
  snprintf(ultimoUrl, sizeof ultimoUrl, "%s", u);
  snprintf(ultimoCorpo, sizeof ultimoCorpo, "%s", b ? b : "");
  *ra = 0;
  if (transporteMorto) { *st = 0; return NULL; }
  if (strstr(u, "revoke_token")) {
    snprintf(revogaCorpo, sizeof revogaCorpo, "%s", b ? b : "");
    *st = 200;
    return strdup("{}");
  }
  if (strstr(u, "device-authorization")) { *st = stPedir; return strdup(respPedir); }
  if (atrasaToken) usleep(200 * 1000);
  pthread_mutex_lock(&tokenGate);
  if (bloquearToken) {
    tokenEntrou = 1; pthread_cond_signal(&tokenCond);
    while (!liberarToken) pthread_cond_wait(&tokenCond, &tokenGate);
  }
  pthread_mutex_unlock(&tokenGate);
  *st = stToken;
  return strdup(respToken);
}
static pthread_mutex_t userGate = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t userCond = PTHREAD_COND_INITIALIZER;
static int bloquearUser, userEntrou, liberarUser;
char *rede_baixar_com(const char *u, int s, const char *const *cab) {
  int i;
  (void)s;
  snprintf(getUrl, sizeof getUrl, "%s", u);
  bearer[0] = 0;
  for (i = 0; cab && cab[i]; i++)
    if (!strncmp(cab[i], "Authorization: Bearer ", 22))
      snprintf(bearer, sizeof bearer, "%s", cab[i] + 22);
  pthread_mutex_lock(&userGate);
  if (bloquearUser) {
    userEntrou = 1;
    pthread_cond_signal(&userCond);
    while (!liberarUser) pthread_cond_wait(&userCond, &userGate);
  }
  pthread_mutex_unlock(&userGate);
  if (userFalha) return NULL;
  return strdup(respUser);
}

// ---- ambiente ---------------------------------------------------------------

const char *nuvem_mdblist_cliente(void) { return chaveMock; }
const char *i18n(const char *s) { return s; }
static const char *donoFalso = "";
static int identidadeIndisponivel;
#ifndef MDB_TEST_REAL_SESSION
int sessao_logada(void) { return identidadeIndisponivel || *donoFalso != 0; }
int sessao_identidade_local_copiar(char *u, size_t nu, char *j, size_t nj) {
  if (identidadeIndisponivel) { u[0] = 0; j[0] = 0; return 0; }
  snprintf(u, nu, "%s", donoFalso);
  snprintf(j, nj, "%s", *donoFalso ? "fixture" : "");
  return *donoFalso != 0;
}
const char *sessao_usuario(void) { return donoFalso; }

#endif

static void terminar(void) {
  for (int i = 0; i < 5000 && !fioPronto; i++) usleep(1000);
  assert(fioPronto);
}
static char *coluna(const char *arq, int col) {
  char *b = dados_ler(arq), *c;
  int i;
  if (!b) return NULL;
  { char *fim = b + strlen(b);
    while (fim > b && (fim[-1] == '\n' || fim[-1] == '\r')) *--fim = 0; }
  c = b;
  for (i = 0; i < col && c; i++) { char *t = strchr(c, '\t'); if (!t) { free(b); return NULL; } c = t + 1; }
  if (!c) { free(b); return NULL; }
  { char *t = strchr(c, '\t'); if (t) *t = 0; }
  memmove(b, c, strlen(c) + 1);
  return b;
}

static int colunaIgual(const char *arq, int col, const char *esperado) {
  char *v = coluna(arq, col);
  int ok = v && !strcmp(v, esperado);
  free(v);
  return ok;
}
#define FLUXO(p) (arqFluxoDono((p), donoFalso).s)
#define TOKEN(p) (arqTokenDono((p), donoFalso).s)

// Recolhe um fio terminado sem disparar poll novo (estado fora de AGUARDANDO).
static void recolher(void) { mdblistauth_passo(1); }

int main(void) {
  char primeiroId[33];
  // Pacote sem chave: erro imediato e claro, sem pedido.
  mdblistauth_comecar(); terminar();
  assert(mdblistauth_estado() == MBA_ERRO && pedidos == 0);
  assert(strstr(mdblistauth_erro(), "chave"));

  // Vinculo feliz: codigo exibido, poll respeita o intervalo, /user completa.
  snprintf(chaveMock, sizeof chaveMock, "chave-app");
  snprintf(respPedir, sizeof respPedir,
           "{\"device_code\":\"dc1\",\"user_code\":\"ABCD-WXYZ\","
           "\"verification_uri\":\"https://mdblist.com/activate\","
           "\"interval\":2,\"expires_in\":600}");
  stPedir = 200;
  recolher();
  mdblistauth_comecar(); terminar();
  mdblistauth_passo(1000); terminar();
  assert(mdblistauth_estado() == MBA_AGUARDANDO);
  assert(!strcmp(mdblistauth_codigo(), "ABCD-WXYZ"));
  assert(!strcmp(mdblistauth_url(), "https://mdblist.com/activate"));
  assert(strstr(ultimoCorpo, "client_id=chave-app"));
  assert(strstr(ultimoCorpo, "scope=write"));
  { char *d = dados_ler(FLUXO(1)); assert(d); free(d); }

  // Poll pendente: saiu no passo(1000); o proximo so no intervalo (3000).
  snprintf(respToken, sizeof respToken, "{\"error\":\"authorization_pending\"}");
  stToken = 400;
  mdblistauth_passo(2500); assert(pedidos == 2);
  mdblistauth_passo(3000); terminar();
  assert(mdblistauth_estado() == MBA_AGUARDANDO && pedidos == 3);

  // slow_down empurra o proximo poll em 5s (interval 2 -> 7: proximo em 10000).
  snprintf(respToken, sizeof respToken, "{\"error\":\"slow_down\"}");
  mdblistauth_passo(9999); assert(pedidos == 3);
  mdblistauth_passo(10000); terminar();

  // Token completo liga o vinculo; /user com Bearer completa id e nome.
  snprintf(respToken, sizeof respToken,
           "{\"access_token\":\"at1\",\"refresh_token\":\"rt1\","
           "\"token_type\":\"Bearer\",\"expires_in\":3600,\"scope\":\"read write\"}");
  stToken = 200;
  snprintf(respUser, sizeof respUser, "{\"user_id\":42,\"username\":\"ana\"}");
  mdblistauth_passo(17000); terminar();
  assert(mdblistauth_estado() == MBA_LIGADO);
  assert(mdblistauth_ligado() && !strcmp(mdblistauth_token(), "at1"));
  assert(mdblistauth_usuario_id() == 42 && !strcmp(mdblistauth_usuario_nome(), "ana"));
  assert(!strcmp(getUrl, "https://api.mdblist.com/user"));
  assert(!strcmp(bearer, "at1"));
  assert(colunaIgual(TOKEN(1), 0, "at1"));
  assert(colunaIgual(TOKEN(1), 1, "rt1"));
  assert(colunaIgual(TOKEN(1), 3, "42"));
  assert(colunaIgual(TOKEN(1), 4, "ana"));
  assert(vinculoValido(vinculo) && colunaIgual(TOKEN(1), 5, vinculo));
  snprintf(primeiroId, sizeof primeiroId, "%s", vinculo);
  assert(!dados_ler(FLUXO(1)));

  // Escopo sem write recusa com mensagem propria; o fluxo morre.
  recolher();
  mdblistauth_esquecer();
  mdblistauth_comecar(); terminar();
  assert(mdblistauth_estado() == MBA_AGUARDANDO);
  snprintf(respToken, sizeof respToken,
           "{\"access_token\":\"at2\",\"refresh_token\":\"rt2\","
           "\"token_type\":\"bearer\",\"expires_in\":3600,\"scope\":\"read\"}");
  mdblistauth_passo(40000); terminar();
  assert(mdblistauth_estado() == MBA_ERRO);
  assert(strstr(mdblistauth_erro(), "gravar"));
  assert(!dados_ler(FLUXO(1)));

  // token_type estranho e expires_in zero caem fora, com a mensagem certa.
  recolher();
  mdblistauth_comecar(); terminar();
  snprintf(respToken, sizeof respToken,
           "{\"access_token\":\"at3\",\"refresh_token\":\"rt3\","
           "\"token_type\":\"mac\",\"expires_in\":3600}");
  mdblistauth_passo(60000); terminar();
  assert(mdblistauth_estado() == MBA_ERRO && strstr(mdblistauth_erro(), "inválida"));
  recolher();
  mdblistauth_comecar(); terminar();
  snprintf(respToken, sizeof respToken,
           "{\"access_token\":\"at3\",\"refresh_token\":\"rt3\","
           "\"token_type\":\"bearer\",\"expires_in\":0}");
  mdblistauth_passo(80000); terminar();
  assert(mdblistauth_estado() == MBA_ERRO && strstr(mdblistauth_erro(), "inválida"));

  // URL de verificacao de outro servidor nao vale.
  recolher();
  mdblistauth_esquecer();
  snprintf(respPedir, sizeof respPedir,
           "{\"device_code\":\"dc9\",\"user_code\":\"CODE\","
           "\"verification_uri\":\"https://mdblist.com.evil/activate\","
           "\"interval\":2,\"expires_in\":600}");
  mdblistauth_comecar(); terminar();
  assert(mdblistauth_estado() == MBA_ERRO && strstr(mdblistauth_erro(), "HTTP"));

  // access_denied e expired_token encerram com mensagens proprias.
  snprintf(respPedir, sizeof respPedir,
           "{\"device_code\":\"dc1\",\"user_code\":\"ABCD-WXYZ\","
           "\"verification_uri\":\"https://mdblist.com/activate\","
           "\"interval\":2,\"expires_in\":600}");
  recolher();
  mdblistauth_esquecer();
  mdblistauth_comecar(); terminar();
  snprintf(respToken, sizeof respToken, "{\"error\":\"access_denied\"}");
  stToken = 400;
  mdblistauth_passo(100000); terminar();
  assert(mdblistauth_estado() == MBA_ERRO && strstr(mdblistauth_erro(), "negada"));
  recolher();
  mdblistauth_comecar(); terminar();
  snprintf(respToken, sizeof respToken, "{\"error\":\"expired_token\"}");
  mdblistauth_passo(120000); terminar();
  assert(mdblistauth_estado() == MBA_ERRO && strstr(mdblistauth_erro(), "expirou"));

  // Autorizacao que chega DEPOIS da troca de perfil vai ao arquivo de quem
  // pediu o codigo; a tela do perfil novo nao ve nada.
  recolher();
  mdblistauth_esquecer();
  mdblistauth_comecar(); terminar();
  snprintf(respToken, sizeof respToken,
           "{\"access_token\":\"at9\",\"refresh_token\":\"rt9\","
           "\"token_type\":\"bearer\",\"expires_in\":3600}");
  stToken = 200;
  atrasaToken = 1;
  mdblistauth_passo(140000);                             // poll sai e demora
  assert(mdblistauth_carregar_perfil(2) == 0);           // troca com o poll no ar
  terminar();                                            // resposta chegou
  atrasaToken = 0;
  { char *t1 = coluna(TOKEN(1), 0);
    assert(t1 && !strcmp(t1, "at9")); free(t1); }        // arquivo do 1
  assert(mdblistauth_estado() == MBA_PARADO);            // tela do 2 nao ve nada
  assert(!mdblistauth_ligado());
  mdblistauth_carregar_perfil(1);
  assert(mdblistauth_estado() == MBA_LIGADO && !strcmp(mdblistauth_token(), "at9"));
  assert(vinculoValido(vinculo) && strcmp(primeiroId, vinculo));

  // Vinculo do 2: comecar nele nao apaga o do 1.
  mdblistauth_carregar_perfil(2);
  recolher();
  mdblistauth_comecar(); terminar();
  snprintf(respToken, sizeof respToken,
           "{\"access_token\":\"at1x\",\"refresh_token\":\"rt1x\","
           "\"token_type\":\"bearer\",\"expires_in\":3600}");
  falhaEntropia = 1;
  mdblistauth_passo(160000); terminar();
  falhaEntropia = 0;
  assert(mdblistauth_estado() == MBA_LIGADO && !vinculo[0]);
  assert(mdblistauth_carregar_perfil(2) && vinculoValido(vinculo));
  { char *t1 = coluna(TOKEN(1), 0), *t2 = coluna(TOKEN(2), 0);
    assert(t1 && !strcmp(t1, "at9")); free(t1);
    assert(t2 && !strcmp(t2, "at1x")); free(t2); }

  // Renovacao preventiva: expira em 30s, o passo renova e rotaciona.
  mdblistauth_carregar_perfil(1);
  { char linha[600]; long ja = (long)time(NULL) + 30;
    snprintf(linha, sizeof linha, "at9\trt9\t%ld\t42\tana\n", ja);
    dados_gravar(TOKEN(1), linha); }
  mdblistauth_carregar();
  assert(mdblistauth_estado() == MBA_LIGADO && mdblistauth_usuario_id() == 42);
  snprintf(respToken, sizeof respToken,
           "{\"access_token\":\"at1n\",\"refresh_token\":\"rt1n\","
           "\"token_type\":\"bearer\",\"expires_in\":3600}");
  mdblistauth_passo(180000); terminar();
  assert(mdblistauth_estado() == MBA_LIGADO);
  assert(!strcmp(mdblistauth_token(), "at1n"));
  { char *t = coluna(TOKEN(1), 1);
    assert(t && !strcmp(t, "rt1n")); free(t); }
  assert(strstr(ultimoCorpo, "grant_type=refresh_token"));
  assert(strstr(ultimoCorpo, "refresh_token=rt9"));

  // Falha de transporte na renovacao preserva a sessao e tenta de novo depois.
  { char linha[600]; long ja = (long)time(NULL) + 10;
    snprintf(linha, sizeof linha, "at1n\trt1n\t%ld\t42\tana\n", ja);
    dados_gravar(TOKEN(1), linha); }
  mdblistauth_carregar();
  transporteMorto = 1;
  mdblistauth_passo(260000); terminar();
  assert(mdblistauth_estado() == MBA_LIGADO && !strcmp(mdblistauth_token(), "at1n"));
  transporteMorto = 0;

  // invalid_grant mata o vinculo no disco e pede um novo.
  snprintf(respToken, sizeof respToken, "{\"error\":\"invalid_grant\"}");
  stToken = 400;
  mdblistauth_passo(330000); terminar();
  assert(mdblistauth_estado() == MBA_INVALIDO);
  assert(!dados_ler(TOKEN(1)));
  assert(strstr(mdblistauth_erro(), "conecte de novo"));

  // Desconectar apaga o par local e revoga o refresh no servico.
  mdblistauth_passo(335000);
  mdblistauth_carregar_perfil(2);
  mdblistauth_desconectar();
  assert(mdblistauth_estado() == MBA_PARADO && mdblistauth_desconectado());
  { char *m = dados_ler(TOKEN(2)); assert(m && !strcmp(m, "!")); free(m); }
  for (int i = 0; i < 3000 && !revogaCorpo[0]; i++) usleep(1000);
  assert(strstr(revogaCorpo, "token=rt1x"));
  assert(strstr(revogaCorpo, "token_type_hint=refresh_token"));
  mdblistauth_comecar(); terminar();  // o "!" nao trava um vinculo novo
  snprintf(respToken, sizeof respToken, "{\"error\":\"authorization_pending\"}");
  mdblistauth_passo(340000); terminar();
  assert(mdblistauth_estado() == MBA_AGUARDANDO);

  // Logout apaga todos os perfis.
  mdblistauth_esquecer();
  assert(!dados_ler(TOKEN(1)) && !dados_ler(TOKEN(2)) && !dados_ler(FLUXO(1)));
  // A saved binding must not be loaded by a different Nuvio account.
  donoFalso = "owner-a";
  assert(dados_gravar(TOKEN(1), "fake-a\tfake-r\t4102444800\t42\tfixture\n"));
  assert(mdblistauth_carregar_perfil(1));
  donoFalso = "owner-b";
  assert(!mdblistauth_carregar());
  assert(!mdblistauth_ligado());
  assert(dados_gravar(TOKEN(1), "fake-b\tfake-s\t4102444800\t43\tfixture\n"));
  assert(mdblistauth_carregar_perfil(1));
  assert(!strcmp(mdblistauth_token(), "fake-b"));
  donoFalso = "owner-a";
  assert(mdblistauth_trocar_perfil(1));
  assert(!strcmp(mdblistauth_token(), "fake-a"));
  assert(dados_gravar("mdblist-p3.txt", "legacy-unowned"));
  assert(!mdblistauth_carregar_perfil(3));
  { char *legacy = dados_ler("mdblist-p3.txt");
    assert(legacy && !strcmp(legacy, "legacy-unowned")); free(legacy); }
  // A logged-in account with no usable identity cannot fall back to anonymous.
  donoFalso = "";
  assert(dados_gravar(TOKEN(1), "anon-a\tanon-r\t4102444800\t42\tfixture\n"));
  identidadeIndisponivel = 1;
  assert(!mdblistauth_carregar_perfil(1));
  assert(!mdblistauth_ligado());
  mdblistauth_comecar();
  assert(mdblistauth_estado() == MBA_ERRO);
  identidadeIndisponivel = 0;

  // Logout while /user is pending must not recreate the deleted binding.
  donoFalso = "owner-c";
  mdblistauth_carregar_perfil(1);
  mdblistauth_passo(1);
  snprintf(respPedir, sizeof respPedir,
           "{\"device_code\":\"dc\",\"user_code\":\"ABCD\","
           "\"verification_uri\":\"https://mdblist.com/activate\","
           "\"interval\":2,\"expires_in\":600}");
  stPedir = 200;
  mdblistauth_comecar(); terminar();
  snprintf(respToken, sizeof respToken,
           "{\"access_token\":\"late-a\",\"refresh_token\":\"late-r\","
           "\"token_type\":\"bearer\",\"expires_in\":3600}");
  snprintf(respUser, sizeof respUser, "{\"user_id\":42,\"username\":\"fixture\"}");
  stToken = 200;
  pthread_mutex_lock(&userGate);
  bloquearUser = 1; userEntrou = liberarUser = 0;
  pthread_mutex_unlock(&userGate);
  mdblistauth_passo(500000);
  pthread_mutex_lock(&userGate);
  { struct timespec limite; assert(clock_gettime(CLOCK_REALTIME, &limite) == 0);
    limite.tv_sec += 5;
    while (!userEntrou) assert(pthread_cond_timedwait(&userCond, &userGate, &limite) == 0); }
  pthread_mutex_unlock(&userGate);
  mdblistauth_esquecer();
  pthread_mutex_lock(&userGate);
  liberarUser = 1; pthread_cond_signal(&userCond);
  pthread_mutex_unlock(&userGate);
  terminar();
  assert(!dados_ler(TOKEN(1)));

  // Disconnect during /user must keep the explicit local opt-out marker.
  donoFalso = "owner-d";
  mdblistauth_carregar_perfil(1);
  mdblistauth_passo(1);
  mdblistauth_comecar(); terminar();
  pthread_mutex_lock(&userGate);
  bloquearUser = 1; userEntrou = liberarUser = 0;
  pthread_mutex_unlock(&userGate);
  mdblistauth_passo(600000);
  pthread_mutex_lock(&userGate);
  { struct timespec limite; assert(clock_gettime(CLOCK_REALTIME, &limite) == 0);
    limite.tv_sec += 5;
    while (!userEntrou) assert(pthread_cond_timedwait(&userCond, &userGate, &limite) == 0); }
  pthread_mutex_unlock(&userGate);
  mdblistauth_desconectar();
  pthread_mutex_lock(&userGate);
  liberarUser = 1; pthread_cond_signal(&userCond);
  pthread_mutex_unlock(&userGate);
  terminar();
  { char *marker = dados_ler(TOKEN(1));
    assert(marker && !strcmp(marker, "!")); free(marker); }

  // Storage failure cannot leave the UI claiming a durable connection.
  donoFalso = "owner-g";
  mdblistauth_carregar_perfil(1);
  mdblistauth_passo(1);
  mdblistauth_comecar(); terminar();
  pthread_mutex_lock(&userGate);
  bloquearUser = 0; liberarUser = 1;
  pthread_mutex_unlock(&userGate);
  falhaGravarToken = 1;
  mdblistauth_passo(640000); terminar();
  falhaGravarToken = 0;
  assert(mdblistauth_estado() == MBA_ERRO && !mdblistauth_ligado());
  assert(!dados_ler(TOKEN(1)));

  // Failed /user must not lose a successfully authorized binding on restart.
  donoFalso = "owner-f";
  mdblistauth_carregar_perfil(1);
  mdblistauth_passo(1);
  mdblistauth_comecar(); terminar();
  pthread_mutex_lock(&userGate);
  bloquearUser = 0; liberarUser = 1;
  pthread_mutex_unlock(&userGate);
  userFalha = 1;
  mdblistauth_passo(650000); terminar();
  userFalha = 0;
  { char *saved = coluna(TOKEN(1), 0);
    assert(saved && !strcmp(saved, "late-a")); free(saved); }

  // A delayed /user must not overwrite a newer same-profile binding.
  donoFalso = "owner-e";
  mdblistauth_carregar_perfil(1);
  mdblistauth_passo(1);
  mdblistauth_comecar(); terminar();
  pthread_mutex_lock(&userGate);
  bloquearUser = 1; userEntrou = liberarUser = 0;
  pthread_mutex_unlock(&userGate);
  mdblistauth_passo(700000);
  pthread_mutex_lock(&userGate);
  { struct timespec limite; assert(clock_gettime(CLOCK_REALTIME, &limite) == 0);
    limite.tv_sec += 5;
    while (!userEntrou) assert(pthread_cond_timedwait(&userCond, &userGate, &limite) == 0); }
  pthread_mutex_unlock(&userGate);
  assert(dados_gravar(TOKEN(1), "new-a\tnew-r\t4102444800\t45\tnew\n"));
  assert(mdblistauth_carregar_perfil(1));
  pthread_mutex_lock(&userGate);
  liberarUser = 1; pthread_cond_signal(&userCond);
  pthread_mutex_unlock(&userGate);
  terminar();
  { char *saved = coluna(TOKEN(1), 0);
    assert(saved && !strcmp(saved, "new-a")); free(saved); }
  assert(!strcmp(mdblistauth_token(), "new-a"));
  // A later binding can reuse token strings; its distinct binding marker must
  // prevent the old /user response from overwriting its metadata.
  donoFalso = "owner-reused-token";
  mdblistauth_carregar_perfil(1);
  mdblistauth_passo(1);
  mdblistauth_comecar(); terminar();
  stToken = 200;
  snprintf(respToken, sizeof respToken, "%s", "{\"access_token\":\"same-a\",\"refresh_token\":\"same-r\",\"token_type\":\"bearer\",\"expires_in\":3600}");
  pthread_mutex_lock(&userGate); bloquearUser = 1; userEntrou = liberarUser = 0; pthread_mutex_unlock(&userGate);
  mdblistauth_passo(720000);
  pthread_mutex_lock(&userGate);
  { struct timespec limite; assert(clock_gettime(CLOCK_REALTIME, &limite) == 0); limite.tv_sec += 5;
    while (!userEntrou) assert(pthread_cond_timedwait(&userCond, &userGate, &limite) == 0); }
  pthread_mutex_unlock(&userGate);
  assert(dados_gravar(TOKEN(1), "same-a\tsame-r\t4102444800\t45\tnew\tbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\n"));
  assert(mdblistauth_carregar_perfil(1));
  pthread_mutex_lock(&userGate); liberarUser = 1; pthread_cond_signal(&userCond); pthread_mutex_unlock(&userGate);
  terminar();
  assert(colunaIgual(TOKEN(1), 3, "45") && colunaIgual(TOKEN(1), 4, "new"));
  pthread_mutex_lock(&userGate); bloquearUser = 0; pthread_mutex_unlock(&userGate);

  // A late device grant cannot replace a newer binding of the same profile.
  donoFalso = "owner-j";
  mdblistauth_carregar_perfil(1);
  mdblistauth_passo(1);
  mdblistauth_comecar(); terminar();
  stToken = 200;
  snprintf(respToken, sizeof respToken, "%s", "{\"access_token\":\"late-a\",\"refresh_token\":\"late-r\",\"token_type\":\"bearer\",\"expires_in\":3600}");
  pthread_mutex_lock(&tokenGate);
  bloquearToken = 1; tokenEntrou = liberarToken = 0;
  pthread_mutex_unlock(&tokenGate);
  mdblistauth_passo(750000);
  pthread_mutex_lock(&tokenGate);
  { struct timespec limite; assert(clock_gettime(CLOCK_REALTIME, &limite) == 0);
    limite.tv_sec += 5;
    while (!tokenEntrou) assert(pthread_cond_timedwait(&tokenCond, &tokenGate, &limite) == 0); }
  pthread_mutex_unlock(&tokenGate);
  assert(dados_gravar(TOKEN(1), "new-a\tnew-r\t4102444800\t45\tnew\n"));
  assert(mdblistauth_carregar_perfil(1));
  pthread_mutex_lock(&tokenGate);
  liberarToken = 1; pthread_cond_signal(&tokenCond);
  pthread_mutex_unlock(&tokenGate);
  terminar();
  assert(colunaIgual(TOKEN(1), 0, "new-a"));
  assert(!arquivoInicioExiste && !arquivoInicioValido && !arquivoInicioFio[0]);
  pthread_mutex_lock(&tokenGate); bloquearToken = 0; pthread_mutex_unlock(&tokenGate);

  // An old refresh response, malformed or valid, cannot replace a newer pair.
  for (int modo = 0; modo < 2; modo++) {
    char linha[256];
    donoFalso = modo ? "owner-i" : "owner-h";
    snprintf(linha, sizeof linha, "old-a\told-r\t%ld\t1\told\n", (long)time(NULL) + 10);
    assert(dados_gravar(TOKEN(1), linha));
    assert(mdblistauth_carregar_perfil(1));
    stToken = 200;
    snprintf(respToken, sizeof respToken, "%s", modo ?
      "{\"access_token\":\"rotated-a\",\"refresh_token\":\"rotated-r\",\"token_type\":\"bearer\",\"expires_in\":3600}" : "{}");
    pthread_mutex_lock(&tokenGate);
    bloquearToken = 1; tokenEntrou = liberarToken = 0;
    pthread_mutex_unlock(&tokenGate);
    mdblistauth_passo(800000 + (unsigned)modo * 100000);
    pthread_mutex_lock(&tokenGate);
    { struct timespec limite; assert(clock_gettime(CLOCK_REALTIME, &limite) == 0);
      limite.tv_sec += 5;
      while (!tokenEntrou) assert(pthread_cond_timedwait(&tokenCond, &tokenGate, &limite) == 0); }
    pthread_mutex_unlock(&tokenGate);
    assert(dados_gravar(TOKEN(1), "new-a\tnew-r\t4102444800\t45\tnew\n"));
    assert(mdblistauth_carregar_perfil(1));
    pthread_mutex_lock(&tokenGate);
    liberarToken = 1; pthread_cond_signal(&tokenCond);
    pthread_mutex_unlock(&tokenGate);
    terminar();
    assert(colunaIgual(TOKEN(1), 0, "new-a"));
    assert(!strcmp(mdblistauth_token(), "new-a"));
    pthread_mutex_lock(&tokenGate); bloquearToken = 0; pthread_mutex_unlock(&tokenGate);
  }
  // Late refresh with a reused refresh token must not replace a new binding.
  donoFalso = "owner-refresh-reused";
  { char linha[256];
    snprintf(linha, sizeof linha, "same-a\tsame-r\t%ld\t1\told\taaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\n", (long)time(NULL) + 10);
    assert(dados_gravar(TOKEN(1), linha)); }
  assert(mdblistauth_carregar_perfil(1));
  stToken = 200;
  snprintf(respToken, sizeof respToken, "%s", "{\"access_token\":\"rot-a\",\"refresh_token\":\"rot-r\",\"token_type\":\"bearer\",\"expires_in\":3600}");
  pthread_mutex_lock(&tokenGate); bloquearToken = 1; tokenEntrou = liberarToken = 0; pthread_mutex_unlock(&tokenGate);
  mdblistauth_passo(1050000);
  pthread_mutex_lock(&tokenGate);
  { struct timespec limite; assert(clock_gettime(CLOCK_REALTIME, &limite) == 0); limite.tv_sec += 5;
    while (!tokenEntrou) assert(pthread_cond_timedwait(&tokenCond, &tokenGate, &limite) == 0); }
  pthread_mutex_unlock(&tokenGate);
  assert(dados_gravar(TOKEN(1), "same-a\tsame-r\t4102444800\t45\tnew\tbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\n"));
  assert(mdblistauth_carregar_perfil(1));
  pthread_mutex_lock(&tokenGate); liberarToken = 1; pthread_cond_signal(&tokenCond); pthread_mutex_unlock(&tokenGate);
  terminar();
  assert(colunaIgual(TOKEN(1), 0, "same-a") && colunaIgual(TOKEN(1), 5, "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb"));
  pthread_mutex_lock(&tokenGate); bloquearToken = 0; pthread_mutex_unlock(&tokenGate);

  // A rotated refresh pair must report a failed durable write.
  donoFalso = "owner-k";
  { char linha[256];
    snprintf(linha, sizeof linha, "old-a\told-r\t%ld\t1\told\n", (long)time(NULL) + 10);
    assert(dados_gravar(TOKEN(1), linha)); }
  assert(mdblistauth_carregar_perfil(1));
  stToken = 200;
  snprintf(respToken, sizeof respToken, "%s", "{\"access_token\":\"rotated-a\",\"refresh_token\":\"rotated-r\",\"token_type\":\"bearer\",\"expires_in\":3600}");
  falhaGravarToken = 1;
  mdblistauth_passo(1200000); terminar();
  falhaGravarToken = 0;
  assert(gravacoesRecusadas >= 2);
  assert(mdblistauth_estado() == MBA_ERRO);
  assert(colunaIgual(TOKEN(1), 1, "old-r"));
  // Real scope guard: owner filename, busy auth lock, changed owner and stale
  // generation must all behave without holding session while waiting for auth.
  { MbaEscopo sc; char nome[208], esperado[208];
    assert(mdblistauth_escopo(&sc));
    donoNome(esperado, sizeof esperado, sc.perfil, donoFalso, "-retrato");
    assert(mdblistauth_escopo_travar(&sc, nome, sizeof nome));
    assert(!strcmp(nome, esperado));
    assert(pthread_mutex_trylock(&sessaoTesteTrava) != 0);
    mdblistauth_escopo_destravar();
    assert(pthread_mutex_trylock(&sessaoTesteTrava) == 0);
    pthread_mutex_unlock(&sessaoTesteTrava);
    { pthread_t outro; void *ret; struct timespec limite;
      pthread_mutex_lock(&observadorTrava); observarSoltura = 1; soltouSessao = 0; pthread_mutex_unlock(&observadorTrava);
      pthread_mutex_lock(&trava);
      assert(pthread_create(&outro, NULL, testarGuardOcupado, &sc) == 0);
      assert(clock_gettime(CLOCK_REALTIME, &limite) == 0); limite.tv_sec += 5;
      pthread_mutex_lock(&observadorTrava);
      while (!soltouSessao) assert(pthread_cond_timedwait(&observadorCond, &observadorTrava, &limite) == 0);
      observarSoltura = 0;
      pthread_mutex_unlock(&observadorTrava);
      assert(pthread_mutex_trylock(&sessaoTesteTrava) == 0);
      pthread_mutex_unlock(&sessaoTesteTrava);
      pthread_mutex_unlock(&trava);
      assert(pthread_join(outro, &ret) == 0 && (uintptr_t)ret == 1);
    }
    atomic_fetch_add(&sessaoTesteGeracao, 1);
    assert(!mdblistauth_escopo_travar(&sc, nome, sizeof nome));
    assert(mdblistauth_escopo(&sc));
    donoFalso = "different-owner";
    assert(!mdblistauth_escopo_travar(&sc, nome, sizeof nome));
    donoFalso = "owner-k";
    assert(mdblistauth_carregar_perfil(1));
    assert(!mdblistauth_escopo_travar(&sc, nome, sizeof nome));
  }
  // Exact filename capacity and one byte short must not truncate or overflow.
  { char owner[80], full[208], output[208]; size_t len;
    memset(owner, 'x', sizeof owner - 1); owner[sizeof owner - 1] = 0;
    assert(donoNome(full, sizeof full, 16, owner, "-retrato"));
    len = strlen(full);
    assert(donoNome(output, (unsigned)len + 1, 16, owner, "-retrato") && !strcmp(full, output));
    assert(!donoNome(output, (unsigned)len, 16, owner, "-retrato") && !output[0]);
    assert(!donoNome(output, 1, 16, owner, "-retrato") && !output[0]);
  }
  // No entropy: credential loads, but no durable cache binding is claimed.
  donoFalso = "owner-entropy-failure";
  assert(dados_gravar(TOKEN(1), "old-a\told-r\t4102444800\t42\tlegacy\n"));
  falhaEntropia = 1;
  assert(mdblistauth_carregar_perfil(1) && !vinculo[0]);
  falhaEntropia = 0;
  assert(mdblistauth_carregar_perfil(1) && vinculoValido(vinculo));
  assert(colunaIgual(TOKEN(1), 5, vinculo));
  // Legacy credential migration is fail-closed for cache and preserves the
  // binding through later rotation, including late-profile writes.
  donoFalso = "owner-legacy-marker";
  assert(dados_gravar(TOKEN(1), "old-a\told-r\t4102444800\t42\tlegacy\n"));
  falhaGravarToken = 1;
  assert(mdblistauth_carregar_perfil(1));
  assert(!vinculo[0] && !strcmp(mdblistauth_token(), "old-a"));
  falhaGravarToken = 0;
  assert(mdblistauth_carregar_perfil(1));
  { char id[33];
    assert(vinculoValido(vinculo)); snprintf(id, sizeof id, "%s", vinculo);
    assert(colunaIgual(TOKEN(1), 5, id));
    gravarLinhaPreservando(1, "rot-a", "rot-r", 4102444800L, donoFalso);
    assert(colunaIgual(TOKEN(1), 4, "legacy"));
    assert(colunaIgual(TOKEN(1), 5, id));
    assert(mdblistauth_carregar_perfil(1) && !strcmp(vinculo, id));
  }
  printf("PASS mdblistauth: fluxo de dispositivo, tokens, renovacao, revogacao e isolamento\n");
  return 0;
}
