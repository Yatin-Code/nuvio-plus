// Ver contaextra.h. So existe com NV_TPK_NUVIO_HOME.
// A descoberta roda num fio proprio (rede_baixar bloqueia); o HTTP bruto nao
// expoe o status, entao http_error detalhado nao tem como ser reproduzido
// aqui — qualquer falha de transporte vira o erro oficial de conexao.
#ifdef NV_TPK_NUVIO_HOME
#include "contaextra.h"
#include "dados.h"
#include "idioma.h"
#include "js.h"
#include "nuvem.h"
#include "sessao.h"
#include "rede.h"
#include "teclado.h"
#include "gfx.h"
#include "text.h"
#include "layout.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <strings.h>
#include <pthread.h>
#include <ctype.h>

// ------------------------------------------------------------ URLs (puras)
static void aparar(char *s) {
  char *p = s;
  size_t n;
  while (*p && isspace((unsigned char)*p)) p++;
  if (p != s) memmove(s, p, strlen(p) + 1);
  n = strlen(s);
  while (n > 0 && isspace((unsigned char)s[n - 1])) s[--n] = 0;
}

// Esquema/host/porta de uma URL absoluta http(s). 1 se valida nas regras de
// parseServerUrl: esquema http/https, host presente, sem userinfo, sem
// busca/hash, sem espaco. `host` sai sem colchetes (forma ::1 ok).
static int urlPartes(const char *s, char *esquema, unsigned tamE,
                     char *host, unsigned tamH, char *porta, unsigned tamP) {
  const char *p, *fimAuth, *dois = strstr(s, "://");
  size_t n;
  if (!dois) return 0;
  n = (size_t)(dois - s);
  if (n == 0 || n >= tamE) return 0;
  memcpy(esquema, s, n); esquema[n] = 0;
  if (strcasecmp(esquema, "http") && strcasecmp(esquema, "https")) return 0;
  for (p = s; *p; p++) if (isspace((unsigned char)*p)) return 0;
  if (strchr(s, '?') || strchr(s, '#')) return 0;
  p = dois + 3;
  fimAuth = p;
  while (*fimAuth && *fimAuth != '/') fimAuth++;
  /* '@' dentro da authority = userinfo: invalido (parseServerUrl). */
  if (memchr(p, '@', (size_t)(fimAuth - p))) return 0;
  if (porta) porta[0] = 0;
  if (*p == '[') {   /* IPv6 literal */
    const char *fecha = strchr(p, ']');
    size_t hn;
    if (!fecha || fecha <= p + 1) return 0;
    hn = (size_t)(fecha - (p + 1));
    if (hn >= tamH) return 0;
    memcpy(host, p + 1, hn); host[hn] = 0;
    p = fecha + 1;
  } else {
    const char *d = p;
    size_t hn;
    while (d < fimAuth && *d != ':') d++;
    hn = (size_t)(d - p);
    if (hn == 0 || hn >= tamH) return 0;
    memcpy(host, p, hn); host[hn] = 0;
    p = d;
  }
  if (*p == ':') {
    const char *d = p + 1;
    size_t pn = 0;
    while (d < fimAuth && isdigit((unsigned char)*d)) d++;
    if (d == p + 1 || d != fimAuth) return 0;
    pn = (size_t)(d - (p + 1));
    if (porta) {
      if (pn >= tamP) return 0;
      memcpy(porta, p + 1, pn); porta[pn] = 0;
    }
  } else if (*p && *p != '/') return 0;
  return host[0] != 0;
}

int contaextra_url_valida(const char *s) {
  char e[8], h[300], po[16];
  char buf[900];
  if (!s) return 0;
  snprintf(buf, sizeof buf, "%s", s);
  aparar(buf);
  return urlPartes(buf, e, sizeof e, h, sizeof h, po, sizeof po);
}

static int hostPrivado(const char *hostBruto) {
  char h[300];
  size_t n;
  int a, b, c, d;
  snprintf(h, sizeof h, "%s", hostBruto ? hostBruto : "");
  n = strlen(h);
  if (n >= 2 && h[0] == '[' && h[n - 1] == ']') { memmove(h, h + 1, n - 2); h[n - 2] = 0; n -= 2; }
  for (size_t i = 0; i < n; i++) h[i] = (char)tolower((unsigned char)h[i]);
  if (!strcmp(h, "localhost") || !strcmp(h, "::1")) return 1;
  if (n > 6 && !strcmp(h + n - 6, ".local")) return 1;
  if (!strncmp(h, "127.", 4) || !strncmp(h, "10.", 3) || !strncmp(h, "192.168.", 8)) return 1;
  if (sscanf(h, "%d.%d.%d.%d", &a, &b, &c, &d) == 4) {
    if (a == 172 && b >= 16 && b <= 31) return 1;
    if (a == 169 && b == 254) return 1;
  }
  return 0;
}

int contaextra_privado(const char *hostOuUrl) {
  char e[8], h[300], po[16], buf[900];
  if (!hostOuUrl) return 0;
  snprintf(buf, sizeof buf, "%s", hostOuUrl);
  aparar(buf);
  if (strstr(buf, "://") && urlPartes(buf, e, sizeof e, h, sizeof h, po, sizeof po))
    return hostPrivado(h);
  return hostPrivado(buf);
}

int contaextra_seguro(const char *url) {
  char e[8], h[300], po[16], buf[900];
  if (!url) return 0;
  snprintf(buf, sizeof buf, "%s", url);
  aparar(buf);
  return urlPartes(buf, e, sizeof e, h, sizeof h, po, sizeof po) && !strcasecmp(e, "https");
}

int contaextra_publico(const char *url) {
  char e[8], h[300], po[16], buf[900];
  if (!url) return 0;
  snprintf(buf, sizeof buf, "%s", url);
  aparar(buf);
  return urlPartes(buf, e, sizeof e, h, sizeof h, po, sizeof po) && !hostPrivado(h);
}

int contaextra_mesmo(const char *a, const char *b) {
  char ea[8], ha[300], pa[16], eb[8], hb[300], pb[16], ba[900], bb[900];
  long portaA, portaB;
  if (!a || !b) return 0;
  snprintf(ba, sizeof ba, "%s", a); aparar(ba);
  snprintf(bb, sizeof bb, "%s", b); aparar(bb);
  if (!urlPartes(ba, ea, sizeof ea, ha, sizeof ha, pa, sizeof pa)) return 0;
  if (!urlPartes(bb, eb, sizeof eb, hb, sizeof hb, pb, sizeof pb)) return 0;
  if (strcasecmp(ha, hb)) return 0;
  portaA = pa[0] ? atol(pa) : (!strcasecmp(ea, "https") ? 443 : 80);
  portaB = pb[0] ? atol(pb) : (!strcasecmp(eb, "https") ? 443 : 80);
  return portaA == portaB;
}

