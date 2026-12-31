#include "mdblistauth.h"
#include "perfisessao.h"
#include "idioma.h"
#include "nuvem.h"
#include "dados.h"
#include "rede.h"
#include "js.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <stdatomic.h>
#include <time.h>
#include <math.h>
#include <strings.h>

// O VINCULO E POR CONTA E PERFIL: arquivos v2 por dono, na pasta
// da instalacao, como o Trakt. O app web guarda a mesma coisa por perfil
// (mdbListAccounts[profileId] = { generation, tokens, user }); a geracao daqui
// e a troca de arquivo do perfil. Nao ha credencial na conta Nuvio: o web nao
// envia, e revogar e sempre pedido ao MDBList.
//
// Fluxo (mdbListAccount.js): POST form /oauth/device-authorization/ com
// client_id e scope=write devolve device_code, user_code, verification_uri
// (so https://mdblist.com), interval (1..3600) e expires_in. O poll pergunta
// /oauth/token/ com grant_type device_code; authorization_pending espera,
// slow_down soma 5s ao intervalo, expired_token e access_denied encerram.
// O token exige access_token, refresh_token, token_type bearer, expires_in
// positivo e, quando o MDBList manda scope, o "write" dentro dele. Depois de
// vincular, GET /user completa id e nome. A renovacao (refresh_token grant)
// acontece quando falta menos de um minuto — o mesmo gatilho do web — e um
// invalid_grant mata o vinculo no disco.
#define MBA_PERFIS 16
#define MBA_BASE "https://api.mdblist.com/"
// Referencia: o poll volta ao servico no `interval` do dispositivo (o padrao
// do MDBList e 5); sem resposta valida, 5s tambem.
#define MBA_POLL_PADRAO 5000u
#define MBA_POLL_MAX 3600000u
// Renova quando falta menos de um minuto (authorization(): expiresAt <= agora + 60000).
#define MBA_RENOVA_ANTES 60

static MbaEstado estado = MBA_PARADO;
static char deviceCode[128];
static char userCode[32];
static char url[160];
static char erro[200];
static char token[300], refresh[300];
static char vinculo[33]; // non-secret ID for one durable device grant
static long expiraAbs;          // relogio de parede: sobrevive a reinicio
static long usuarioId;
static char usuarioNome[80];
static int renovacaoPend, desconectado;
static unsigned pollMs = MBA_POLL_PADRAO;
static unsigned proximoPoll, comecouMs;
static unsigned esperaMs, retomarEm, recuoMs = MBA_POLL_PADRAO;
static int esperaArmada;

static pthread_t fio;
static int fioVivo;
static _Atomic int fioPronto;

// DE QUEM E O ESTADO: mesma travessia do traktauth.c — um fio que saiu antes
// da troca de perfil compara geracao/perfil/conta sob a trava e, se mudou,
// grava no arquivo DELE (o refresh rotaciona; descartar mata o vinculo) sem
// tocar no estado vivo.
static int perfil = 1;
static unsigned geracao;
static pthread_mutex_t trava = PTHREAD_MUTEX_INITIALIZER;
// Full app links idirmaos; isolated auth fixtures may omit it.
extern void idirmaos_limpar(const char *) NV_PERFIL_OPCIONAL;
static void limparIrmaosMDB(void) { if (idirmaos_limpar) idirmaos_limpar("mdblist"); }
static unsigned gerFio;
static unsigned cancelamento, cancelamentoFio;
static int perfilFio;
static char refreshFio[300], deviceCodeFio[128], vinculoFio[33];
static char arquivoInicioFio[900];
static int arquivoInicioExiste, arquivoInicioValido;

extern int sessao_identidade_local_copiar(char *, size_t, char *, size_t) NV_PERFIL_OPCIONAL;
extern const char *sessao_usuario(void) NV_PERFIL_OPCIONAL;
extern int sessao_logada(void) NV_PERFIL_OPCIONAL;
#define MBA_DONO_INVALIDO '\1'
static char usuarioFio[80], usuarioEstado[80];
static void limparArquivoInicioFio(void) {
  memset(arquivoInicioFio, 0, sizeof arquivoInicioFio);
  arquivoInicioExiste = arquivoInicioValido = 0;
}
static void usuarioCopiar(char dst[80]) {
  char jwt[3000];
  dst[0] = 0;
  if (sessao_identidade_local_copiar) {
    int ok = sessao_identidade_local_copiar(dst, 80, jwt, sizeof jwt);
    memset(jwt, 0, sizeof jwt);
    // A logged-in session without a safe owner ID must not use anonymous files.
    if (!ok && sessao_logada && sessao_logada()) {
      dst[0] = MBA_DONO_INVALIDO; dst[1] = 0;
    }
  } else if (sessao_usuario) {
    const char *u = sessao_usuario();
    if (u && strlen(u) >= 80) { dst[0] = MBA_DONO_INVALIDO; dst[1] = 0; }
    else snprintf(dst, 80, "%s", u ? u : "");
  }
}
static int mesmaConta(const char *usuario) {
  char atual[80];
  usuarioCopiar(atual);
  return usuario[0] != MBA_DONO_INVALIDO && atual[0] != MBA_DONO_INVALIDO && !strcmp(usuario, atual);
}

// A trava de 429: a resposta manda Retry-After em segundos; sem header,
// dobra o recuo ate 60s. Um pedido volta so depois desse repouso.
static void esperar429(int segundos) {
  unsigned ms = segundos > 0 ? (unsigned)(segundos > 2147483 ? 2147483 : segundos) * 1000u : 0;
  if (recuoMs < pollMs) recuoMs = pollMs;
  if (recuoMs < 60000u) recuoMs *= 2;
  if (recuoMs > 60000u) recuoMs = 60000u;
  esperaMs = ms > recuoMs ? ms : recuoMs;
}

