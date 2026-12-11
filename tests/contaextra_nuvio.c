// CHECKPOINTS 08/09 — servidor personalizado (serverDiscovery.js) e codigo
// de sincronia (syncCodeScreen.js): normalizacao de URL, hosts privados,
// parse do documento de descoberta com cada erro oficial, descoberta
// assincrona (duble de rede), persistencia + troca de servidor/sessao, e as
// duas telas (lista/entrada/revisao/oficial e o codigo) sobre dublês de
// teclado/desenho, no padrao do pluginsrota_nuvio.c.
#define _GNU_SOURCE 1
#define NV_TPK_NUVIO_HOME 1
#include "../src/contaextra.c"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

// ---- dados em memoria ------------------------------------------------------
static char arqNomes[4][64], arqCorpos[4][2800];
static int arqN;
static int arqBusca(const char *nome) {
  int i;
  for (i = 0; i < arqN; i++) if (!strcmp(arqNomes[i], nome)) return i;
  return -1;
}
int dados_gravar(const char *nome, const char *conteudo) {
  int i = arqBusca(nome);
  if (i < 0 && arqN < 4) { i = arqN++; snprintf(arqNomes[i], 64, "%s", nome); }
  if (i < 0) return 0;
  snprintf(arqCorpos[i], sizeof arqCorpos[i], "%s", conteudo);
  return 1;
}
char *dados_ler(const char *nome) {
  int i = arqBusca(nome);
  if (i < 0) return NULL;
  return strdup(arqCorpos[i]);
}
int dados_apagar(const char *nome) {
  int i = arqBusca(nome);
  if (i >= 0) arqCorpos[i][0] = 0;
  return 1;
}

// ---- nuvem/sessao capturados ----------------------------------------------
static char nuvemUrl[300] = "https://api.nuvio.tv";
static char nuvemAnon[1200] = "anon-oficial", nuvemBase[300] = "https://api.nuvio.tv/tv-login";
static int definirCalls, restaurarCalls, sairCalls;
static char defUrl[300], defAnon[1200], defBase[300];
const char *nuvem_url(void) { return nuvemUrl; }
const char *nuvem_servidor_padrao(void) { return "https://api.nuvio.tv"; }
void nuvem_definir_servidor(const char *u, const char *a, const char *b) {
  definirCalls++;
  snprintf(defUrl, sizeof defUrl, "%s", u ? u : "");
  snprintf(defAnon, sizeof defAnon, "%s", a ? a : "");
  snprintf(defBase, sizeof defBase, "%s", b ? b : "");
  snprintf(nuvemUrl, sizeof nuvemUrl, "%s", defUrl);
}
void nuvem_restaurar_padrao(void) {
  restaurarCalls++;
  snprintf(nuvemUrl, sizeof nuvemUrl, "https://api.nuvio.tv");
}
void sessao_sair(void) { sairCalls++; }

// ---- rede dublê -------------------------------------------------------------
static const char *DOC_BOM =
  "{\"version\":1,\"service\":\"nuvio\",\"self_hosted\":true,"
  "\"backend_url\":\"https://bom.example.com/\",\"publishable_key\":\"pk-test\","
  "\"capabilities\":{\"email_password_auth\":true,\"tv_login\":true,\"watch_party\":false}}";
char *rede_baixar(const char *url, int segundos) {
  (void)segundos;
  if (strstr(url, "bom.example")) return strdup(DOC_BOM);
  if (strstr(url, "quebrado.example")) return strdup("isto nao e json");
  return NULL;
}

