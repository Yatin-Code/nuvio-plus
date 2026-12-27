// Offline parity test for Nuvio Plus 1.8.2 AG-5 slice (plugins + updater).
// Compiled twice by tests/plug182_parity.sh:
//   -DTEST_PLUGINS     (includes ../src/plugins.c)
//   -DTEST_ATUALIZACAO (includes ../src/atualizacao.c)
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#if defined(TEST_PLUGINS)
#include "../src/plugins.c"

static int mockFetchCalls;
static int mockLastNoCache;
static const char *mockLastAccept;
static const char *mockRespBody;
static int mockRespStatus = 200;
static int mockCachedManifestOk;
static const char *mockCachedManifestJson;
static pthread_mutex_t fetchLock = PTHREAD_MUTEX_INITIALIZER;
static char mockTipoPorId[8][32];
static char mockIdsVistos[8][32];
static int mockNExec;

unsigned plugrede_capacidades(void) { return PR_CAP_REDE; }
int plugrede_pedir(const RedePedido *q, RedeResposta *r) {
  int i;
  memset(r, 0, sizeof *r);
  pthread_mutex_lock(&fetchLock);
  mockFetchCalls++;
  mockLastNoCache = 0;
  mockLastAccept = NULL;
  if (q && q->cabecalhos) {
    for (i = 0; q->cabecalhos[i]; i++) {
      if (!strcmp(q->cabecalhos[i], "Cache-Control: no-cache")) mockLastNoCache = 1;
      if (!strncmp(q->cabecalhos[i], "Accept: ", 8)) mockLastAccept = q->cabecalhos[i];
    }
  }
  pthread_mutex_unlock(&fetchLock);
  if (!mockRespBody) return 0;
  r->status = mockRespStatus;
  r->n_corpo = strlen(mockRespBody);
  r->corpo = malloc(r->n_corpo + 1);
  if (!r->corpo) return 0;
  memcpy(r->corpo, mockRespBody, r->n_corpo + 1);
  return 1;
}
void rede_resposta_limpar(RedeResposta *r) {
  if (!r) return;
  free(r->corpo); free(r->cabecalhos);
  memset(r, 0, sizeof *r);
}
RedeGrupo *rede_grupo_criar(void) { return (RedeGrupo *)1; }
uint64_t rede_grupo_avancar(RedeGrupo *g) { (void)g; return 1; }
RedeJob *rede_job_criar(RedeGrupo *g) { (void)g; return (RedeJob *)1; }
void rede_job_reter(RedeJob *j) { (void)j; }
void rede_job_soltar(RedeJob *j) { (void)j; }
RedeErro rede_job_estado(RedeJob *j) { (void)j; return REDE_OK; }

const char *sessao_usuario(void) { return "parity-user"; }
int perfis_ativo_addons(void) { return 1; }
const char *desc_chave_tmdb_reserva(void) { return ""; }
void debrid_contexto_capturar(DebridContexto *c) { memset(c, 0, sizeof *c); }
void debrid_contexto_entrar(const DebridContexto *c) { (void)c; }
void debrid_contexto_sair(void) {}
int cat_copiar_por_id(const char *id, const char *tipo, CatItem *item) {
  (void)id; (void)tipo; memset(item, 0, sizeof *item); return 0;
}
int stream_extrair(const char *json, const char *nome, Stream **out) {
  (void)json; (void)nome; *out = NULL; return 0;
}
void addons_definir_origem_extra(int (*fn)(const char *, const char *, int (*)(void *), void *, OrigemAviso, void *, void *), int (*lig)(void)) {
  (void)fn; (void)lig;
}
void addons_definir_origem_extra_preparo(int (*fn)(const char *, const char *, int (*)(void *), void *, OrigemAviso, void *, void *), const OrigemPreparoOps *ops) {
  (void)fn; (void)ops;
}
char *dados_ler(const char *nome) {
  if (!strncmp(nome, "plugins-c-", 10) && mockCachedManifestOk && mockCachedManifestJson) {
    size_t n = strlen(mockCachedManifestJson) + 64;
    char *b = malloc(n);
    if (b) snprintf(b, n, "//nvcache %ld\n%s", (long)time(NULL), mockCachedManifestJson);
    return b;
  }
  return NULL;
}
int dados_gravar(const char *nome, const char *txt) { (void)nome; (void)txt; return 1; }
int dados_gravar_leve(const char *nome, const char *txt) { (void)nome; (void)txt; return 1; }
int dados_apagar(const char *nome) { (void)nome; return 1; }