// application/x-www-form-urlencoded com escaping minimo: o grant_type tem
// dois-pontos, e tokens podem trazer o que for. Reservados ficam, o resto
// vira %XX — o que o URLSearchParams do web tambem faz.
static size_t copiarFormado(char *out, size_t n, const char *v) {
  static const char *seguro = "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
                              "abcdefghijklmnopqrstuvwxyz0123456789-._~";
  size_t usados = 0;
  for (; *v && usados + 4 < n; v++) {
    if (strchr(seguro, *v)) out[usados++] = *v;
    else { snprintf(out + usados, n - usados, "%%%02X", (unsigned char)*v); usados += 3; }
  }
  out[usados] = 0;
  return usados;
}
static void corpoForm(char *out, size_t n, const char *pares[][2], int nPares) {
  size_t usados = 0;
  int i;
  out[0] = 0;
  for (i = 0; i < nPares && usados + 8 < n; i++) {
    usados += snprintf(out + usados, n - usados, "%s%s=", i ? "&" : "", pares[i][0]);
    usados += copiarFormado(out + usados, n - usados, pares[i][1]);
  }
}

static char *postar(const char *caminho, const char *corpo, int *status, int *retry) {
  char completo[300];
  const char *cab[2] = { "Content-Type: application/x-www-form-urlencoded", NULL };
  snprintf(completo, sizeof completo, "%s%s", MBA_BASE, caminho);
  return rede_postar_st_retry(completo, 20, cab, corpo, status, retry);
}

// ---------------------------------------------------------------- disco

// v2 files bind the profile to the Nuvio owner. Legacy unowned files are
// deliberately left untouched and never auto-imported: their owner is unknown.
typedef struct { char s[208]; } MbaNome;
static int donoNome(char *dst, unsigned tam, int p, const char *dono, const char *meio) {
  static const char hex[] = "0123456789abcdef";
  char nome[208]; size_t i, pos = 0; int n;
  if (!dst || !tam) return 0;
  dst[0] = 0;
  memcpy(nome, "mdblist-v2-", 11); pos = 11;
  if (!dono || !*dono) { memcpy(nome + pos, "anon", 4); pos += 4; }
  else {
    nome[pos++] = 'u';
    for (i = 0; i < 79 && dono[i]; i++) {
      unsigned char c = (unsigned char)dono[i];
      nome[pos++] = hex[c >> 4]; nome[pos++] = hex[c & 15];
    }
  }
  n = snprintf(nome + pos, sizeof nome - pos, "%s-p%d.txt", meio ? meio : "", p);
  if (n < 0 || (size_t)n >= sizeof nome - pos || pos + (size_t)n + 1 > tam) return 0;
  memcpy(dst, nome, pos + (size_t)n + 1);
  return 1;
}
static MbaNome arqDono(int p, const char *dono, int fluxo) {
  MbaNome n;
  donoNome(n.s, sizeof n.s, p, dono, fluxo ? "-fluxo" : "");
  return n;
}
static MbaNome arqTokenDono(int p, const char *dono) { return arqDono(p, dono, 0); }
static MbaNome arqFluxoDono(int p, const char *dono) { return arqDono(p, dono, 1); }
static MbaNome arqToken(int p) { return arqTokenDono(p, usuarioEstado); }
static MbaNome arqFluxo(int p) { return arqFluxoDono(p, usuarioEstado); }

static void gravarFluxo(void) {
  char buf[600];
  snprintf(buf, sizeof buf, "%s\t%s\t%s\t%ld\n", deviceCode, userCode, url, expiraAbs);
  dados_gravar(arqFluxo(perfil).s, buf);
}

static void esquecerFluxo(void) {
  deviceCode[0] = userCode[0] = 0;
  expiraAbs = 0;
  dados_apagar(arqFluxo(perfil).s);
}

// A binding ID is not a credential. Unavailable entropy disables caching;
// never derive it from access or refresh tokens.
static int vinculoValido(const char *v) {
  size_t i;
  if (!v || strlen(v) != 32) return 0;
  for (i = 0; i < 32; i++) if (!((v[i] >= '0' && v[i] <= '9') || (v[i] >= 'a' && v[i] <= 'f'))) return 0;
  return 1;
}
static int novoVinculo(char out[33]) {
  static const char hex[] = "0123456789abcdef";
  unsigned char b[16]; FILE *f = fopen("/dev/urandom", "rb"); size_t i, n;
  out[0] = 0;
  if (!f) return 0;
  n = fread(b, 1, sizeof b, f);
  if (fclose(f) != 0 || n != sizeof b) { memset(b, 0, sizeof b); return 0; }
  for (i = 0; i < sizeof b; i++) { out[2*i] = hex[b[i] >> 4]; out[2*i+1] = hex[b[i] & 15]; }
  out[32] = 0; memset(b, 0, sizeof b); return 1;
}
static void vinculoDoArquivo(int p, const char *dono, char out[33]) {
  char *b = dados_ler(arqTokenDono(p, dono).s), *v = b; int i;
  out[0] = 0;
  for (i = 0; v && i < 5; i++) { v = strchr(v, '\t'); if (v) v++; }
  if (v) { char *fim = strpbrk(v, "\r\n"); if (fim) *fim = 0; if (vinculoValido(v)) snprintf(out, 33, "%s", v); }
  free(b);
}

// Colunas: access, refresh, expira (absoluto), usuario id, usuario nome.
// O nome vem do servico: tabs e quebras viram espaco para nao quebrar a linha.
static int gravarLinha(int p, const char *tk, const char *rf, long expira,
                        long uid, const char *nome, const char *dono, const char *id) {
  char limpo[80], buf[900];
  int i = 0;
  for (; nome && nome[i] && i < (int)sizeof limpo - 1; i++)
    limpo[i] = (nome[i] == '\t' || nome[i] == '\n' || nome[i] == '\r') ? ' ' : nome[i];
  limpo[i] = 0;
  snprintf(buf, sizeof buf, "%s\t%s\t%ld\t%ld\t%s\t%s\n", tk, rf, expira, uid, limpo, vinculoValido(id) ? id : "");
  return dados_gravar(arqTokenDono(p, dono).s, buf);
}