int contaextra_url_descoberta(const char *entrada, char *dst, unsigned tam) {
  char buf[900], e[8], h[300], po[16];
  size_t n;
  const char *corte;
  if (!entrada || !dst || tam < 16) return 0;
  snprintf(buf, sizeof buf, "%s", entrada);
  aparar(buf);
  if (!buf[0]) return 0;
  corte = strpbrk(buf, "?#");
  if (corte) buf[corte - buf] = 0;
  if (!strstr(buf, "://")) {
    char com[916];
    snprintf(com, sizeof com, "https://%s", buf);
    snprintf(buf, sizeof buf, "%s", com);
  }
  if (!urlPartes(buf, e, sizeof e, h, sizeof h, po, sizeof po)) return 0;
  n = strlen(buf);
  while (n > 0 && buf[n - 1] == '/') buf[--n] = 0;
  if (n > 18 && !strcmp(buf + n - 18, "/.well-known/nuvio")) buf[n - 18] = 0;
  while (n > 0 && buf[strlen(buf) - 1] == '/') buf[strlen(buf) - 1] = 0;
  if (snprintf(dst, tam, "%s/.well-known/nuvio", buf) >= (int)tam) return 0;
  return 1;
}

static int boolJson(const char *doc, const char *chave) {
  char bruto[64], *p = bruto;
  if (!js_bruto(doc, NULL, chave, bruto, sizeof bruto)) return 0;
  while (*p == ' ' || *p == '\t') p++;
  return !strncmp(p, "true", 4) && (p[4] == 0 || p[4] == ',' || p[4] == '}' ||
                                    p[4] == ' ' || p[4] == '\n');
}

int contaextra_analisar(const char *doc, const char *urlDescoberta, ContaServidor *out) {
  char texto[1200], backend[300];
  double versao;
  size_t n;
  if (!doc || !out) return CONTA_ERRO_DOC;
  n = strlen(doc);
  if (n > CONTA_DOC_MAX) return CONTA_ERRO_GRANDE;
  if (!strchr(doc, '{')) return CONTA_ERRO_DOC;
  versao = js_num(doc, NULL, "version", -1.0);
  if (versao != 1.0) return CONTA_ERRO_VERSAO;
  if (!js_texto(doc, NULL, "service", texto, sizeof texto) || strcasecmp(texto, "nuvio"))
    return CONTA_ERRO_SERVICO;
  if (!boolJson(doc, "self_hosted")) return CONTA_ERRO_NAOSELF;
  if (!js_texto(doc, NULL, "backend_url", backend, sizeof backend)) return CONTA_ERRO_CONFIG;
  aparar(backend);
  n = strlen(backend);
  if (!n || !contaextra_url_valida(backend)) return CONTA_ERRO_CONFIG;
  while (n > 0 && backend[n - 1] == '/') backend[--n] = 0;
  if (!js_texto(doc, NULL, "publishable_key", texto, sizeof texto)) return CONTA_ERRO_CONFIG;
  aparar(texto);
  if (!texto[0]) return CONTA_ERRO_CONFIG;
  memset(out, 0, sizeof *out);
  snprintf(out->backend, sizeof out->backend, "%s", backend);
  snprintf(out->chave, sizeof out->chave, "%s", texto);
  snprintf(out->descoberta, sizeof out->descoberta, "%s", urlDescoberta ? urlDescoberta : "");
  out->capEmail = boolJson(doc, "email_password_auth");
  out->capTv = boolJson(doc, "tv_login");
  out->capParty = boolJson(doc, "watch_party");
  if (!out->capEmail && !out->capTv) { memset(out, 0, sizeof *out); return CONTA_ERRO_AUTH; }
  return CONTA_OK;
}

const char *contaextra_erro_texto(int erro, int status) {
  static char httpBuf[160];
  switch (erro) {
    case CONTA_ERRO_URL: return i18n("Digite uma URL de Backend válida em HTTP ou HTTPS.");
    case CONTA_ERRO_OFICIAL:
      return contaextra_personalizado()
        ? i18n("api.nuvio.tv é o servidor oficial. Feche este diálogo e escolha “Usar servidor oficial” para voltar.")
        : i18n("api.nuvio.tv é o servidor oficial e já está selecionado.");
    case CONTA_ERRO_HTTP:
      snprintf(httpBuf, sizeof httpBuf, i18n("O endpoint de descoberta retornou HTTP %d."), status);
      return httpBuf;
    case CONTA_ERRO_GRANDE: return i18n("O documento de descoberta é maior do que o permitido.");
    case CONTA_ERRO_DOC: return i18n("O servidor retornou um documento de descoberta inválido.");
    case CONTA_ERRO_VERSAO: return i18n("Esta versão do documento de descoberta não é suportada.");
    case CONTA_ERRO_SERVICO: return i18n("O documento de descoberta não é para este app.");
    case CONTA_ERRO_NAOSELF: return i18n("O documento de descoberta não identifica um servidor self-hosted.");
    case CONTA_ERRO_CONFIG: return i18n("O documento de descoberta não contém uma URL de Backend ou chave publicável válida.");
    case CONTA_ERRO_AUTH: return i18n("O servidor não anuncia um método de login compatível.");
    default: return i18n("Não foi possível alcançar o endpoint de descoberta. Verifique a URL e a disponibilidade do servidor.");
  }
}

// ------------------------------------------------------------ estado e disco
static int cfgCarregado, cfgCustom;
static ContaServidor cfgAtual;
#define CONTA_ARQ "servidorcfg.txt"

static void cfgGravar(void) {
  char corpo[2600];
  if (!cfgCustom) { dados_apagar(CONTA_ARQ); return; }
  snprintf(corpo, sizeof corpo,
           "custom\t1\nbackend\t%s\nchave\t%s\ndescoberta\t%s\ncaps\t%d%d%d\n",
           cfgAtual.backend, cfgAtual.chave, cfgAtual.descoberta,
           cfgAtual.capEmail, cfgAtual.capTv, cfgAtual.capParty);
  dados_gravar(CONTA_ARQ, corpo);
}

void contaextra_carregar(void) {
  char *t, *salva = NULL, *l;
  if (cfgCarregado) return;
  cfgCarregado = 1;
  cfgCustom = 0;
  memset(&cfgAtual, 0, sizeof cfgAtual);
  t = dados_ler(CONTA_ARQ);
  if (!t) return;
  for (l = strtok_r(t, "\n", &salva); l; l = strtok_r(NULL, "\n", &salva)) {
    if (!strncmp(l, "custom\t", 7)) cfgCustom = atoi(l + 7) != 0;
    else if (!strncmp(l, "backend\t", 8)) snprintf(cfgAtual.backend, sizeof cfgAtual.backend, "%s", l + 8);
    else if (!strncmp(l, "chave\t", 6)) snprintf(cfgAtual.chave, sizeof cfgAtual.chave, "%s", l + 6);
    else if (!strncmp(l, "descoberta\t", 11)) snprintf(cfgAtual.descoberta, sizeof cfgAtual.descoberta, "%s", l + 11);
    else if (!strncmp(l, "caps\t", 5)) {
      cfgAtual.capEmail = l[5] == '1';
      cfgAtual.capTv = l[6] == '1';
      cfgAtual.capParty = l[7] == '1';
    }
  }
  if (!cfgCustom || !cfgAtual.backend[0] || !cfgAtual.chave[0]) {
    cfgCustom = 0;
    memset(&cfgAtual, 0, sizeof cfgAtual);
  }
}

int contaextra_personalizado(void) { contaextra_carregar(); return cfgCustom; }
const ContaServidor *contaextra_atual(void) {
  contaextra_carregar();
  return cfgCustom ? &cfgAtual : NULL;
}

static void tvLoginBase(const ContaServidor *cfg, char *dst, unsigned tam) {
  snprintf(dst, tam, "%s/tv-login", cfg->backend);
}