size_t pj_pilha(void) { return 1024 * 1024; }
int pj_executar(const PjPedido *p, PjResultado *r) {
  memset(r, 0, sizeof *r);
  pthread_mutex_lock(&trava);
  if (mockNExec < 8) {
    snprintf(mockIdsVistos[mockNExec], sizeof mockIdsVistos[0], "%s", p->idScraper ? p->idScraper : "");
    snprintf(mockTipoPorId[mockNExec], sizeof mockTipoPorId[0], "%s", p->tipo ? p->tipo : "");
    mockNExec++;
  }
  pthread_mutex_unlock(&trava);
  r->json = strdup("{\"streams\":[]}");
  return 0;
}
void pj_resultado_soltar(PjResultado *r) { free(r->json); r->json = NULL; }

static int achaScr(const Estado *s, const char *id) {
  for (int i = 0; i < s->nScr; i++) if (!strcmp(s->scr[i].id, id)) return i;
  return -1;
}

static void resetEstado(void) {
  memset(&E, 0, sizeof E);
  E.ligado = ligadoAt = 1;
  E.nRepos = 1;
  E.repos[0].r.ativo = 1;
  strcpy(E.repos[0].r.url, "https://fixture.invalid/manifest.json");
  strcpy(E.repos[0].r.tipo, "NUVIO_JS");
}