// Called while holding trava: a late response may update only the pair
// that is still stored for its original owner and profile.
static int parGuardado(int p, const char *dono, const char *tk, const char *rf, const char *id, int atual) {
  char *b = dados_ler(arqTokenDono(p, dono).s), *tab, *fim;
  int igual = 0;
  if (b && (tab = strchr(b, '\t')) && (fim = strchr(tab + 1, '\t'))) {
    *tab++ = 0; *fim = 0;
    igual = (!tk || !strcmp(b, tk)) && !strcmp(tab, rf);
  }
  free(b);
  if (igual) {
    char guardado[33]; vinculoDoArquivo(p, dono, guardado);
    igual = vinculoValido(id) ? !strcmp(id, guardado) : (atual && !guardado[0]);
  }
  return igual;
}

// Reescreve o par rotacionado de um perfil que nao esta em tela, guardando o
// usuario que o arquivo DELE ja tinha (a renovacao nao consulta /user).
static void gravarLinhaPreservando(int p, const char *tk, const char *rf, long expira, const char *dono) {
  char *antigo = dados_ler(arqTokenDono(p, dono).s);
  long uid = 0;
  char nome[80] = "", id[33];
  vinculoDoArquivo(p, dono, id);
  if (antigo) {
    char *c[6] = { antigo, NULL, NULL, NULL, NULL, NULL };
    int i;
    for (i = 1; i < 6 && c[i - 1]; i++) { c[i] = strchr(c[i - 1], '\t'); if (c[i]) *c[i]++ = 0; }
    if (c[4]) {
      char *fim = c[4] + strlen(c[4]);
      while (fim > c[4] && (fim[-1] == '\n' || fim[-1] == '\r')) *--fim = 0;
      snprintf(nome, sizeof nome, "%s", c[4]);
    }
    uid = c[3] ? atol(c[3]) : 0;
    free(antigo);
  }
  gravarLinha(p, tk, rf, expira, uid, nome, dono, id);
}

static void zerarEstado(void) {
  token[0] = refresh[0] = url[0] = erro[0] = 0;
  vinculo[0] = 0;
  deviceCode[0] = userCode[0] = 0;
  expiraAbs = 0;
  usuarioId = 0;
  usuarioNome[0] = 0;
  renovacaoPend = desconectado = 0;
  comecouMs = 0;
  pollMs = recuoMs = MBA_POLL_PADRAO;
  esperaMs = retomarEm = proximoPoll = 0;
  esperaArmada = 0;
  estado = MBA_PARADO;
}

static int carregarTravado(void) {
  char *b;
  char *col[6] = { NULL, NULL, NULL, NULL, NULL, NULL };
  usuarioCopiar(usuarioEstado);
  if (usuarioEstado[0] == MBA_DONO_INVALIDO) return 0;
  b = dados_ler(arqToken(perfil).s);
  if (!b) goto fluxo;
  if (!strcmp(b, "!")) { desconectado = 1; free(b); return 0; }
  { char *fim = b + strlen(b);
    while (fim > b && (fim[-1] == '\n' || fim[-1] == '\r')) *--fim = 0; }
  { int i; col[0] = b;
    for (i = 1; i < 6 && col[i - 1]; i++) { col[i] = strchr(col[i - 1], '\t'); if (col[i]) *col[i]++ = 0; } }
  if (b[0]) {
    snprintf(token, sizeof token, "%s", b);
    if (col[1]) snprintf(refresh, sizeof refresh, "%s", col[1]);
    expiraAbs = col[2] ? atol(col[2]) : 0;
    usuarioId = col[3] ? atol(col[3]) : 0;
    if (col[4]) snprintf(usuarioNome, sizeof usuarioNome, "%s", col[4]);
    if (vinculoValido(col[5])) snprintf(vinculo, sizeof vinculo, "%s", col[5]);
    else {
      char novo[33];
      if (novoVinculo(novo) && gravarLinha(perfil, token, refresh, expiraAbs, usuarioId, usuarioNome, usuarioEstado, novo))
        snprintf(vinculo, sizeof vinculo, "%s", novo);
    }
    if (refresh[0] && expiraAbs > 0 && (long)time(NULL) >= expiraAbs - MBA_RENOVA_ANTES) {
      renovacaoPend = 1;
      printf("[mdblist] token vencido no arquivo — renovando\n");
    }
    estado = MBA_LIGADO;
  }
  free(b);
  if (token[0]) return 1;

fluxo:
  { char *f = dados_ler(arqFluxo(perfil).s);
    if (f) {
      char *c[4] = { f, NULL, NULL, NULL };
      int i;
      for (i = 1; i < 4 && c[i - 1]; i++) {
        c[i] = strchr(c[i - 1], '\t');
        if (c[i]) *c[i]++ = 0;
      }
      { char *fim = f + strlen(f);
        while (fim > f && (fim[-1] == '\n' || fim[-1] == '\r')) *--fim = 0; }
      if (c[3]) {
        long agora = (long)time(NULL);
        long ate = atol(c[3]);
        if (ate > agora + 5) {
          snprintf(deviceCode, sizeof deviceCode, "%s", c[0]);
          snprintf(userCode, sizeof userCode, "%s", c[1]);
          snprintf(url, sizeof url, "%s", c[2]);
          expiraAbs = ate;
          estado = MBA_AGUARDANDO;
          printf("[mdblist] retomando o pedido pendente (%lds restantes)\n", ate - agora);
        } else {
          dados_apagar(arqFluxo(perfil).s);
        }
      }
      free(f);
    } }
  return 0;
}

int mdblistauth_carregar(void) {
  int r;
  pthread_mutex_lock(&trava);
  geracao++;
  limparIrmaosMDB();
  zerarEstado();
  r = carregarTravado();
  pthread_mutex_unlock(&trava);
  return r;
}

int mdblistauth_carregar_perfil(int p) {
  int r;
  pthread_mutex_lock(&trava);
  perfil = p > 0 ? p : 1;
  geracao++;
  limparIrmaosMDB();
  zerarEstado();
  r = carregarTravado();
  pthread_mutex_unlock(&trava);
  return r;
}