// ---- teclado/desenho --------------------------------------------------------
static int kbAberto, kbResultado;
static char kbTexto[600];
void teclado_contexto(const char *t) { (void)t; }
void teclado_abrir_com(const char *titulo, const char *dica, int max, const char *alfabeto, const char *inicial) {
  (void)titulo; (void)dica; (void)max; (void)alfabeto;
  kbAberto = 1;
  snprintf(kbTexto, sizeof kbTexto, "%s", inicial ? inicial : "");
}
void teclado_tipo(int t) { (void)t; }
int teclado_aberto(void) { return kbAberto; }
void teclado_evento(const SDL_Event *e) { (void)e; }
int teclado_resultado(void) { int r = kbResultado; kbResultado = 0; return r; }
const char *teclado_texto(void) { return kbTexto; }
void teclado_atualizar(float dt, Uint32 agora) { (void)dt; (void)agora; }
void teclado_desenhar(Uint32 agora) { (void)agora; }
void gfx_cor(GfxRect r, float round, float red, float green, float blue, float a) {
  (void)r; (void)round; (void)red; (void)green; (void)blue; (void)a;
}
void gfx_anel(GfxRect r, float round, float width, float red, float green, float blue, float a) {
  (void)r; (void)round; (void)width; (void)red; (void)green; (void)blue; (void)a;
}
void gfx_anel_fora(GfxRect r, float round, float folga, float width, float red, float green, float blue, float a) {
  (void)r; (void)round; (void)folga; (void)width; (void)red; (void)green; (void)blue; (void)a;
}
TxtLinha txt_linha(TxtEstilo s, const char *t, int r, int g, int b, int a) {
  TxtLinha x; memset(&x, 0, sizeof x);
  (void)s; (void)t; (void)r; (void)g; (void)b; (void)a;
  return x;
}
TxtLinha txt_linha_corta(TxtEstilo s, const char *t, int r, int g, int b, int a, float maxw) {
  (void)maxw;
  return txt_linha(s, t, r, g, b, a);
}
float txt_bloco(TxtEstilo s, const char *t, int r, int g, int b, float x, float y, float larg, float leading, float alpha, int maxLinhas) {
  (void)s; (void)t; (void)r; (void)g; (void)b; (void)x; (void)y; (void)larg; (void)leading; (void)alpha; (void)maxLinhas;
  return 32;
}
void gfx_girar(float rad, float cx, float cy) { (void)rad; (void)cx; (void)cy; }
void gfx_sem_girar(void) {}
float txt_bloco_corta(TxtEstilo s, const char *t, int r, int g, int b, float x, float y, float larg, float leading, float alpha, int maxLinhas) {
  (void)s; (void)t; (void)r; (void)g; (void)b; (void)x; (void)y; (void)larg; (void)leading; (void)alpha; (void)maxLinhas;
  return 32;
}
void txt_desenhar_alpha(TxtLinha t, float x, float y, float a) { (void)t; (void)x; (void)y; (void)a; }
const char *i18n(const char *s) { return s; }

static void tecla(SDL_Keycode k) {
  SDL_Event e;
  memset(&e, 0, sizeof e);
  e.type = SDL_KEYDOWN;
  e.key.keysym.sym = k;
  contaextra_evento(&e);
}
static void esperarModo(int modo) {
  int i;
  for (i = 0; i < 300 && contaextra_modo() != modo; i++) {
    contaextra_atualizar(.016f, 0);
    usleep(5000);
  }
  assert(contaextra_modo() == modo);
}
static void esperarResultado(int esperado) {
  ContaServidor cfg;
  int erro = 0, r = 0, i;
  for (i = 0; i < 300; i++) {
    r = contaextra_resultado(&cfg, &erro);
    if (r != 0) break;
    usleep(5000);
  }
  assert(r == esperado);
}