static void testar_t049_turned_off(void) {
  const char *manA = "{\"name\":\"R\",\"scrapers\":[{\"id\":\"a\",\"filename\":\"a.js\"}]}";
  const char *manAB = "{\"name\":\"R\",\"scrapers\":[{\"id\":\"a\",\"filename\":\"a.js\"},{\"id\":\"b\",\"filename\":\"b.js\"}]}";
  const char *manAC = "{\"name\":\"R\",\"scrapers\":[{\"id\":\"a\",\"filename\":\"a.js\"},{\"id\":\"c\",\"filename\":\"c.js\"}]}";
  const char *manABC = "{\"name\":\"R\",\"scrapers\":[{\"id\":\"a\",\"filename\":\"a.js\"},{\"id\":\"b\",\"filename\":\"b.js\"},{\"id\":\"c\",\"filename\":\"c.js\"}]}";
  const char *manC = "{\"name\":\"R\",\"scrapers\":[{\"id\":\"c\",\"filename\":\"c.js\"}]}";
  const char *manVC = "{\"name\":\"R\",\"scrapers\":[{\"id\":\"videasy\",\"filename\":\"videasy.js\"},{\"id\":\"c\",\"filename\":\"c.js\"}]}";
  const char *manDisabledA = "{\"name\":\"R\",\"scrapers\":[{\"id\":\"a\",\"filename\":\"a.js\",\"enabled\":false}]}";
  const char *manDisabledAC = "{\"name\":\"R\",\"scrapers\":[{\"id\":\"a\",\"filename\":\"a.js\",\"enabled\":false},{\"id\":\"c\",\"filename\":\"c.js\"}]}";

  // New repo starts ON.
  resetEstado();
  aplicarManifesto(&E, 0, manA, E.repos[0].r.url);
  assert(E.scr[achaScr(&E, "a")].ativo == 1);

  // All previous (a, b) off -> added c stays OFF.
  resetEstado();
  aplicarManifesto(&E, 0, manAB, E.repos[0].r.url);
  E.scr[achaScr(&E, "a")].ativo = 0; E.scr[achaScr(&E, "b")].ativo = 0;
  aplicarManifesto(&E, 0, manABC, E.repos[0].r.url);
  assert(E.scr[achaScr(&E, "c")].ativo == 0);

  // One retained (b) still ON -> added c starts ON.
  resetEstado();
  aplicarManifesto(&E, 0, manAB, E.repos[0].r.url);
  E.scr[achaScr(&E, "a")].ativo = 0; E.scr[achaScr(&E, "b")].ativo = 1;
  aplicarManifesto(&E, 0, manABC, E.repos[0].r.url);
  assert(E.scr[achaScr(&E, "c")].ativo == 1);

  // Dropped provider (b=on) does not count -> retained (a=off) keeps c OFF.
  resetEstado();
  aplicarManifesto(&E, 0, manAB, E.repos[0].r.url);
  E.scr[achaScr(&E, "a")].ativo = 0; E.scr[achaScr(&E, "b")].ativo = 1;
  aplicarManifesto(&E, 0, manAC, E.repos[0].r.url);
  assert(E.scr[achaScr(&E, "c")].ativo == 0);

  // Every provider replaced -> previous a=off keeps c OFF.
  resetEstado();
  aplicarManifesto(&E, 0, manA, E.repos[0].r.url);
  E.scr[achaScr(&E, "a")].ativo = 0;
  aplicarManifesto(&E, 0, manC, E.repos[0].r.url);
  assert(E.scr[achaScr(&E, "c")].ativo == 0);

  // VideoEasy turned off alone does NOT mark repo as turned off.
  resetEstado();
  aplicarManifesto(&E, 0, "{\"name\":\"R\",\"scrapers\":[{\"id\":\"videasy\",\"filename\":\"videasy.js\"}]}", E.repos[0].r.url);
  E.scr[achaScr(&E, "videasy")].ativo = 0;
  aplicarManifesto(&E, 0, manVC, E.repos[0].r.url);
  assert(E.scr[achaScr(&E, "c")].ativo == 1);

  // Manifest-disabled provider does NOT mark repo as turned off.
  resetEstado();
  aplicarManifesto(&E, 0, manDisabledA, E.repos[0].r.url);
  assert(E.scr[achaScr(&E, "a")].ativo == 0);
  aplicarManifesto(&E, 0, manDisabledAC, E.repos[0].r.url);
  assert(E.scr[achaScr(&E, "c")].ativo == 1);

  // Explicit user choice overrides repoDesligado.
  resetEstado();
  aplicarManifesto(&E, 0, manA, E.repos[0].r.url);
  E.scr[achaScr(&E, "a")].ativo = 0;
  lembrarEscolha(&E, E.repos[0].r.url, "c", 1);
  aplicarManifesto(&E, 0, manAC, E.repos[0].r.url);
  assert(E.scr[achaScr(&E, "c")].ativo == 1);
}

static void testar_t049_cache_and_headers(void) {
  unsigned ger = gerAtual();
  resetEstado();
  mockFetchCalls = 0;
  mockCachedManifestOk = 1;
  mockCachedManifestJson = "{\"name\":\"Empty\",\"scrapers\":[]}";
  mockRespBody = "{\"name\":\"Refilled\",\"scrapers\":[{\"id\":\"s1\",\"filename\":\"s1.js\",\"supportedTypes\":[\"movie\"]}]}";
  // Recent cache with 0 scrapers / estado=-1 MUST retry manifest fetch with no-cache.
  atualizarRepo(E.repos[0].r.url, ger, 0);
  assert(mockFetchCalls == 1);
  assert(mockLastNoCache == 1);
  assert(mockLastAccept && strstr(mockLastAccept, "application/json"));
  assert(E.repos[0].estado == 1 && E.nScr == 1);

  // Recent complete cache (estado=1 with scraper) MUST skip manifest fetch.
  mockFetchCalls = 0;
  atualizarRepo(E.repos[0].r.url, ger, 0);
  assert(mockFetchCalls == 0);

  // Scraper code fetch MUST send javascript Accept + Cache-Control: no-cache.
  mockCachedManifestOk = 0;
  mockRespBody = "function getStreams() { return []; } // long enough";
  mockFetchCalls = 0;
  { char *cod = codigoDe(&E.scr[0], rede_job_criar(grupoDe()));
    assert(cod != NULL); free(cod); }
  assert(mockFetchCalls == 1);
  assert(mockLastNoCache == 1);
  assert(mockLastAccept && strstr(mockLastAccept, "application/javascript"));
}