int mdblistauth_trocar_perfil(int p) {
  int antes, mudou, carregou;
  char atual[80];
  if (p <= 0) p = 1;
  usuarioCopiar(atual);
  pthread_mutex_lock(&trava);
  mudou = p != perfil || strcmp(atual, usuarioEstado);
  antes = token[0] != 0;
  pthread_mutex_unlock(&trava);
  if (!mudou) return 0;
  carregou = mdblistauth_carregar_perfil(p);
  printf("[mdblist] perfil %d: %s\n", p,
         carregou ? "vinculo deste perfil carregado" : "sem vinculo neste perfil");
  fflush(stdout);
  return antes || carregou;
}

int mdblistauth_perfil(void) { return perfil; }

void mdblistauth_arquivo(char *dst, unsigned tam, int perfil, const char *meio) {
  pthread_mutex_lock(&trava);
  donoNome(dst, tam, perfil, usuarioEstado, meio);
  pthread_mutex_unlock(&trava);
}

int mdblistauth_desconectado(void) { return desconectado; }

// Revogacao melhor-esforco em fio proprio: a resposta nao muda o estado
// local — apagar daqui ja vale (o web apaga antes do revoke tambem).
typedef struct { char rf[300]; } MbaRevoga;
static void *fioRevogar(void *rp) {
  MbaRevoga *a = (MbaRevoga *)rp;
  char corpo[700];
  const char *pares[3][2];
  int st = 0, retry = 0;
  pares[0][0] = "client_id"; pares[0][1] = nuvem_mdblist_cliente();
  pares[1][0] = "token";     pares[1][1] = a->rf;
  pares[2][0] = "token_type_hint"; pares[2][1] = "refresh_token";
  corpoForm(corpo, sizeof corpo, pares, 3);
  free(postar("/oauth/revoke_token/", corpo, &st, &retry));
  free(a);
  return NULL;
}

void mdblistauth_desconectar(void) {
  char rf[300];
  pthread_mutex_lock(&trava);
  geracao++; cancelamento++;
  limparIrmaosMDB();
  snprintf(rf, sizeof rf, "%s", refresh);
  zerarEstado();
  desconectado = 1;
  dados_gravar(arqToken(perfil).s, "!"); // marca o desligamento local; comear sobrescreve
  dados_apagar(arqFluxo(perfil).s);
  pthread_mutex_unlock(&trava);
  if (rf[0]) {
    MbaRevoga *a = malloc(sizeof *a);
    pthread_t t;
    if (a) {
      snprintf(a->rf, sizeof a->rf, "%s", rf);
      if (pthread_create(&t, NULL, fioRevogar, a) == 0) pthread_detach(t);
      else free(a);
    }
  }
}

void mdblistauth_esquecer(void) {
  int p;
  pthread_mutex_lock(&trava);
  geracao++; cancelamento++;
  limparIrmaosMDB();
  zerarEstado();
  for (p = 0; p <= MBA_PERFIS; p++) {
    dados_apagar(arqToken(p).s);
    dados_apagar(arqFluxo(p).s);
  }
  perfil = 1;
  pthread_mutex_unlock(&trava);
}

static int fioAtual(void) { return gerFio == geracao; }
static int fioDesconectado(void) {
  char *b = dados_ler(arqTokenDono(perfilFio, usuarioFio).s);
  int saiu = !fioAtual() && b && !strcmp(b, "!");
  free(b);
  return saiu;
}

// ---------------------------------------------------------------- fluxo

// Apenas https://mdblist.com (e caminho/porta) vale como verification_uri:
// "https://mdblist.com.evil" ou "@userinfo" caem fora, como no web.
static int urlVerificada(const char *u) {
  return u && !strncmp(u, "https://mdblist.com", 19) &&
         (u[19] == 0 || u[19] == '/' || u[19] == ':' || u[19] == '?');
}

// Token do MDBList: access_token, refresh_token (ou o anterior, na renovacao),
// token_type bearer (maiuculas/minusculas tanto faz), expires_in positivo e,
// quando vier scope, o "write" dentro dele. Escopo menor e recusa propria.
static int tokensValidar(const char *r, const char *refreshAnterior,
                         char *tk, size_t nTk, char *rf, size_t nRf,
                         long *expiraAbsOut, char *erroOut, size_t nErro) {
  const char *fim = r + strlen(r);
  char tipo[32], escopo[64];
  double expira;
  if (!js_texto(r, fim, "access_token", tk, (int)nTk) || !tk[0]) goto invalido;
  if (!js_texto(r, fim, "token_type", tipo, sizeof tipo) ||
      strcasecmp(tipo, "bearer") != 0)
    goto invalido;
  expira = js_num(r, fim, "expires_in", -1.0);
  if (!(expira > 0.0) || expira != expira || (long)expira > 2000000000L)
    goto invalido;
  if (!js_texto(r, fim, "refresh_token", rf, (int)nRf) || !rf[0]) {
    if (!refreshAnterior || !refreshAnterior[0]) goto invalido;
    snprintf(rf, nRf, "%s", refreshAnterior);
  }
  if (js_texto(r, fim, "scope", escopo, sizeof escopo)) {
    // "write" entre espacos: "read write", nunca "writefoo".
    const char *p = strstr(escopo, "write");
    int ok = p &&
             (p == escopo || p[-1] == ' ' || p[-1] == '\t') &&
             (p[5] == 0 || p[5] == ' ' || p[5] == '\t');
    if (!ok) {
      snprintf(erroOut, nErro, "%s",
               i18n("a autorização do MDBList não permite gravar"));
      return 0;
    }
  }
  *expiraAbsOut = (long)time(NULL) + (long)expira;
  return 1;
invalido:
  snprintf(erroOut, nErro, "%s", i18n("o MDBList respondeu uma credencial inválida"));
  return 0;
}