void contaextra_aplicar_salvo(void) {
  char base[400];
  contaextra_carregar();
  if (!cfgCustom) return;
  tvLoginBase(&cfgAtual, base, sizeof base);
  nuvem_definir_servidor(cfgAtual.backend, cfgAtual.chave, base);
}

void contaextra_aplicar(const ContaServidor *cfg) {
  char base[400];
  if (!cfg) return;
  contaextra_carregar();
  cfgAtual = *cfg;
  cfgCustom = 1;
  cfgGravar();
  tvLoginBase(&cfgAtual, base, sizeof base);
  nuvem_definir_servidor(cfgAtual.backend, cfgAtual.chave, base);
  sessao_sair();   // oficial: a troca encerra a sessao (e reinicia o app)
}

void contaextra_usar_oficial(void) {
  contaextra_carregar();
  cfgCustom = 0;
  memset(&cfgAtual, 0, sizeof cfgAtual);
  cfgGravar();
  nuvem_restaurar_padrao();
  sessao_sair();
}

// ------------------------------------------------------------ descoberta async
static pthread_t descFio;
static int descRodando, descEstado;   // 0 pendente, 1 ok, -1 erro
static int descErro, descGeracao;
static ContaServidor descResultado;
static char descUrl[600];

static void *descobrirFio(void *arg) {
  int ger = *(int *)arg;
  char *corpo = rede_baixar(descUrl, 15);
  int erro = CONTA_OK;
  ContaServidor cfg;
  memset(&cfg, 0, sizeof cfg);
  if (!corpo) erro = CONTA_ERRO_CONEXAO;
  else {
    erro = contaextra_analisar(corpo, descUrl, &cfg);
    free(corpo);
  }
  if (ger == descGeracao) {
    descResultado = cfg;
    descErro = erro;
    descEstado = erro == CONTA_OK ? 1 : -1;
  }
  descRodando = 0;
  return NULL;
}

void contaextra_descobrir(const char *entrada) {
  static int ger;
  char url[600];
  contaextra_carregar();
  descEstado = 0; descErro = CONTA_OK;
  memset(&descResultado, 0, sizeof descResultado);
  if (!contaextra_url_descoberta(entrada, url, sizeof url)) {
    descEstado = -1; descErro = CONTA_ERRO_URL; descRodando = 0;
    return;
  }
  if (contaextra_mesmo(url, nuvem_servidor_padrao())) {
    descEstado = -1; descErro = CONTA_ERRO_OFICIAL; descRodando = 0;
    return;
  }
  snprintf(descUrl, sizeof descUrl, "%s", url);
  ger++;
  descGeracao = ger;
  descRodando = 1;
  if (pthread_create(&descFio, NULL, descobrirFio, &descGeracao) != 0) {
    descRodando = 0; descEstado = -1; descErro = CONTA_ERRO_CONEXAO;
  }
}

int contaextra_descobrindo(void) { return descRodando; }
int contaextra_resultado(ContaServidor *out, int *erro) {
  if (descEstado == 0) return 0;
  if (descEstado > 0) { if (out) *out = descResultado; return 1; }
  if (erro) *erro = descErro;
  return -1;
}
void contaextra_cancelar_descoberta(void) {
  descGeracao++;
  descRodando = 0;
  descEstado = 0;
}

// ------------------------------------------------------------ sync code (09)
static int syncCarregado;
static char syncCodigo[512];
#define SYNCODE_ARQ "syncode.txt"

void syncode_carregar(void) {
  char *t;
  if (syncCarregado) return;
  syncCarregado = 1;
  syncCodigo[0] = 0;
  t = dados_ler(SYNCODE_ARQ);
  if (t) {
    snprintf(syncCodigo, sizeof syncCodigo, "%s", t);
    aparar(syncCodigo);
  }
}
const char *syncode_codigo(void) { syncode_carregar(); return syncCodigo; }
void syncode_definir(const char *codigo) {
  syncode_carregar();
  snprintf(syncCodigo, sizeof syncCodigo, "%s", codigo ? codigo : "");
  aparar(syncCodigo);
  if (syncCodigo[0]) dados_gravar(SYNCODE_ARQ, syncCodigo);
  else dados_apagar(SYNCODE_ARQ);
}
void syncode_limpar(void) {
  syncode_carregar();
  syncCodigo[0] = 0;
  dados_apagar(SYNCODE_ARQ);
}

// ------------------------------------------------------------ UI
enum { CE_LISTA = 0, CE_ENTRADA, CE_REVISAO, CE_OFICIAL, CE_SYNC };
static int ceAberto, ceTela /*0 servidor, 1 sync*/, ceModo, ceFoco;
static char ceEntrada[600], ceErroTxt[256];
static char ceSyncEntrada[512];   /* rascunho do dialogo de sincronia (09) */
static int ceErro;
static ContaServidor ceDescoberto;
static int ceDescobertaAtiva;

static int ceItens(void) {
  if (ceTela == 1) return ceModo == CE_ENTRADA ? 3 : 3;
  if (ceModo == CE_LISTA) return contaextra_personalizado() ? 3 : 2;
  if (ceModo == CE_ENTRADA) return 3;      /* input, cancelar, verificar */
  return 2;                                /* cancelar, primario */
}

static void ceLimitar(void) {
  int n = ceItens();
  if (ceFoco >= n) ceFoco = n - 1;
  if (ceFoco < 0) ceFoco = 0;
}

static void cePreencherEntrada(void) {
  const ContaServidor *c = contaextra_atual();
  const char *fonte = c ? (c->descoberta[0] ? c->descoberta : c->backend) : nuvem_url();
  size_t n = strlen(fonte);
  snprintf(ceEntrada, sizeof ceEntrada, "%s", fonte ? fonte : "");
  if (n > 18 && !strcmp(ceEntrada + n - 18, "/.well-known/nuvio")) ceEntrada[n - 18] = 0;
}

int contaextra_abrir(int tela) {
  contaextra_carregar();
  syncode_carregar();
  ceAberto = 1;
  ceTela = tela == 1 ? 1 : 0;
  ceModo = CE_LISTA;
  ceFoco = 0;
  ceErro = CONTA_OK;
  ceErroTxt[0] = 0;
  ceDescobertaAtiva = 0;
  memset(&ceDescoberto, 0, sizeof ceDescoberto);
  cePreencherEntrada();
  return ceAberto;
}
int contaextra_aberto(void) { return ceAberto; }
int contaextra_tela(void) { return ceTela; }
int contaextra_modo(void) { return ceModo; }
void contaextra_ir_oficial(void) {
  if (!ceAberto || ceTela != 0) return;
  ceModo = CE_OFICIAL;
  ceFoco = 0;
  ceErroTxt[0] = 0;
}
int contaextra_foco(void) { return ceFoco; }
static void ceFechar(void) {
  ceAberto = 0;
  if (contaextra_descobrindo()) contaextra_cancelar_descoberta();
  ceDescobertaAtiva = 0;
}

static void cePoluirDescoberta(void) {
  ContaServidor cfg;
  int erro = CONTA_OK, r;
  if (!ceDescobertaAtiva) return;
  r = contaextra_resultado(&cfg, &erro);
  if (r == 0) return;
  ceDescobertaAtiva = 0;
  ceFoco = 0;
  if (r > 0) {
    ceDescoberto = cfg;
    ceErro = CONTA_OK;
    ceModo = CE_REVISAO;
  } else {
    ceErro = erro;
    snprintf(ceErroTxt, sizeof ceErroTxt, "%s", contaextra_erro_texto(erro, 0));
    ceModo = CE_ENTRADA;
  }
}