static void testar_t049_bounds(void) {
  char longa[600], out[700], small[16];
  size_t u = 0;
  memset(longa, 'a', 589); longa[589] = 0;
  memcpy(longa, "https://", 8);
  assert(plugins_adicionar_repo(longa) == 0);

  urlCodigo("https://host.example", "sub/a.js", out, sizeof out);
  assert(!strcmp(out, "https://host.example/sub/a.js"));

  memset(small, 'Z', sizeof small);
  fmtAnexar(small, 8, &u, "0123456789abcdef");
  assert(u == 7 && small[7] == 0);
  fmtAnexar(small, 8, &u, "more");
  assert(u == 7 && small[7] == 0);
}

static void testar_t050_media_type(void) {
  const char *man = "{\"name\":\"Types\",\"scrapers\":["
    "{\"id\":\"ser\",\"filename\":\"ser.js\",\"supportedTypes\":[\"movie\",\"series\"]},"
    "{\"id\":\"up\",\"filename\":\"up.js\",\"supportedTypes\":[\"SERIES\",\"TV\"]},"
    "{\"id\":\"tvonly\",\"filename\":\"tv.js\",\"supportedTypes\":[\"tv\"]},"
    "{\"id\":\"show\",\"filename\":\"show.js\",\"supportedTypes\":[\"show\"]},"
    "{\"id\":\"other\",\"filename\":\"other.js\",\"supportedTypes\":[\"other\"]},"
    "{\"id\":\"mov\",\"filename\":\"mov.js\",\"supportedTypes\":[\"movie\"]}]}";
  resetEstado();
  aplicarManifesto(&E, 0, man, E.repos[0].r.url);
  assert(E.scr[achaScr(&E, "ser")].filme == 1 && E.scr[achaScr(&E, "ser")].serie == 1);
  assert(E.scr[achaScr(&E, "up")].serie == 1 && E.scr[achaScr(&E, "up")].usaSeries == 1);
  assert(E.scr[achaScr(&E, "show")].serie == 1 && E.scr[achaScr(&E, "show")].filme == 0);
  assert(E.scr[achaScr(&E, "other")].serie == 1 && E.scr[achaScr(&E, "other")].filme == 0);
  assert(E.scr[achaScr(&E, "mov")].filme == 1 && E.scr[achaScr(&E, "mov")].serie == 0);


  // End-to-end episode call via plugins_consultar.
  mockCachedManifestOk = 0;
  mockRespBody = "function getStreams() { return []; } // long enough";
  for (int season = 0; season <= 1; season++) {
    mockNExec = 0;
    { Stream *out = NULL;
      assert(plugins_consultar(season ? "tmdb:603:1:2" : "tmdb:603:0:2", "series", NULL, NULL, NULL, NULL, &out) == 0);
      free(out); }
    assert(mockNExec == 5);
    for (int i = 0; i < mockNExec; i++) {
      if (!strcmp(mockIdsVistos[i], "ser") || !strcmp(mockIdsVistos[i], "up"))
        assert(!strcmp(mockTipoPorId[i], "series"));
      else
        assert(!strcmp(mockTipoPorId[i], "tv"));
    }
  }
}

int main(void) {
  testar_t049_turned_off();
  testar_t049_cache_and_headers();
  testar_t049_bounds();
  testar_t050_media_type();
  puts("PASS plug182_parity (plugins: T049, T050, bounds)");
  return 0;
}

#elif defined(TEST_ATUALIZACAO)
#define NV_VERSAO "1.8.1"
#define NV_TPK 1
static int forbidden_install(const char *cmd) { (void)cmd; abort(); }
#define system forbidden_install
#include "../src/atualizacao.c"
#undef system