// Depois de vincular, GET /user completa id e nome (o web faz o mesmo e
// recusa user_id nao positivo). Falha aqui nao desliga o vinculo: os tokens
// ja estao guardados; o nome fica vazio, como user:null no web. O arquivo so
// e reescrito com o MESMO par de tokens da resposta (tk/rf/expira vem do fio,
// nunca dos estaticos vivos) e so quando este perfil segue em tela.
static void buscarUsuario(int p, const char *tk, const char *rf, long expira, const char *id) {
  char completo[300], bearer[400];
  const char *cab[3];
  char *r;
  const char *fim;
  double uid;
  char nome[80];
  snprintf(completo, sizeof completo, "%suser", MBA_BASE);
  snprintf(bearer, sizeof bearer, "Authorization: Bearer %s", tk);
  cab[0] = bearer;
  cab[1] = "Accept: application/json";
  cab[2] = NULL;
  r = rede_baixar_com(completo, 20, cab);
  if (!r) {
    printf("[mdblist] /user indisponivel agora; o vinculo continua\n");
    fflush(stdout);
    return;
  }
  fim = r + strlen(r);
  uid = js_num(r, fim, "user_id", -1.0);
  if (uid <= 0 || uid != (double)(long)uid || (long)uid > 9007199254740991.0) {
    printf("[mdblist] /user sem user_id valido; o vinculo continua\n");
    fflush(stdout);
    free(r);
    return;
  }
  if (!js_texto(r, fim, "username", nome, sizeof nome))
    js_texto(r, fim, "name", nome, sizeof nome);
  pthread_mutex_lock(&trava);
  if (cancelamentoFio == cancelamento && mesmaConta(usuarioFio) &&
      parGuardado(p, usuarioFio, tk, rf, id, p == perfil && fioAtual())) {
    if (p == perfil && fioAtual() && !strcmp(token, tk)) {
      if (usuarioId != (long)uid) limparIrmaosMDB();
      usuarioId = (long)uid;
      snprintf(usuarioNome, sizeof usuarioNome, "%s", nome[0] ? nome : "");
    }
    gravarLinha(p, tk, rf, expira, (long)uid, nome, usuarioFio, id);
  }
  pthread_mutex_unlock(&trava);
  free(r);
}

static void *fioPedir(void *u) {
  char corpo[600], dc[128] = "", uc[32] = "", vu[160] = "";
  char *r;
  int st = 0, retry = 0;
  unsigned novoPoll = 0;
  long novoLimite = 600000L;
  const char *pares[2][2];
  (void)u;

  if (!nuvem_mdblist_cliente()[0]) {
    // Caso de COMPILACAO, nao do usuario: o pacote saiu sem a chave. Dizer
    // isso evita a pessoa tentar de novo para sempre.
    pthread_mutex_lock(&trava);
    if (cancelamentoFio == cancelamento && fioAtual() && mesmaConta(usuarioFio)) {
      snprintf(erro, sizeof erro, "%s", i18n("pacote sem a chave do MDBList"));
      estado = MBA_ERRO;
    }
    pthread_mutex_unlock(&trava);
    fioPronto = 1;
    return NULL;
  }

  pares[0][0] = "client_id"; pares[0][1] = nuvem_mdblist_cliente();
  pares[1][0] = "scope";     pares[1][1] = "write";
  corpoForm(corpo, sizeof corpo, pares, 2);
  r = postar("/oauth/device-authorization/", corpo, &st, &retry);

  if (r && st >= 200 && st < 300) {
    const char *fim = r + strlen(r);
    double intervalo, expira;
    js_texto(r, fim, "device_code", dc, sizeof dc);
    js_texto(r, fim, "user_code", uc, sizeof uc);
    js_texto(r, fim, "verification_uri", vu, sizeof vu);
    intervalo = js_num(r, fim, "interval", 0.0);
    expira = js_num(r, fim, "expires_in", 0.0);
    if (intervalo >= 1.0 && intervalo <= 3600.0 && intervalo == (double)(unsigned)intervalo)
      novoPoll = (unsigned)(intervalo * 1000.0);
    if (expira > 0.0 && expira < 2000000.0) novoLimite = (long)(expira * 1000.0);
  }
  pthread_mutex_lock(&trava);
  if (cancelamentoFio != cancelamento || !fioAtual() || !mesmaConta(usuarioFio)) {
    pthread_mutex_unlock(&trava);
    free(r);
    fioPronto = 1;
    return NULL;
  }
  erro[0] = 0;
  snprintf(deviceCode, sizeof deviceCode, "%s", dc);
  snprintf(userCode, sizeof userCode, "%s", uc);
  snprintf(url, sizeof url, "%s", vu);
  if (novoPoll) pollMs = novoPoll;
  if (!deviceCode[0] || !userCode[0] || !urlVerificada(url)) {
    if (st == 429) { esperar429(retry); estado = MBA_PEDINDO; }
    else {
      snprintf(erro, sizeof erro,
               i18n("nao consegui pedir o codigo ao MDBList (HTTP %d)"), st);
      estado = MBA_ERRO;
    }
  } else {
    expiraAbs = (long)time(NULL) + novoLimite / 1000L;
    gravarFluxo();
    estado = MBA_AGUARDANDO;
  }
  pthread_mutex_unlock(&trava);
  free(r);
  fioPronto = 1;
  return NULL;
}