int main(void) {
  char url[600];
  ContaServidor cfg;
  int erro = 0;

  // ---- URLs puras (serverDiscovery/serverConfiguration) -------------------
  assert(contaextra_url_valida("https://meu.tv"));
  assert(contaextra_url_valida("http://192.168.1.10:3210/base"));
  assert(!contaextra_url_valida("ftp://meu.tv"));
  assert(!contaextra_url_valida("https://user:pass@meu.tv"));
  assert(!contaextra_url_valida("https://meu.tv/p?x=1"));
  assert(!contaextra_url_valida("meu.tv"));
  assert(!contaextra_url_valida(""));
  assert(contaextra_url_descoberta("meu.tv", url, sizeof url));
  assert(!strcmp(url, "https://meu.tv/.well-known/nuvio"));
  assert(contaextra_url_descoberta("https://meu.tv/.well-known/nuvio/", url, sizeof url));
  assert(!strcmp(url, "https://meu.tv/.well-known/nuvio"));
  assert(contaextra_url_descoberta("http://h/base/", url, sizeof url));
  assert(!strcmp(url, "http://h/base/.well-known/nuvio"));
  assert(!contaextra_url_descoberta("", url, sizeof url));
  assert(contaextra_privado("192.168.1.5") && contaextra_privado("https://10.0.0.2:8080"));
  assert(contaextra_privado("172.20.1.1") && !contaextra_privado("172.32.1.1"));
  assert(!contaextra_privado("8.8.8.8") && contaextra_privado("localhost"));
  assert(contaextra_seguro("https://x.tv") && !contaextra_seguro("http://x.tv"));
  assert(contaextra_publico("https://8.8.8.8") && !contaextra_publico("https://192.168.1.5"));
  assert(contaextra_mesmo("https://API.nuvio.tv/", "https://api.nuvio.tv:443"));
  assert(!contaextra_mesmo("https://api.nuvio.tv", "https://api.nuvio.tv:8443"));

  // ---- Documento de descoberta: cada erro oficial --------------------------
  assert(contaextra_analisar(DOC_BOM, "https://bom.example/.well-known/nuvio", &cfg) == CONTA_OK);
  assert(!strcmp(cfg.backend, "https://bom.example.com"));
  assert(!strcmp(cfg.chave, "pk-test") && cfg.capEmail && cfg.capTv && !cfg.capParty);
  assert(contaextra_analisar("{\"version\":2,\"service\":\"nuvio\"}", "", &cfg) == CONTA_ERRO_VERSAO);
  assert(contaextra_analisar("{\"version\":1,\"service\":\"outro\"}", "", &cfg) == CONTA_ERRO_SERVICO);
  assert(contaextra_analisar("{\"version\":1,\"service\":\"nuvio\",\"self_hosted\":false}", "", &cfg) == CONTA_ERRO_NAOSELF);
  assert(contaextra_analisar("{\"version\":1,\"service\":\"nuvio\",\"self_hosted\":true,\"backend_url\":\"\",\"publishable_key\":\"k\",\"capabilities\":{\"tv_login\":true}}", "", &cfg) == CONTA_ERRO_CONFIG);
  assert(contaextra_analisar("{\"version\":1,\"service\":\"nuvio\",\"self_hosted\":true,\"backend_url\":\"https://x.tv\",\"capabilities\":{\"tv_login\":true}}", "", &cfg) == CONTA_ERRO_CONFIG);
  assert(contaextra_analisar("{\"version\":1,\"service\":\"nuvio\",\"self_hosted\":true,\"backend_url\":\"https://x.tv\",\"publishable_key\":\"k\",\"capabilities\":{}}", "", &cfg) == CONTA_ERRO_AUTH);
  assert(contaextra_analisar("nao e json", "", &cfg) == CONTA_ERRO_DOC);
  {
    char *grande = malloc(70000);
    memset(grande, '{', 69999);
    grande[69999] = 0;
    assert(contaextra_analisar(grande, "", &cfg) == CONTA_ERRO_GRANDE);
    free(grande);
  }

  // ---- Descoberta assincrona ----------------------------------------------
  contaextra_descobrir("https://api.nuvio.tv");
  esperarResultado(-1);
  assert(contaextra_resultado(&cfg, &erro) == -1 && erro == CONTA_ERRO_OFICIAL);
  contaextra_descobrir("");
  assert(contaextra_resultado(&cfg, &erro) == -1 && erro == CONTA_ERRO_URL);
  contaextra_descobrir("bom.example");
  esperarResultado(1);
  assert(contaextra_resultado(&cfg, &erro) == 1 && !strcmp(cfg.backend, "https://bom.example.com"));
  contaextra_descobrir("https://nada.example");
  esperarResultado(-1);
  assert(contaextra_resultado(&cfg, &erro) == -1 && erro == CONTA_ERRO_CONEXAO);

  // ---- Aplicar / oficial / persistencia ------------------------------------
  contaextra_aplicar(&cfg);
  assert(contaextra_personalizado());
  assert(definirCalls == 1 && !strcmp(defUrl, "https://bom.example.com"));
  assert(!strcmp(defBase, "https://bom.example.com/tv-login"));
  assert(sairCalls == 1);
  assert(arqBusca("servidorcfg.txt") >= 0);
  assert(strstr(arqCorpos[arqBusca("servidorcfg.txt")], "backend\thttps://bom.example.com") != NULL);
  // Reaplicar o salvo (arranque) a partir do arquivo:
  cfgCarregado = 0; cfgCustom = 0;
  snprintf(nuvemUrl, sizeof nuvemUrl, "https://api.nuvio.tv");
  contaextra_aplicar_salvo();
  assert(contaextra_personalizado() && definirCalls == 2);
  contaextra_usar_oficial();
  assert(!contaextra_personalizado() && restaurarCalls == 1 && sairCalls == 2);
  assert(arqCorpos[arqBusca("servidorcfg.txt")][0] == 0);

  // ---- Codigo de sincronia (09) --------------------------------------------
  assert(!strcmp(syncode_codigo(), ""));
  syncode_definir("  ABC-123  ");
  assert(!strcmp(syncode_codigo(), "ABC-123"));
  syncode_limpar();
  assert(!strcmp(syncode_codigo(), ""));

  // ---- Lista auth-simple (08): actions de 920px e pilha centrada ----------
  // components-02.css: hero 48/1.08 + 2 subtitulos 22/1.4 (margem 14) +
  // margem do hero 34 + cartoes de 92 com gap 16 (2 cartoes: 375,44;
  // 3: 483,44), topo centrado em 1080.
  assert(contaextra_lista_largura(1920.0f) == 920.0f);
  assert(contaextra_lista_largura(1000.0f) == 856.0f);
  assert(contaextra_lista_largura(100.0f) == 0.0f);
  assert(contaextra_lista_altura(2) > 375.43f && contaextra_lista_altura(2) < 375.45f);
  assert(contaextra_lista_altura(3) > 483.43f && contaextra_lista_altura(3) < 483.45f);
  assert(contaextra_lista_topo(1080.0f, 2) > 352.27f && contaextra_lista_topo(1080.0f, 2) < 352.29f);
  assert(contaextra_lista_topo(1080.0f, 3) > 298.27f && contaextra_lista_topo(1080.0f, 3) < 298.29f);
  // Sync code (09): hero com um subtitulo so — 438,64 de altura, topo 320,68.
  assert(contaextra_sync_altura() > 438.63f && contaextra_sync_altura() < 438.65f);
  assert(contaextra_sync_topo(1080.0f) > 320.67f && contaextra_sync_topo(1080.0f) < 320.69f);
  // Dialogos settings-text-dialog: largura de 720 e alturas por filho.
  assert(contaextra_dialogo_largura(1920.0f) == 720.0f);
  assert(contaextra_dialogo_largura(700.0f) == 604.0f);
  assert(contaextra_dialogo_largura(80.0f) == 0.0f);
  assert(contaextra_dialogo_altura_entrada(59.4f, 0) == 463.4f);
  assert(contaextra_dialogo_altura_entrada(59.4f, 48.6f) == 548.0f);
  assert(contaextra_dialogo_altura_revisao(89.1f, 169.2f) == 810.3f);
  assert(contaextra_dialogo_altura_oficial(59.4f) == 359.4f);

  // ---- Tela do servidor: lista -> entrada (teclado/IME) -> revisao ---------
  assert(contaextra_abrir(0) && contaextra_modo() == CE_LISTA && contaextra_foco() == 0);
  assert(!contaextra_personalizado());
  tecla(SDLK_RETURN);
  assert(contaextra_modo() == CE_ENTRADA);
  tecla(SDLK_RETURN);                       // foco inicial no campo
  assert(kbAberto);
  kbAberto = 0;
  snprintf(kbTexto, sizeof kbTexto, "bom.example");
  kbResultado = TECLADO_PRONTO;
  contaextra_atualizar(.016f, 0);           // IME Done dispara a verificacao
  esperarModo(CE_REVISAO);
  assert(contaextra_foco() == 0);           // padrao oficial: Cancelar
  contaextra_desenhar(0);
  tecla(SDLK_AC_BACK);                      // Back volta a lista, nao fecha
  assert(contaextra_aberto() && contaextra_modo() == CE_LISTA);
  // De novo ate a revisao e confiar: reentrar no input repovoe a URL ativa
  // (discoveryInputValue oficial), entao digita de novo pelo teclado.
  tecla(SDLK_RETURN);
  assert(contaextra_modo() == CE_ENTRADA);
  tecla(SDLK_RETURN);
  assert(kbAberto);
  kbAberto = 0;
  snprintf(kbTexto, sizeof kbTexto, "bom.example");
  kbResultado = TECLADO_PRONTO;
  contaextra_atualizar(.016f, 0);
  esperarModo(CE_REVISAO);
  tecla(SDLK_RIGHT);
  assert(contaextra_foco() == 1);
  tecla(SDLK_RETURN);
  assert(!contaextra_aberto() && contaextra_personalizado());

  // ---- Revisao oficial e fechar --------------------------------------------
  assert(contaextra_abrir(0));
  contaextra_ir_oficial();
  assert(contaextra_modo() == CE_OFICIAL);
  contaextra_desenhar(0);
  tecla(SDLK_AC_BACK);
  assert(contaextra_modo() == CE_LISTA && contaextra_aberto());
  tecla(SDLK_AC_BACK);
  assert(!contaextra_aberto());
  contaextra_usar_oficial();

  // ---- Tela syncCode ---------------------------------------------------------
  // Definir abre o dialogo oficial (campo/Salvar/Cancelar): o teclado
  // alimenta o rascunho; so Salvar grava (aparado).
  assert(contaextra_dialogo_altura_sync() == 360.0f);
  assert(contaextra_abrir(1) && contaextra_tela() == 1);
  tecla(SDLK_RETURN);
  assert(contaextra_modo() == CE_SYNC && contaextra_foco() == 0);
  assert(!kbAberto);
  tecla(SDLK_RETURN);                       // OK no campo abre o teclado
  assert(kbAberto);
  kbAberto = 0;
  snprintf(kbTexto, sizeof kbTexto, " XYZ9 ");
  kbResultado = TECLADO_PRONTO;
  contaextra_atualizar(.016f, 0);
  assert(contaextra_modo() == CE_SYNC);
  assert(!strcmp(syncode_codigo(), ""));    // rascunho, ainda nao gravado
  contaextra_desenhar(0);
  tecla(SDLK_DOWN);                         // Salvar
  tecla(SDLK_RETURN);
  assert(contaextra_modo() == CE_LISTA && contaextra_foco() == 0);
  assert(!strcmp(syncode_codigo(), "XYZ9"));
  // Cancelar descarta sem tocar no codigo salvo; Back no dialogo volta a
  // lista sem fechar a tela.
  tecla(SDLK_RETURN);
  assert(contaextra_modo() == CE_SYNC);
  tecla(SDLK_DOWN); tecla(SDLK_DOWN);       // Cancelar
  tecla(SDLK_RETURN);
  assert(contaextra_modo() == CE_LISTA && !strcmp(syncode_codigo(), "XYZ9"));
  tecla(SDLK_RETURN);
  assert(contaextra_modo() == CE_SYNC);
  tecla(SDLK_AC_BACK);
  assert(contaextra_aberto() && contaextra_modo() == CE_LISTA);
  // Limpar e Voltar da lista.
  tecla(SDLK_DOWN);
  tecla(SDLK_RETURN);
  assert(!strcmp(syncode_codigo(), ""));
  tecla(SDLK_AC_BACK);
  assert(!contaextra_aberto());

  printf("contaextra official: ok\n");
  return 0;
}