// Minimal stubs for unused atualizacao.c drawing/network symbols (gc-sections drops callers).
void gfx_cor(GfxRect r, float raio, float cr, float cg, float cb, float ca) {
  (void)r;(void)raio;(void)cr;(void)cg;(void)cb;(void)ca;
}
void gfx_anel(GfxRect r, float raio, float e, float cr, float cg, float cb, float ca) {
  (void)r;(void)raio;(void)e;(void)cr;(void)cg;(void)cb;(void)ca;
}
void gfx_recorte(float x, float y, float w, float h) { (void)x;(void)y;(void)w;(void)h; }
void gfx_sem_recorte(void) {}
float gfx_escala_ui(void) { return 1.0f; }
int gfx_vidro_ligado(void) { return 0; }
int ilha_rect(float *x, float *y, float *w, float *h) { (void)x;(void)y;(void)w;(void)h; return 0; }
int ajustes_relogio_ligado(void) { return 0; }
float ajustes_conteudo_x(void) { return 0; }
const char *i18n(const char *s) { return s; }
TxtLinha txt_linha(TxtEstilo e, const char *s, int r, int g, int b, int a) {
  (void)e;(void)s;(void)r;(void)g;(void)b;(void)a; return (TxtLinha){0};
}
void txt_desenhar_alpha(TxtLinha l, float x, float y, float a) { (void)l;(void)x;(void)y;(void)a; }
float txt_bloco(TxtEstilo e, const char *s, int r, int g, int b, float x, float y, float w, float ld, float a, int draw) {
  (void)e;(void)s;(void)r;(void)g;(void)b;(void)x;(void)y;(void)w;(void)ld;(void)a;(void)draw; return 0;
}
char *dados_caminho(char *dst, unsigned tam, const char *nome) { (void)dst;(void)tam;(void)nome; return NULL; }
char *dados_ler(const char *nome) { (void)nome; return NULL; }
int dados_gravar(const char *nome, const char *txt) { (void)nome;(void)txt; return 0; }
char *rede_baixar(const char *url, int seg) { (void)url;(void)seg; return NULL; }
char *rede_baixar_bin(const char *url, int seg, long *tam) { (void)url;(void)seg;(void)tam; return NULL; }
void qr_desenhar(const char *url, float x, float y, float s, float a) { (void)url;(void)x;(void)y;(void)s;(void)a; }
int ponteiro_dentro(GfxRect r) { (void)r; return 0; }
float toquerol_pos(const void *p) { (void)p; return 0; }
float toquerol_vel(const void *p) { (void)p; return 0; }
void toquerol_limpar(void *p) { (void)p; }
int toquerol_evento(void *p, const void *e) { (void)p;(void)e; return 0; }
int toquerol_navegacao(const void *e) { (void)e; return 0; }
int toquerol_livre(const void *p) { (void)p; return 0; }
int horafmt_hora(int h, int m, char *dst, size_t n) { (void)h;(void)m;(void)dst;(void)n; return 0; }