static void *fioPoll(void *u) {
  char corpo[900], t[300], rf[300] = "", erroFio[200] = "", novoId[33];
  char *r;
  int st = 0, retry = 0;
  long expiraNovo = 0;
  const char *pares[4][2];
  (void)u;

  pares[0][0] = "client_id";  pares[0][1] = nuvem_mdblist_cliente();
  pares[1][0] = "grant_type"; pares[1][1] = "urn:ietf:params:oauth:grant-type:device_code";
  pares[2][0] = "device_code"; pares[2][1] = deviceCodeFio;
  pares[3][0] = "scope";      pares[3][1] = "write";
  corpoForm(corpo, sizeof corpo, pares, 4);
  r = postar("/oauth/token/", corpo, &st, &retry);

  pthread_mutex_lock(&trava);
  if (cancelamentoFio != cancelamento || !mesmaConta(usuarioFio)) {
    pthread_mutex_unlock(&trava);
    free(r);
    limparArquivoInicioFio(); fioPronto = 1;
    return NULL;
  }
  if (fioDesconectado()) {
    pthread_mutex_unlock(&trava); free(r); limparArquivoInicioFio(); fioPronto = 1; return NULL;
  }
  if (r && st >= 200 && st < 300 &&
      tokensValidar(r, NULL, t, sizeof t, rf, sizeof rf, &expiraNovo, erroFio, sizeof erroFio)) {
    // Entropy failure must not block OAuth; the empty ID disables cache.
    novoVinculo(novoId);
    if (!fioAtual()) {
      char *atual = dados_ler(arqTokenDono(perfilFio, usuarioFio).s);
      int igual = arquivoInicioValido && (!!atual == arquivoInicioExiste) &&
                  (!atual || !strcmp(atual, arquivoInicioFio));
      free(atual);
      // Preserve newer credentials, but allow an unchanged previous profile.
      if (!igual || !gravarLinha(perfilFio, t, rf, expiraNovo, 0, "", usuarioFio, novoId)) {
        pthread_mutex_unlock(&trava); free(r); limparArquivoInicioFio(); fioPronto = 1; return NULL;
      }
      dados_apagar(arqFluxoDono(perfilFio, usuarioFio).s);
      printf("[mdblist] autorizacao do perfil %d chegou depois da troca; guardada no arquivo dele\n",
             perfilFio);
      pthread_mutex_unlock(&trava);
      free(r);
      limparArquivoInicioFio(); fioPronto = 1;
      return NULL;
    }
    // Persist before /user: lookup failure must not discard a valid grant.
    if (!gravarLinha(perfilFio, t, rf, expiraNovo, 0, "", usuarioFio, novoId)) {
      snprintf(erro, sizeof erro, "%s", i18n("não consegui guardar o vínculo do MDBList"));
      esquecerFluxo();
      estado = MBA_ERRO;
      pthread_mutex_unlock(&trava);
      free(r);
      limparArquivoInicioFio(); fioPronto = 1;
      return NULL;
    }
    ++geracao; limparIrmaosMDB(); gerFio = geracao; /* novo vinculo invalida escopos anteriores */
    snprintf(token, sizeof token, "%s", t);
    snprintf(vinculo, sizeof vinculo, "%s", novoId);
    snprintf(refresh, sizeof refresh, "%s", rf);
    expiraAbs = expiraNovo;
    usuarioId = 0;
    usuarioNome[0] = 0;
    esquecerFluxo();
    estado = MBA_LIGADO;
    pthread_mutex_unlock(&trava);
    buscarUsuario(perfilFio, t, rf, expiraNovo, novoId);
    free(r);
    limparArquivoInicioFio(); fioPronto = 1;
    return NULL;
  }
  // Respostas de erro do OAuth vem no corpo ("error": "..."), as vezes com
  // HTTP 400. Sem corpo legivel, so o status fala.
  { char tipo[40] = "";
    if (r) js_texto(r, r + strlen(r), "error", tipo, sizeof tipo);
    if (!fioAtual()) { pthread_mutex_unlock(&trava); free(r); limparArquivoInicioFio(); fioPronto = 1; return NULL; }
    if (tipo[0] && !strcmp(tipo, "authorization_pending")) {
      /* seguir perguntando */
    } else if (tipo[0] && !strcmp(tipo, "slow_down")) {
      pollMs += 5000u;
      if (pollMs > MBA_POLL_MAX) pollMs = MBA_POLL_MAX;
    } else if (tipo[0] && !strcmp(tipo, "expired_token")) {
      snprintf(erro, sizeof erro, "%s", i18n("o código expirou"));
      esquecerFluxo();
      estado = MBA_ERRO;
    } else if (tipo[0] && !strcmp(tipo, "access_denied")) {
      snprintf(erro, sizeof erro, "%s", i18n("autorização negada no MDBList"));
      esquecerFluxo();
      estado = MBA_ERRO;
    } else if (st == 429) {
      esperar429(retry);
    } else if (st) {
      snprintf(erro, sizeof erro, i18n("falha ao trocar o código (HTTP %d)"), st);
      if (erroFio[0]) snprintf(erro, sizeof erro, "%s", erroFio);
      esquecerFluxo();
      estado = MBA_ERRO;
    }
  }
  pthread_mutex_unlock(&trava);
  free(r);
  limparArquivoInicioFio(); fioPronto = 1;
  return NULL;
}