static void ceCancelarDialogo(void) {
  contaextra_cancelar_descoberta();
  ceDescobertaAtiva = 0;
  ceErro = CONTA_OK;
  ceErroTxt[0] = 0;
  ceModo = CE_LISTA;
  ceFoco = 0;
}

static void ceAbrirTecladoEntrada(void) {
  teclado_contexto(i18n("Conectar a servidor personalizado"));
  teclado_abrir_com(i18n("Conectar a servidor personalizado"), i18n("https://backend.example.com"),
                    599, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789:/.-_?=&%#+~@", ceEntrada);
  teclado_tipo(TECLADO_TIPO_TEXTO);
}
static void ceAbrirTecladoSync(void) {
  teclado_abrir_com(i18n("Código de Sincronia"), i18n("Insira o código de sincronização"),
                    511, "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_.", ceSyncEntrada);
  teclado_tipo(TECLADO_TIPO_TEXTO);
}

static void ceVerificar(void) {
  if (contaextra_descobrindo()) return;
  contaextra_descobrir(ceEntrada);
  ceDescobertaAtiva = 1;
  ceErroTxt[0] = 0;
}

static void ceOk(void) {
  if (ceTela == 1) {
    if (ceModo == CE_SYNC) {
      // Dialogo oficial (syncCodeScreen.js): campo focado primeiro; Salvar
      // grava aparado (syncode_definir apara), Cancelar descarta o rascunho.
      // OK no campo abre o teclado sobre o rascunho (como na entrada do
      // servidor); o texto so volta para o rascunho, nao grava direto.
      if (ceFoco == 0) ceAbrirTecladoSync();
      else {
        if (ceFoco == 1) syncode_definir(ceSyncEntrada);
        ceModo = CE_LISTA; ceFoco = 0;
      }
    } else if (ceModo == CE_LISTA) {
      if (ceFoco == 0) {
        snprintf(ceSyncEntrada, sizeof ceSyncEntrada, "%s", syncode_codigo());
        ceModo = CE_SYNC; ceFoco = 0;
      }
      else if (ceFoco == 1) syncode_limpar();
      else ceFechar();
    }
    return;
  }
  if (ceModo == CE_LISTA) {
    int n = contaextra_personalizado() ? 3 : 2;
    if (ceFoco == 0) {
      cePreencherEntrada();
      ceErro = CONTA_OK; ceErroTxt[0] = 0;
      ceModo = CE_ENTRADA; ceFoco = 0;
    } else if (contaextra_personalizado() && ceFoco == 1 && n == 3) {
      ceModo = CE_OFICIAL; ceFoco = 0;
    } else ceFechar();
    return;
  }
  if (ceModo == CE_ENTRADA) {
    if (ceFoco == 0) ceAbrirTecladoEntrada();
    else if (ceFoco == 1) ceCancelarDialogo();
    else ceVerificar();
    return;
  }
  if (ceModo == CE_REVISAO) {
    if (ceFoco == 1) {
      contaextra_aplicar(&ceDescoberto);
      ceFechar();
    } else ceCancelarDialogo();
    return;
  }
  if (ceModo == CE_OFICIAL) {
    if (ceFoco == 1) {
      contaextra_usar_oficial();
      ceFechar();
    } else ceCancelarDialogo();
  }
}

void contaextra_evento(const SDL_Event *e) {
  SDL_Keycode k;
  int ok, voltar;
  if (!ceAberto || e->type != SDL_KEYDOWN) return;
  if (teclado_aberto()) { teclado_evento(e); return; }
  k = e->key.keysym.sym;
  ok = (k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_SPACE) && !e->key.repeat;
  voltar = k == SDLK_AC_BACK || k == SDLK_ESCAPE || k == SDLK_BACKSPACE;
  cePoluirDescoberta();
  if (voltar) {
    if (ceModo == CE_ENTRADA || ceModo == CE_REVISAO || ceModo == CE_OFICIAL ||
        ceModo == CE_SYNC) ceCancelarDialogo();
    else ceFechar();
    return;
  }
  if (k == SDLK_UP || k == SDLK_LEFT) ceFoco--;
  else if (k == SDLK_DOWN || k == SDLK_RIGHT) ceFoco++;
  else if (ok) ceOk();
  ceLimitar();
}

void contaextra_atualizar(float dt, Uint32 agora) {
  (void)dt; (void)agora;
  if (!ceAberto) return;
  if (teclado_aberto()) teclado_atualizar(dt, agora);
  if (teclado_resultado() == TECLADO_PRONTO) {
    if (ceTela == 1) snprintf(ceSyncEntrada, sizeof ceSyncEntrada, "%s", teclado_texto());
    else {
      snprintf(ceEntrada, sizeof ceEntrada, "%s", teclado_texto());
      ceVerificar();   /* IME Done no Tizen dispara a verificacao (methods-04) */
    }
  }
  cePoluirDescoberta();
}

// ---- desenho ---------------------------------------------------------------
#define CE_FUNDO .051f
#define CE_CARD .133f
#define CE_FOCO .188f

// Lista auth-simple (components-02.css:82-143 + base.css): shell com
// padding 56/72 e justify-center, hero max-width 760 (titulo 48/1.08,
// subtitulos 22/1.4 com margem 14, margem inferior do hero 34), actions
// min(920px, 100%) com gap 16 e cartoes min-height 92 (borda 1px #333,
// raio 24; focado #303030 + anel branco de 2px por fora). Os cartoes sao
// <button>: o texto herda a fonte de botao do navegador (~13,33px/400),
// medida na captura oficial (rotulo de 174px cheios em "Connect to
// another server", faixa de glifos de 10px) — nao o corpo do html.
#define CE_LISTA_TITULO_LH   51.84f   // 48 * 1.08
#define CE_LISTA_SUB_LH      30.8f    // 22 * 1.4
#define CE_LISTA_SUB_VAO     14.0f
#define CE_LISTA_HERO_VAO    34.0f
#define CE_LISTA_CARTAO_H    92.0f
#define CE_LISTA_CARTAO_GAP  16.0f

float contaextra_lista_largura(float telaW) {
  float util = telaW - 144.0f;   // padding lateral de 72px por lado
  if (util < 0.0f) util = 0.0f;
  return util < 920.0f ? util : 920.0f;
}

float contaextra_lista_altura(int nCartoes) {
  float h = CE_LISTA_TITULO_LH + 2.0f * (CE_LISTA_SUB_VAO + CE_LISTA_SUB_LH)
          + CE_LISTA_HERO_VAO;
  if (nCartoes > 0) h += (float)nCartoes * CE_LISTA_CARTAO_H
                       + (float)(nCartoes - 1) * CE_LISTA_CARTAO_GAP;
  return h;
}

float contaextra_lista_topo(float telaH, int nCartoes) {
  float topo = (telaH - contaextra_lista_altura(nCartoes)) * 0.5f;
  return topo > 0.0f ? topo : 0.0f;
}

// Sync code (syncCodeScreen.js): hero com um subtitulo so (titulo + 14 +
// 22/1.4 + margem 34) e os mesmos 3 cartoes de 92 com gap 16 da lista.
float contaextra_sync_altura(void) {
  return CE_LISTA_TITULO_LH + CE_LISTA_SUB_VAO + CE_LISTA_SUB_LH
       + CE_LISTA_HERO_VAO
       + 3.0f * CE_LISTA_CARTAO_H + 2.0f * CE_LISTA_CARTAO_GAP;
}

float contaextra_sync_topo(float telaH) {
  float topo = (telaH - contaextra_sync_altura()) * 0.5f;
  return topo > 0.0f ? topo : 0.0f;
}

static void ceListaCartao(float x, float y, float w, int focado) {
  float bg = focado ? CE_FOCO : CE_CARD;
  float raio = 24.0f / CE_LISTA_CARTAO_H;
  gfx_cor((GfxRect){ x, y, w, CE_LISTA_CARTAO_H }, raio, bg, bg, bg, 1);
  if (focado) gfx_anel_fora((GfxRect){ x, y, w, CE_LISTA_CARTAO_H }, raio, 0.0f, 2.0f, 1, 1, 1, 1);
  else gfx_anel((GfxRect){ x, y, w, CE_LISTA_CARTAO_H }, raio, 1.0f, .2f, .2f, .2f, 1);
}

static void ceListaAcao(float x, float y, float w, const char *rot, int focado) {
  ceListaCartao(x, y, w, focado);
  { TxtLinha t = txt_linha(TXT_AJ_MINI13, rot, 255, 255, 255, 255);
    txt_desenhar_alpha(t, x + (w - t.w) * 0.5f, y + (CE_LISTA_CARTAO_H - t.h) * 0.5f, 1); }
}

static void ceVeu(void) {
  gfx_cor((GfxRect){ 0, 0, NV_TELA_W, NV_TELA_H }, 0, 0, 0, 0, .72f);
}

// Bloco CENTRADO por linha (o erro do dialogo de entrada: .auth-message tem
// text-align:center). txt_bloco alinha a esquerda; aqui cada linha quebrada
// na mesma largura e desenhada no centro — o erro oficial nao encosta na
// esquerda do painel.
static void ceBlocoCentro(TxtEstilo estilo, const char *s, int r, int g, int b,
                          float x, float y, float larg, float lh, float alpha) {
  char lin[256];
  const char *p = s;
  size_t nl = 0;
  if (!s || !s[0]) return;
  lin[0] = 0;
  while (*p) {
    size_t np = strcspn(p, " ");
    TxtLinha cand;
    if (np >= sizeof lin - 1) np = sizeof lin - 1;
    if (nl) { lin[nl++] = ' '; memcpy(lin + nl, p, np); nl += np; lin[nl] = 0; }
    else    { memcpy(lin, p, np); nl = np; lin[nl] = 0; }
    cand = txt_linha(estilo, lin, r, g, b, 255);
    if (cand.w > larg && nl > np + 1) {   // estourou com a palavra nova
      char guarda = lin[nl - np - 1];
      lin[nl - np - 1] = 0;
      { TxtLinha l = txt_linha(estilo, lin, r, g, b, 255);
        txt_desenhar_alpha(l, x + (larg - l.w) * 0.5f, y, alpha); }
      y += lh;
      lin[nl - np - 1] = guarda;
      memmove(lin, lin + nl - np, np + 1);
      nl = np;
      lin[nl] = 0;
    } else if (cand.w > larg) {            // palavra sozinha maior que a linha
      TxtLinha l = txt_linha_corta(estilo, lin, r, g, b, 255, (int)larg);
      txt_desenhar_alpha(l, x + (larg - l.w) * 0.5f, y, alpha);
      y += lh;
      nl = 0; lin[0] = 0;
    }
    p += np;
    while (*p == ' ') p++;
  }
  if (nl) {
    TxtLinha l = txt_linha(estilo, lin, r, g, b, 255);
    txt_desenhar_alpha(l, x + (larg - l.w) * 0.5f, y, alpha);
  }
}

// Dialogos settings-text-dialog (components-24/25.css): painel de 720px
// (min(720, vw-96)) com padding 48, fundo #1a1a1a, borda 2px #333, raio 32
// e gap de 32 entre os filhos; titulo 40/500 (altura de linha 48), mensagem
// 22/1.35 em rgba(255,255,255,.64) sobre o painel (173), campo de entrada
// com min-height 72 que inverte ao focar (#f5f5f5/#111), erro 18/1.35
// #ff8a80, botoes pill de 80 (rotulo 28/500 centrado; focado #f5f5f5/#111
// com escala 1.1 assentada) em grade de 2 colunas com gap 12.
#define CE_DLG_PAD    48.0f
#define CE_DLG_GAP    32.0f
#define CE_DLG_TIT_H  48.0f
#define CE_DLG_MSG_VAO 12.0f
#define CE_DLG_CAMPO_H 72.0f
#define CE_DLG_BOTAO_H 80.0f
#define CE_DLG_CARTAO_H 78.0f
#define CE_DLG_MSG_LH 29.7f    // 22 * 1.35
#define CE_DLG_ERRO_LH 24.3f   // 18 * 1.35

float contaextra_dialogo_largura(float telaW) {
  float util = telaW - 96.0f;
  if (util < 0.0f) util = 0.0f;
  return util < 720.0f ? util : 720.0f;
}

float contaextra_dialogo_altura_entrada(float msgH, float erroH) {
  float h = 2 * CE_DLG_PAD + CE_DLG_TIT_H + CE_DLG_GAP + CE_DLG_MSG_VAO + msgH
          + CE_DLG_GAP + CE_DLG_CAMPO_H + CE_DLG_GAP + CE_DLG_BOTAO_H;
  if (erroH > 0.0f) h += CE_DLG_GAP + 4.0f + erroH;
  return h;
}

float contaextra_dialogo_altura_revisao(float msgH, float avisoH) {
  return 2 * CE_DLG_PAD + CE_DLG_TIT_H + CE_DLG_GAP + CE_DLG_MSG_VAO + msgH
       + CE_DLG_GAP + CE_DLG_CARTAO_H + CE_DLG_GAP + CE_DLG_CARTAO_H
       + CE_DLG_GAP + avisoH + CE_DLG_GAP + CE_DLG_BOTAO_H;
}

// Dialogo Definir codigo (09): sem mensagem — titulo, campo e botoes.
float contaextra_dialogo_altura_sync(void) {
  return 2 * CE_DLG_PAD + CE_DLG_TIT_H + CE_DLG_GAP + CE_DLG_CAMPO_H
       + CE_DLG_GAP + CE_DLG_BOTAO_H;
}

float contaextra_dialogo_altura_oficial(float msgH) {
  return 2 * CE_DLG_PAD + CE_DLG_TIT_H + CE_DLG_GAP + CE_DLG_MSG_VAO + msgH
       + CE_DLG_GAP + CE_DLG_BOTAO_H;
}

static float ceDlgX(float *larg) {
  float w = contaextra_dialogo_largura(NV_TELA_W);
  if (larg) *larg = w;
  return (NV_TELA_W - w) * 0.5f;
}

static void cePainel(float h, float *yy) {
  float larg;
  float x = ceDlgX(&larg);
  float y = (NV_TELA_H - h) * 0.5f;
  float raio = 32.0f / (h > 1 ? h : 1);
  if (y < 0.0f) y = 0.0f;
  gfx_cor((GfxRect){ x, y, larg, h }, raio, .102f, .102f, .102f, 1);
  gfx_anel((GfxRect){ x, y, larg, h }, raio, 2, .2f, .2f, .2f, 1);
  *yy = y;
}

static void ceBotoesDialogo(float y, const char *cancelar, const char *primario, int focado, int primarioDesab) {
  float larg;
  float x0 = ceDlgX(&larg) + CE_DLG_PAD;
  float contW = larg - 2 * CE_DLG_PAD;
  float bw = (contW - 12.0f) * 0.5f, bx = x0;
  int i;
  const char *rot[2];
  rot[0] = cancelar; rot[1] = primario;
  for (i = 0; i < 2; i++) {
    int desab = primarioDesab && i == 1;
    int foc = (focado == i) && !desab;
    float alfa = desab ? 0.55f : 1.0f;
    float bg = foc ? .961f : .141f;
    int fg = foc ? 17 : 255;
    GfxRect r = { bx, y, bw, CE_DLG_BOTAO_H };
    if (foc) r = (GfxRect){ bx - bw * 0.05f, y - CE_DLG_BOTAO_H * 0.05f, bw * 1.1f, CE_DLG_BOTAO_H * 1.1f };
    gfx_cor(r, 0.5f, bg, bg, bg, alfa);
    { TxtLinha t = txt_linha(TXT_CALLOUT, rot[i], fg, fg, fg, 255);
      txt_desenhar_alpha(t, bx + (bw - t.w) * 0.5f, y + (CE_DLG_BOTAO_H - t.h) * 0.5f, alfa); }
    bx += bw + 12.0f;
  }
}

static void ceDlgTitulo(float x, float y, const char *titulo) {
  TxtLinha t = txt_linha(TXT_LOGIN_CARD, titulo, 255, 255, 255, 255);
  txt_desenhar_alpha(t, x, y, 1);
}

static void ceDlgCartaoStatus(float x, float y, float w, int losango,
                              const char *valor, const char *rotulo) {
  // settings-account-status-card: padding 16/24, raio 16, fundo
  // rgba(245,245,245,.1) sobre o painel; icone de 32px, valor 24/500 e
  // rotulo 22/500 tertiary (rgba(255,255,255,.46) sobre o cartao = 143).
  float tx = x + 24.0f + 32.0f + 16.0f;
  float tw = w - 24.0f - 32.0f - 16.0f - 24.0f;
  gfx_cor((GfxRect){ x, y, w, CE_DLG_CARTAO_H }, 16.0f / CE_DLG_CARTAO_H, .188f, .188f, .188f, 1);
  if (losango) {
    float lado = 20.0f;
    gfx_girar(0.785398f, x + 24.0f + 16.0f, y + CE_DLG_CARTAO_H * 0.5f);
    gfx_cor((GfxRect){ x + 24.0f + 16.0f - lado * 0.5f, y + CE_DLG_CARTAO_H * 0.5f - lado * 0.5f, lado, lado }, 0, .961f, .961f, .961f, 1);
    gfx_sem_girar();
  } else {
    TxtLinha ic = txt_linha(TXT_G30B, "✓", 245, 245, 245, 255);
    txt_desenhar_alpha(ic, x + 24.0f + (32.0f - ic.w) * 0.5f, y + (CE_DLG_CARTAO_H - ic.h) * 0.5f, 1);
  }
  { TxtLinha t = txt_linha_corta(TXT_V2_24, valor, 255, 255, 255, 255, (int)tw);
    txt_desenhar_alpha(t, tx, y + 16.0f, 1); }
  { TxtLinha t = txt_linha_corta(TXT_AJ_VALOR, rotulo, 143, 143, 143, 255, (int)tw);
    txt_desenhar_alpha(t, tx, y + 16.0f + 24.0f, 1); }
}

static const char *ceAvisoSeguranca(const ContaServidor *cfg) {
  int seguro = contaextra_seguro(cfg->backend);
  int pub = contaextra_publico(cfg->backend);
  if (!seguro && pub) return i18n("Este servidor usa um hostname público e HTTP sem criptografia. Credenciais e dados sincronizados podem ser expostos durante a transmissão.");
  if (!seguro) return i18n("Este servidor está em uma rede privada, mas o tráfego HTTP não é criptografado. Outros dispositivos na rede podem conseguir lê-lo.");
  if (pub) return i18n("Este servidor usa um hostname público. O app não pode verificar quem o possui ou opera.");
  return i18n("Este parece ser um servidor de rede privada, mas o app ainda não pode verificar quem o controla.");
}

static void ceDesenharServidor(void) {
  int custom = contaextra_personalizado();
  int nCartoes = custom ? 3 : 2;
  float larg = contaextra_lista_largura(NV_TELA_W);
  float x = (NV_TELA_W - larg) * 0.5f;
  float heroW = larg < 760.0f ? larg : 760.0f;
  float heroX = (NV_TELA_W - heroW) * 0.5f;
  float y = contaextra_lista_topo(NV_TELA_H, nCartoes);
  { TxtLinha t = txt_linha(TXT_TITULO3, i18n("Conectar a servidor personalizado"), 255, 255, 255, 255);
    txt_desenhar_alpha(t, heroX + (heroW - t.w) * 0.5f, y, 1); }
  y += CE_LISTA_TITULO_LH + CE_LISTA_SUB_VAO;
  { TxtLinha t = txt_linha_corta(TXT_CAPTION, custom ? i18n("Conectado a um servidor auto-hospedado") : i18n("Utilizando o servidor oficial do Nuvio"), 179, 179, 179, 255, (int)heroW);
    txt_desenhar_alpha(t, heroX + (heroW - t.w) * 0.5f, y, 1); }
  y += CE_LISTA_SUB_LH + CE_LISTA_SUB_VAO;
  { TxtLinha t = txt_linha_corta(TXT_CAPTION, nuvem_url(), 179, 179, 179, 255, (int)heroW);
    txt_desenhar_alpha(t, heroX + (heroW - t.w) * 0.5f, y, 1); }
  y += CE_LISTA_SUB_LH + CE_LISTA_HERO_VAO;
  ceListaAcao(x, y, larg, custom ? i18n("Conectar a outro servidor") : i18n("Conectar a servidor personalizado"), ceFoco == 0 && ceModo == CE_LISTA); y += CE_LISTA_CARTAO_H + CE_LISTA_CARTAO_GAP;
  if (custom) {
    ceListaAcao(x, y, larg, i18n("Usar servidor oficial"), ceFoco == 1 && ceModo == CE_LISTA); y += CE_LISTA_CARTAO_H + CE_LISTA_CARTAO_GAP;
  }
  ceListaAcao(x, y, larg, i18n("Voltar"), ceFoco == (custom ? 2 : 1) && ceModo == CE_LISTA);
  if (ceModo == CE_LISTA) return;
  if (ceModo == CE_ENTRADA) {
    float larg, py, contW, msgH, erroH, H, fy;
    const char *msg = i18n("Digite a URL do Backend fornecida pelo administrador do servidor.");
    float x = ceDlgX(&larg);
    contW = larg - 2 * CE_DLG_PAD;
    msgH = txt_bloco(TXT_CAPTION, msg, 173, 173, 173, 0, 0, contW, CE_DLG_MSG_LH, 0, 0);
    erroH = ceErroTxt[0] ? txt_bloco(TXT_AJ_ESTADO, ceErroTxt, 255, 138, 128, 0, 0, contW, CE_DLG_ERRO_LH, 0, 0) : 0;
    H = contaextra_dialogo_altura_entrada(msgH, erroH);
    ceVeu();
    cePainel(H, &py);
    ceDlgTitulo(x + CE_DLG_PAD, py + CE_DLG_PAD, i18n("Conectar a servidor personalizado"));
    txt_bloco_corta(TXT_CAPTION, msg, 173, 173, 173,
                    x + CE_DLG_PAD, py + CE_DLG_PAD + CE_DLG_TIT_H + CE_DLG_GAP + CE_DLG_MSG_VAO,
                    contW, CE_DLG_MSG_LH, 1, 0);
    fy = py + CE_DLG_PAD + CE_DLG_TIT_H + CE_DLG_GAP + CE_DLG_MSG_VAO + msgH + CE_DLG_GAP;
    { int focado = ceFoco == 0;
      float bg = focado ? .961f : .063f;
      float borda = focado ? .961f : .2f;
      int fg = focado ? 17 : 255;
      TxtLinha t;
      gfx_cor((GfxRect){ x + CE_DLG_PAD, fy, contW, CE_DLG_CAMPO_H }, 20.0f / CE_DLG_CAMPO_H, bg, bg, bg, 1);
      gfx_anel((GfxRect){ x + CE_DLG_PAD, fy, contW, CE_DLG_CAMPO_H }, 20.0f / CE_DLG_CAMPO_H, 2, borda, borda, borda, 1);
      // Placeholder oficial do campo (serverConnectionScreen.js:205-206):
      // "https://backend.example.com" em cinza ate digitar.
      { const char *mostra = ceEntrada[0] ? ceEntrada : i18n("https://backend.example.com");
        int tom = ceEntrada[0] ? fg : (focado ? 17 : 128);
        t = txt_linha_corta(TXT_V2_26, mostra, tom, tom, tom, 255, (int)contW - 44);
        txt_desenhar_alpha(t, x + CE_DLG_PAD + 22.0f, fy + (CE_DLG_CAMPO_H - t.h) * 0.5f, 1); } }
    if (ceErroTxt[0])
      ceBlocoCentro(TXT_AJ_ESTADO, ceErroTxt, 255, 138, 128,
                    x + CE_DLG_PAD, fy + CE_DLG_CAMPO_H + CE_DLG_GAP + 4.0f,
                    contW, CE_DLG_ERRO_LH, 1);
    ceBotoesDialogo(py + H - CE_DLG_PAD - CE_DLG_BOTAO_H, i18n("Cancelar"),
                    contaextra_descobrindo() ? i18n("Verificando…") : i18n("Verificar servidor"),
                    ceFoco - 1, contaextra_descobrindo());
  } else if (ceModo == CE_REVISAO) {
    float larg, py, contW, msgH, avisoH, corpoH, credH, H, cy;
    const char *msg = i18n("O documento de descoberta é válido. A conexão encerrará sua sessão no servidor atual e reiniciará o app. Confirme que este é um servidor que você possui ou confia.");
    const char *aviso = ceAvisoSeguranca(&ceDescoberto);
    const char *cred = i18n("O operador do servidor pode receber suas credenciais de conta e acessar os dados que você sincronizar através deste servidor.");
    char caps[128];
    float x = ceDlgX(&larg);
    contW = larg - 2 * CE_DLG_PAD;
    caps[0] = 0;
    if (ceDescoberto.capEmail) snprintf(caps, sizeof caps, "%s", i18n("E-mail e senha"));
    if (ceDescoberto.capTv) {
      if (caps[0]) strncat(caps, " / ", sizeof caps - strlen(caps) - 1);
      strncat(caps, i18n("Login por TV/QR"), sizeof caps - strlen(caps) - 1);
    }
    msgH = txt_bloco(TXT_CAPTION, msg, 173, 173, 173, 0, 0, contW, CE_DLG_MSG_LH, 0, 0);
    corpoH = txt_bloco(TXT_AJ_ESTADO, aviso, 179, 179, 179, 0, 0, contW - 36.0f, CE_DLG_ERRO_LH, 0, 0);
    credH = txt_bloco(TXT_AJ_ESTADO, cred, 179, 179, 179, 0, 0, contW - 36.0f, CE_DLG_ERRO_LH, 0, 0);
    avisoH = 16.0f + 24.0f + 8.0f + corpoH + 8.0f + credH + 16.0f;
    H = contaextra_dialogo_altura_revisao(msgH, avisoH);
    ceVeu();
    cePainel(H, &py);
    ceDlgTitulo(x + CE_DLG_PAD, py + CE_DLG_PAD, i18n("Revisar servidor personalizado"));
    cy = py + CE_DLG_PAD + CE_DLG_TIT_H + CE_DLG_GAP + CE_DLG_MSG_VAO;
    txt_bloco_corta(TXT_CAPTION, msg, 173, 173, 173, x + CE_DLG_PAD, cy, contW, CE_DLG_MSG_LH, 1, 0);
    cy += msgH + CE_DLG_GAP;
    ceDlgCartaoStatus(x + CE_DLG_PAD, cy, contW, 0, ceDescoberto.backend, i18n("Backend descoberto"));
    cy += CE_DLG_CARTAO_H + CE_DLG_GAP;
    ceDlgCartaoStatus(x + CE_DLG_PAD, cy, contW, 1, i18n("Chave publicável descoberta automaticamente"), caps);
    cy += CE_DLG_CARTAO_H + CE_DLG_GAP;
    // server-security-warning: caixa com borda rgba(255,183,77,.45) e fundo
    // rgba(255,152,0,.12) sobre o painel, padding 16/18, gap 8, titulo
    // 20 bold #ffcc80 e corpo 18/1.35 #b3b3b3.
    gfx_cor((GfxRect){ x + CE_DLG_PAD, cy, contW, avisoH }, 16.0f / avisoH, .208f, .161f, .09f, 1);
    gfx_anel((GfxRect){ x + CE_DLG_PAD, cy, contW, avisoH }, 16.0f / avisoH, 1.0f, .506f, .38f, .192f, 1);
    { TxtLinha t = txt_linha_corta(TXT_G20B, i18n("Conecte-se apenas a servidores confiáveis"), 255, 204, 128, 255, (int)contW - 36);
      txt_desenhar_alpha(t, x + CE_DLG_PAD + 18.0f, cy + 16.0f, 1); }
    txt_bloco_corta(TXT_AJ_ESTADO, aviso, 179, 179, 179,
                    x + CE_DLG_PAD + 18.0f, cy + 16.0f + 24.0f + 8.0f, contW - 36.0f, CE_DLG_ERRO_LH, 1, 0);
    txt_bloco_corta(TXT_AJ_ESTADO, cred, 179, 179, 179,
                    x + CE_DLG_PAD + 18.0f, cy + 16.0f + 24.0f + 8.0f + corpoH + 8.0f, contW - 36.0f, CE_DLG_ERRO_LH, 1, 0);
    ceBotoesDialogo(py + H - CE_DLG_PAD - CE_DLG_BOTAO_H, i18n("Cancelar"), i18n("Confio neste servidor"), ceFoco, 0);
  } else if (ceModo == CE_OFICIAL) {
    float larg, py, contW, msgH, H;
    const char *msg = i18n("Você será desconectado do servidor personalizado e o app será reiniciado com o serviço oficial.");
    float x = ceDlgX(&larg);
    contW = larg - 2 * CE_DLG_PAD;
    msgH = txt_bloco(TXT_CAPTION, msg, 173, 173, 173, 0, 0, contW, CE_DLG_MSG_LH, 0, 0);
    H = contaextra_dialogo_altura_oficial(msgH);
    ceVeu();
    cePainel(H, &py);
    ceDlgTitulo(x + CE_DLG_PAD, py + CE_DLG_PAD, i18n("Usar servidor oficial?"));
    txt_bloco_corta(TXT_CAPTION, msg, 173, 173, 173,
                    x + CE_DLG_PAD, py + CE_DLG_PAD + CE_DLG_TIT_H + CE_DLG_GAP + CE_DLG_MSG_VAO,
                    contW, CE_DLG_MSG_LH, 1, 0);
    ceBotoesDialogo(py + H - CE_DLG_PAD - CE_DLG_BOTAO_H, i18n("Cancelar"), i18n("Usar servidor oficial"), ceFoco, 0);
  }
}

// A tela do codigo de sincronia e o MESMO .auth-simple-shell da lista de
// servidores (syncCodeScreen.js:26-36, components-02.css:82-143): hero com
// UM subtitulo (titulo 48/1.08 + 14 + 22/1.4 + margem 34) e os tres cartoes
// de 92px com gap 16 na largura min(920px, 100%). Os cartoes sao <div>s (nao
// <button> como os da lista): o rotulo herda a fonte do html (22px/400,
// clamp(18px,1.18vw,24px) = 22,66px a 1920) alinhado a esquerda no padding
// 22/26 — nao o tratamento centrado de 13px dos botoes da lista.
static void ceDesenharSync(void) {
  float larg = contaextra_lista_largura(NV_TELA_W);
  float x = (NV_TELA_W - larg) * 0.5f;
  float heroW = larg < 760.0f ? larg : 760.0f;
  float heroX = (NV_TELA_W - heroW) * 0.5f;
  float y = contaextra_sync_topo(NV_TELA_H);
  const char *cod = syncode_codigo();
  char atual[600];
  int i;
  static const char *rotulos[3];
  { TxtLinha t = txt_linha(TXT_TITULO3, i18n("Código de Sincronia"), 255, 255, 255, 255);
    txt_desenhar_alpha(t, heroX + (heroW - t.w) * 0.5f, y, 1); }
  y += CE_LISTA_TITULO_LH + CE_LISTA_SUB_VAO;
  snprintf(atual, sizeof atual, i18n("Código atual: %s"), cod[0] ? cod : i18n("(vazio)"));
  { TxtLinha t = txt_linha_corta(TXT_CAPTION, atual, 179, 179, 179, 255, (int)heroW);
    txt_desenhar_alpha(t, heroX + (heroW - t.w) * 0.5f, y, 1); }
  y += CE_LISTA_SUB_LH + CE_LISTA_HERO_VAO;
  rotulos[0] = i18n("Definir código");
  rotulos[1] = i18n("Limpar código");
  rotulos[2] = i18n("Voltar");
  for (i = 0; i < 3; i++) {
    ceListaCartao(x, y, larg, ceFoco == i);
    { TxtLinha t = txt_linha_corta(TXT_CAPTION, rotulos[i], 255, 255, 255, 255,
                                   (int)(larg - 52.0f));
      txt_desenhar_alpha(t, x + 26.0f, y + 22.0f, 1); }
    y += CE_LISTA_CARTAO_H + CE_LISTA_CARTAO_GAP;
  }
}

// Dialogo Definir codigo (syncCodeScreen.js): settings-text-dialog de 720
// com titulo do prompt, campo unico (sem placeholder) e botoes Salvar|
// Cancelar NESSA ordem do DOM (diferente da entrada do servidor).
static void ceDesenharSyncDialogo(void) {
  float larg, py, contW, H, fy;
  float x = ceDlgX(&larg);
  contW = larg - 2 * CE_DLG_PAD;
  H = contaextra_dialogo_altura_sync();
  ceVeu();
  cePainel(H, &py);
  ceDlgTitulo(x + CE_DLG_PAD, py + CE_DLG_PAD, i18n("Insira o código de sincronização"));
  fy = py + CE_DLG_PAD + CE_DLG_TIT_H + CE_DLG_GAP;
  { int focado = ceFoco == 0;
    float bg = focado ? .961f : .063f;
    float borda = focado ? .961f : .2f;
    int fg = focado ? 17 : 255;
    gfx_cor((GfxRect){ x + CE_DLG_PAD, fy, contW, CE_DLG_CAMPO_H }, 20.0f / CE_DLG_CAMPO_H, bg, bg, bg, 1);
    gfx_anel((GfxRect){ x + CE_DLG_PAD, fy, contW, CE_DLG_CAMPO_H }, 20.0f / CE_DLG_CAMPO_H, 2, borda, borda, borda, 1);
    if (ceSyncEntrada[0]) {
      TxtLinha t = txt_linha_corta(TXT_V2_26, ceSyncEntrada, fg, fg, fg, 255, (int)contW - 44);
      txt_desenhar_alpha(t, x + CE_DLG_PAD + 22.0f, fy + (CE_DLG_CAMPO_H - t.h) * 0.5f, 1); } }
  // ceBotoesDialogo desenha (esquerda, direita, foco-1): aqui Salvar|Cancelar.
  ceBotoesDialogo(py + H - CE_DLG_PAD - CE_DLG_BOTAO_H, i18n("Salvar"), i18n("Cancelar"),
                  ceFoco - 1, 0);
}

#ifdef NV_SHOT_HOOKS
// Capturas (tests/login_shot.c): semeia modo/entrada/erro/revisao sem a
// descoberta de rede. tela 0 servidor; modo = CE_* do arquivo.
void contaextra_shot_cena(int modo, const char *entrada, const char *erroTxt,
                          const char *backend, int capEmail, int capTv, int capParty,
                          int foco) {
  ceModo = modo;
  ceFoco = foco;
  snprintf(ceEntrada, sizeof ceEntrada, "%s", entrada ? entrada : "");
  snprintf(ceErroTxt, sizeof ceErroTxt, "%s", erroTxt ? erroTxt : "");
  memset(&ceDescoberto, 0, sizeof ceDescoberto);
  snprintf(ceDescoberto.backend, sizeof ceDescoberto.backend, "%s", backend ? backend : "");
  ceDescoberto.capEmail = capEmail;
  ceDescoberto.capTv = capTv;
  ceDescoberto.capParty = capParty;
}
#endif

void contaextra_desenhar(Uint32 agora) {
  if (!ceAberto) return;
  contaextra_atualizar(0, agora);
  gfx_cor((GfxRect){ 0, 0, NV_TELA_W, NV_TELA_H }, 0, CE_FUNDO, CE_FUNDO, CE_FUNDO, 1);
  if (ceTela == 1) {
    ceDesenharSync();
    if (ceModo == CE_SYNC) ceDesenharSyncDialogo();
  } else ceDesenharServidor();
  if (teclado_aberto()) teclado_desenhar(agora);
}
#endif