int main(void) {
  const char *H1 = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
  const char *H2 = "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb";
  char url[512], hash[80];
  char json[1024];

  // hashHex64 & urlSeguraIpk (T093)
  assert(hashHex64(H1));
  assert(hashHex64("0123456789abcdefABCDEF01234567890123456789abcdef0123456789abcdef"));
  assert(!hashHex64(""));
  assert(!hashHex64(NULL));
  assert(!hashHex64("aaaa"));
  assert(!hashHex64("zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz"));
  assert(urlSeguraIpk("https://github.com/iqui27/nuvio-native-legacy/releases/download/v1.8.2/NuvioTV-1.8.2-webos.ipk"));
  assert(!urlSeguraIpk("https://example.com/x.ipk"));
  assert(!urlSeguraIpk("http://github.com/x.ipk"));
  assert(!urlSeguraIpk("https://github.com/a'b.ipk"));
  assert(!urlSeguraIpk("https://github.com/a;id.ipk"));
  assert(!urlSeguraIpk("https://github.com/a b.ipk"));

  snprintf(json, sizeof json,
    "{\"assets\":[{\"browser_download_url\":\"https://github.com/a-tpk-arm.so\","
    "\"uploader\":{\"digest\":\"sha256:%s\"},\"digest\":\"sha256:%s\"}]}", H1,H2);
  assert(acharSo(json,url,sizeof url,hash,sizeof hash) && !strcmp(hash,H2));

  // Cross-asset digest theft and "digest": null bug fix
  snprintf(json, sizeof json,
    "{\"assets\":["
    "{\"digest\":\"sha256:%s\",\"browser_download_url\":\"https://github.com/iqui27/nuvio-native-legacy/a.wgt\"},"
    "{\"digest\": null,\"download_count\":0,\"browser_download_url\":\"https://github.com/iqui27/nuvio-native-legacy/b_arm.ipk\"}"
    "]}", H1);
  assert(acharIpk(json, url, sizeof url, hash, sizeof hash, AT_SUFIXO) == 1);
  assert(hash[0] == 0);

  snprintf(json, sizeof json,
    "{\"assets\":["
    "{\"digest\":\"sha256:%s\",\"browser_download_url\":\"https://github.com/iqui27/nuvio-native-legacy/a.wgt\"},"
    "{\"name\":\"no-digest\",\"browser_download_url\":\"https://github.com/iqui27/nuvio-native-legacy/b_arm.ipk\"}"
    "]}", H1);
  assert(acharIpk(json, url, sizeof url, hash, sizeof hash, AT_SUFIXO) == 1);
  assert(hash[0] == 0);

  snprintf(json, sizeof json,
    "{\"assets\":["
    "{\"digest\":\"sha256:%s\",\"browser_download_url\":\"https://github.com/iqui27/nuvio-native-legacy/a.wgt\"},"
    "{\"digest\": \"sha256:%s\",\"browser_download_url\":\"https://github.com/iqui27/nuvio-native-legacy/b-webos.ipk\"}"
    "]}", H1, H2);
  assert(acharIpk(json, url, sizeof url, hash, sizeof hash, AT_SUFIXO) == 1);
  assert(!strcmp(hash, H2));

  // acharAnexo enforces valid 64-hex sha256 (T096/TPK .so & Android .apk)
  snprintf(json, sizeof json,
    "{\"assets\":["
    "{\"digest\":\"sha256:aaaa\",\"browser_download_url\":\"https://github.com/iqui27/nuvio-native-legacy/bad-tpk-arm.so\"},"
    "{\"digest\": null,\"browser_download_url\":\"https://github.com/iqui27/nuvio-native-legacy/null-tpk-arm.so\"},"
    "{\"digest\":\"sha256:%s\",\"browser_download_url\":\"https://github.com/iqui27/nuvio-native-legacy/good-tpk-arm.so\"}"
    "]}", H2);
  assert(acharAnexo(json, url, sizeof url, hash, sizeof hash, "-tpk-arm.so") == 1);
  assert(strstr(url, "good-tpk-arm.so") != NULL && !strcmp(hash, H2));

  // fioInstalar rejects unsafe URL and invalid/missing hash before system()
  mtx = SDL_CreateMutex();
  snprintf(ipkUrl, sizeof ipkUrl, "https://example.com/evil.ipk");
  snprintf(ipkHash, sizeof ipkHash, "%s", H2);
  estado = AT_INSTALANDO;
  fioInstalar(NULL);
  assert(estado == AT_FALHOU);

  snprintf(ipkUrl, sizeof ipkUrl, "https://github.com/iqui27/nuvio-native-legacy/x.ipk");
  ipkHash[0] = 0;
  estado = AT_INSTALANDO;
  fioInstalar(NULL);
  assert(estado == AT_FALHOU);

  puts("PASS plug182_parity (atualizacao: T093, digest-null, shell-safety)");
  return 0;
}
#else
#error "Define TEST_PLUGINS or TEST_ATUALIZACAO"
#endif