// RENOVAR PELO REFRESH TOKEN: o gatilho e o relanzamento do web (falta menos
// de um minuto) ou um token carregado ja vencido. O refresh ROTACIONA.
static void *fioRenovar(void *u) {
  char corpo[900], t[300], rf[300] = "", erroFio[200] = "";
  char *r;
  int st = 0, retry = 0;
  long expiraNovo = 0;
  const char *pares[3][2];
  (void)u;

  pares[0][0] = "client_id";  pares[0][1] = nuvem_mdblist_cliente();
  pares[1][0] = "grant_type"; pares[1][1] = "refresh_token";
  pares[2][0] = "refresh_token"; pares[2][1] = refreshFio;
  corpoForm(corpo, sizeof corpo, pares, 3);
  r = postar("/oauth/token/", corpo, &st, &retry);

  pthread_mutex_lock(&trava);
  if (cancelamentoFio != cancelamento || !mesmaConta(usuarioFio)) {
    pthread_mutex_unlock(&trava);
    free(r);
    fioPronto = 1;
    return NULL;
  }
  if (fioDesconectado()) {
    pthread_mutex_unlock(&trava); free(r); fioPronto = 1; return NULL;
  }
  if (r && st >= 200 && st < 300 &&
      tokensValidar(r, refreshFio, t, sizeof t, rf, sizeof rf, &expiraNovo, erroFio, sizeof erroFio)) {
    if (!fioAtual()) {
      if (!parGuardado(perfilFio, usuarioFio, NULL, refreshFio, vinculoFio, 0)) {
        pthread_mutex_unlock(&trava); free(r); fioPronto = 1; return NULL;
      }
      gravarLinhaPreservando(perfilFio, t, rf, expiraNovo, usuarioFio);
      printf("[mdblist] renovacao do perfil %d chegou depois da troca; guardada no arquivo dele\n",
             perfilFio);
      pthread_mutex_unlock(&trava);
      free(r);
      fioPronto = 1;
      return NULL;
    }
    snprintf(token, sizeof token, "%s", t);
    snprintf(refresh, sizeof refresh, "%s", rf);
    expiraAbs = expiraNovo;
    renovacaoPend = 0;
    if (!gravarLinha(perfil, token, refresh, expiraAbs, usuarioId, usuarioNome, usuarioFio, vinculo)) {
      snprintf(erro, sizeof erro, "%s", i18n("não consegui guardar a renovação do MDBList"));
      estado = MBA_ERRO;
    } else {
      estado = MBA_LIGADO;
      printf("[mdblist] credencial renovada pelo refresh token\n");
    }
  } else if (r && st >= 200 && st < 300) {
    // Never let a stale response delete a newer binding.
    if (!fioAtual()) { pthread_mutex_unlock(&trava); free(r); fioPronto = 1; return NULL; }
    // Credencial malformada na renovacao: o par antigo e invalido.
    snprintf(erro, sizeof erro, "%s", erroFio[0] ? erroFio : "credencial invalida");
    dados_apagar(arqTokenDono(perfilFio, usuarioFio).s);
    if (fioAtual()) {
      limparIrmaosMDB();
      token[0] = refresh[0] = 0;
      expiraAbs = 0;
      estado = MBA_INVALIDO;
    }
  } else {
    char tipo[40] = "";
    if (r) js_texto(r, r + strlen(r), "error", tipo, sizeof tipo);
    if (!fioAtual()) { pthread_mutex_unlock(&trava); free(r); fioPronto = 1; return NULL; }
    if ((tipo[0] && (!strcmp(tipo, "invalid_grant") || !strcmp(tipo, "invalid_token"))) ||
        st == 400 || st == 401 || st == 403) {
      // O refresh tambem morreu: o vinculo sai do disco (o web grava so a
      // geracao vazia) e a tela passa a pedir um novo vinculo.
      snprintf(erro, sizeof erro, "%s",
               i18n("a sessão do MDBList expirou — conecte de novo"));
      dados_apagar(arqTokenDono(perfilFio, usuarioFio).s);
      dados_apagar(arqFluxoDono(perfilFio, usuarioFio).s);
      limparIrmaosMDB();
      token[0] = refresh[0] = 0;
      expiraAbs = 0;
      estado = MBA_INVALIDO;
    } else if (st == 429) {
      esperar429(retry);
    }
    // Falha de TRANSPORTE (st==0): estado nao muda; mdblistauth_passo tenta
    // de novo no minuto seguinte, porque TV sem rede nao e sessao morta.
  }
  pthread_mutex_unlock(&trava);
  free(r);
  fioPronto = 1;
  return NULL;
}

static void soltar(void *(*rotina)(void *)) {
  if (fioVivo) return;
  usuarioCopiar(usuarioFio);
  if (strcmp(usuarioFio, usuarioEstado)) return;
  fioPronto = 0;
  gerFio = geracao;
  cancelamentoFio = cancelamento;
  perfilFio = perfil;
  snprintf(refreshFio, sizeof refreshFio, "%s", refresh);
  snprintf(vinculoFio, sizeof vinculoFio, "%s", vinculo);
  snprintf(deviceCodeFio, sizeof deviceCodeFio, "%s", deviceCode);
  limparArquivoInicioFio();
  if (rotina == fioPoll) {
    char *inicio = dados_ler(arqTokenDono(perfilFio, usuarioFio).s);
    arquivoInicioExiste = inicio != NULL;
    arquivoInicioValido = !inicio || strlen(inicio) < sizeof arquivoInicioFio;
    if (inicio && arquivoInicioValido) snprintf(arquivoInicioFio, sizeof arquivoInicioFio, "%s", inicio);
    free(inicio);
  }
  if (pthread_create(&fio, NULL, rotina, NULL) == 0) { pthread_detach(fio); fioVivo = 1; }
  else { limparArquivoInicioFio(); snprintf(erro, sizeof erro, "%s", i18n("sem fio para falar com o MDBList")); estado = MBA_ERRO; }
}

static int escopoValidoTravado(const MbaEscopo *s) {
  return s && token[0] && s->perfil == perfil && s->geracao == geracao &&
         nv_perfil_sessao_atual(s->sessao) && mesmaConta(usuarioEstado);
}
int mdblistauth_escopo(MbaEscopo *out) {
  int ok;
  if (!out) return 0;
  pthread_mutex_lock(&trava);
  ok = token[0] && mesmaConta(usuarioEstado);
  out->perfil = perfil; out->geracao = geracao;
  out->sessao = nv_perfil_sessao_ler();
  pthread_mutex_unlock(&trava);
  return ok;
}
int mdblistauth_escopo_atual(const MbaEscopo *s) {
  int ok;
  pthread_mutex_lock(&trava);
  ok = escopoValidoTravado(s);
  pthread_mutex_unlock(&trava);
  return ok;
}
int mdblistauth_escopo_travar(const MbaEscopo *s, char *nome, unsigned tam) {
  char atual[80];
  if (!s || !nome || !tam) return 0;
  nome[0] = 0;
  for (;;) {
    // Token writers take token -> session. Read identity before session.
    usuarioCopiar(atual);
    if (!nv_perfil_sessao_travar(s->sessao)) return 0;
    if (pthread_mutex_trylock(&trava) == 0) break;
    // Release session before waiting for auth: another auth worker may wait
    // on token while a token writer waits on session. Recheck everything.
    nv_perfil_sessao_destravar();
    pthread_mutex_lock(&trava);
    pthread_mutex_unlock(&trava);
  }
  if (!token[0] || s->perfil != perfil || s->geracao != geracao ||
      atual[0] == MBA_DONO_INVALIDO || usuarioEstado[0] == MBA_DONO_INVALIDO ||
      strcmp(atual, usuarioEstado)) {
    pthread_mutex_unlock(&trava);
    nv_perfil_sessao_destravar();
    return 0;
  }
  if (!donoNome(nome, tam, perfil, usuarioEstado, "-retrato")) {
    pthread_mutex_unlock(&trava);
    nv_perfil_sessao_destravar();
    return 0;
  }
  return 1;
}
long mdblistauth_usuario_id_travado(void) { return usuarioId; }
const char *mdblistauth_vinculo_travado(void) { return vinculo; }
void mdblistauth_escopo_destravar(void) {
  pthread_mutex_unlock(&trava);
  nv_perfil_sessao_destravar();
}
int mdblistauth_token_escopo(const MbaEscopo *s, char *out, unsigned size) {
  int ok;
  if (!out || !size) return 0;
  pthread_mutex_lock(&trava);
  ok = escopoValidoTravado(s) && token[0];
  snprintf(out, size, "%s", ok ? token : "");
  pthread_mutex_unlock(&trava);
  return ok;
}

int mdblistauth_configurado(void) { return nuvem_mdblist_cliente()[0] != 0; }
int mdblistauth_ligado(void) { return token[0] != 0; }
const char *mdblistauth_token(void) { return token; }
long mdblistauth_usuario_id(void) { return usuarioId; }
const char *mdblistauth_usuario_nome(void) { return usuarioNome; }

static void comecarTravado(void) {
  if (estado == MBA_PEDINDO || estado == MBA_AGUARDANDO) return;
  usuarioCopiar(usuarioEstado);
  if (usuarioEstado[0] == MBA_DONO_INVALIDO) {
    snprintf(erro, sizeof erro, "%s", i18n("identidade da conta indisponível"));
    estado = MBA_ERRO;
    return;
  }
  erro[0] = 0;
  comecouMs = 0;
  pollMs = MBA_POLL_PADRAO;
  estado = MBA_PEDINDO;
  if (!esperaMs && !esperaArmada) soltar(fioPedir);
}

void mdblistauth_comecar(void) {
  pthread_mutex_lock(&trava);
  comecarTravado();
  pthread_mutex_unlock(&trava);
}

// 401 na API de tracking: o web refaz o token e repete o pedido. Mesma
// convensao do passo: sob a mesma trava, marca a renovacao e
// solta o fio dela agora, sem esperar o relogio do passo.
static void renovarTravado(void) {
  if (estado != MBA_LIGADO || !refresh[0]) return;
  renovacaoPend = 1;
  if (fioVivo) return;
  soltar(fioRenovar);
}

void mdblistauth_renovar_agora(void) {
  pthread_mutex_lock(&trava);
  renovarTravado();
  pthread_mutex_unlock(&trava);
}

int mdblistauth_renovar_escopo(const MbaEscopo *s) {
  int ok;
  pthread_mutex_lock(&trava);
  ok = escopoValidoTravado(s) && token[0];
  if (ok) renovarTravado();
  pthread_mutex_unlock(&trava);
  return ok;
}

static void passoTravado(unsigned agoraMs) {
  if (!mesmaConta(usuarioEstado)) {
    if (fioVivo && fioPronto) { fioVivo = 0; fioPronto = 0; }
    return;
  }
  if (fioVivo && fioPronto) { fioVivo = 0; fioPronto = 0; }
  if (fioVivo) return;
  if (esperaMs) {
    retomarEm = agoraMs + esperaMs;
    esperaMs = 0; esperaArmada = 1;
  }
  if (esperaArmada) {
    if ((int)(agoraMs - retomarEm) < 0) return;
    esperaArmada = 0;
  }
  if (estado == MBA_PEDINDO) { soltar(fioPedir); return; }

  // Renovacao preventiva: token vencido no papel (carregar) ou faltando menos
  // de um minuto — o mesmo gatilho do web. Uma tentativa por minuto.
  if ((renovacaoPend ||
       (estado == MBA_LIGADO && refresh[0] && expiraAbs > 0 &&
        (long)time(NULL) >= expiraAbs - MBA_RENOVA_ANTES)) &&
      estado == MBA_LIGADO && refresh[0]) {
    static unsigned ultimaRenovacao;
    if (!ultimaRenovacao || agoraMs - ultimaRenovacao > 60000u) {
      ultimaRenovacao = agoraMs;
      soltar(fioRenovar);
      return;
    }
  }

  if (estado != MBA_AGUARDANDO) return;
  if (!comecouMs) comecouMs = agoraMs;
  if (expiraAbs && (long)time(NULL) >= expiraAbs) {
    snprintf(erro, sizeof erro, "%s", i18n("o código expirou"));
    esquecerFluxo();
    estado = MBA_ERRO;
    return;
  }
  if (agoraMs >= proximoPoll) {
    proximoPoll = agoraMs + pollMs;
    soltar(fioPoll);
  }
}

void mdblistauth_passo(unsigned agoraMs) {
  pthread_mutex_lock(&trava);
  passoTravado(agoraMs);
  pthread_mutex_unlock(&trava);
}

void mdblistauth_cancelar(void) {
  pthread_mutex_lock(&trava);
  if (estado == MBA_PEDINDO || estado == MBA_AGUARDANDO || estado == MBA_ERRO)
    estado = token[0] ? MBA_LIGADO : MBA_PARADO;
  pthread_mutex_unlock(&trava);
}

MbaEstado   mdblistauth_estado(void) { return estado; }
const char *mdblistauth_codigo(void) { return userCode; }
const char *mdblistauth_url(void)    { return url; }
int mdblistauth_aguardando(void) { return esperaMs || esperaArmada; }
const char *mdblistauth_erro(void) {
  return mdblistauth_aguardando() ? i18n("Não foi possível agora. Tente novamente.") : erro;
}
