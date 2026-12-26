// Nuvio Plus 1.8.2 Live TV parity regression tests (AG5).
// Exercises src/livetv_regras.h, src/livestall.h, src/livecat.c, and
// src/livetvdiag.c parsing/navigation/stall/recovery rules offline.
//
// Build/run via: bash tests/live182_parity.sh
#include "../src/livetvdiag.c"
#include "../src/livecat.h"
#include "../src/livestall.h"
#include "../src/livetv_regras.h"
#include "../src/dados.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

// ---- Stubs for livetvdiag.c & livecat.c ----
static int mock_http = 200;
static int mock_res = 0;
static int mock_posts = 0;
static int mock_post_status = 500;
static const char *mock_body = NULL;
static const char *mock_body2 = NULL;
static int mock_fetch_n = 0;
static char mock_last_url[4096];
static char mock_last_url2[4096];
static char mock_last_url3[4096];
static time_t mock_now = 1800000000;

time_t time(time_t *out) { if (out) *out = mock_now; return mock_now; }

int xtream_conexoes_limitadas(void) { return 0; }
int xtream_conta_ler(XtreamConta *c) { memset(c, 0, sizeof *c); return 0; }
int xtream_url_formato(const char *id, const char *ext, char *url, unsigned n) {
  (void)id; snprintf(url, n, "http://fixture/%s", ext); return 1;
}
int xtream_formatos_canal(const char *id, const char *ext[2]) {
  (void)id; ext[0] = "m3u8"; ext[1] = "ts"; return 2;
}
int xtream_configurado(void) { return 0; }
int xtream_e_id(const char *id) { (void)id; return 0; }
int ajustes_livetv_resolucao(void) { return mock_res; }
int ajustes_livetv_formato(void) { return 0; }
unsigned ajustes_livetv_espera_ms(void) { return 15000; }
int ajustes_idioma(void) { return 0; }
int addons_consultar(const char *id, const char *tipo, const char *base, int fios,
                     int (*cancelado)(void *), void *ctx, Stream **saida) {
  (void)id; (void)tipo; (void)base; (void)fios; (void)cancelado; (void)ctx;
  *saida = NULL; return 0;
}
const char *i18n(const char *s) { return s; }
Uint32 SDL_GetTicks(void) { return 1000; }
char *rede_baixar_trecho_st(const char *url, int segundos, long long ini, long long fim,
                            long *tam, int *http, int *erro, char *final, unsigned nf) {
  (void)segundos; (void)ini; (void)fim;
  if (mock_fetch_n == 0) snprintf(mock_last_url, sizeof mock_last_url, "%s", url);
  else if (mock_fetch_n == 1) snprintf(mock_last_url2, sizeof mock_last_url2, "%s", url);
  else snprintf(mock_last_url3, sizeof mock_last_url3, "%s", url);
  if (final && nf) final[0] = 0;
  *http = mock_http; *erro = 0;
  const char *src = (mock_fetch_n++ == 0) ? mock_body : mock_body2;
  if (!src) { *tam = 0; return NULL; }
  size_t len = strlen(src);
  char *copy = malloc(len + 1);
  assert(copy);
  memcpy(copy, src, len + 1);
  *tam = (long)len;
  return copy;
}
char *rede_baixar_bin_medido_controle(const char *url, int segundos, const char *const *cabs,
                                      const RedeControle *ctl, long *tam, RedeMedida *md) {
  (void)url; (void)segundos; (void)cabs; (void)ctl;
  *tam = 0; md->status = 0; return NULL;
}
int rede_medir_vazao(const char *url, const char *const *cab, int segundos, long inicio,
                     long long maxBytes, volatile int *cancelado, int *kbps, int nMax,
                     RedeVazao *res, char *final, unsigned tamFinal) {
  (void)url; (void)cab; (void)segundos; (void)inicio; (void)maxBytes; (void)cancelado;
  (void)kbps; (void)nMax; (void)res; (void)final; (void)tamFinal;
  return 0;
}
char *rede_postar_st(const char *u, int s, const char *const *c, const char *b, int *st) {
  (void)u; (void)s; (void)c; (void)b;
  mock_posts++;
  *st = mock_post_status;
  return NULL;
}
int player_mini_ativo(void) { return 0; }
void player_fechar_mini(void) {}
void player_encerrar(void) {}
void video_parar(void) {}
void proxyts_parar(void) {}
int guia_canais_para_teste(GuiaVariante *out, char bases[][600], int max, char *grupo, size_t ng) {
  (void)out; (void)bases; (void)max; (void)grupo; (void)ng; return 0;
}
void ajustes_livetv_aplicar(int res, int fmt, int esp) { (void)res; (void)fmt; (void)esp; }
void ajustes_livetv_aplicar_modo(int m) { (void)m; }
void ajustes_livetv_aplicar_proxy(int p) { (void)p; }
void guia_fonte_gravar_diag(const char *id, int fmt, int modo, int proxy) {
  (void)id; (void)fmt; (void)modo; (void)proxy;
}
void avisos_enviar_registro_atual(void) {}
void vazao_fmt_mbps(char *dst, size_t n, int kbps, char sep) {
  (void)sep; snprintf(dst, n, "%d", kbps / 1000);
}

static char *mock_worker(const char *url, const char *corpo, int *st) {
  (void)url; (void)corpo;
  mock_posts++;
  *st = mock_post_status;
  return NULL;
}

static int failures = 0;
#define CHECK(cond, msg) do { \
  if (!(cond)) { printf("FAIL: %s\n", msg); failures++; } \
  else { printf("PASS: %s\n", msg); } \
} while (0)

static void test_juntar_url(void) {
  char out[512];
  juntarUrl("https://origin.test/live/master.m3u8", "//cdn.test/seg/index.m3u8", out, sizeof out);
  CHECK(!strcmp(out, "https://cdn.test/seg/index.m3u8"),
        "juntarUrl resolves protocol-relative // URI using base scheme");

  juntarUrl("https://origin.test/a/b/master.m3u8?next=/c/d", "seg1.ts", out, sizeof out);
  CHECK(!strcmp(out, "https://origin.test/a/b/seg1.ts"),
        "juntarUrl strips query containing '/' before resolving relative path");

  juntarUrl("https://origin.test/a/b/master.m3u8#frag/x", "seg2.ts", out, sizeof out);
  CHECK(!strcmp(out, "https://origin.test/a/b/seg2.ts"),
        "juntarUrl strips fragment containing '/' before resolving relative path");

  juntarUrl("https://origin.test/a/b/master.m3u8", "  HTTP://other.test/live.m3u8", out, sizeof out);
  CHECK(!strcmp(out, "HTTP://other.test/live.m3u8"),
        "juntarUrl trims leading whitespace and accepts uppercase HTTP://");
}

static void test_sondar_hls(void) {
  LtdFormato f;

  // 1. UTF-8 BOM before #EXTM3U
  memset(&f, 0, sizeof f);
  mock_res = 0; mock_fetch_n = 0; mock_http = 200;
  mock_body = "\xEF\xBB\xBF#EXTM3U\n#EXT-X-TARGETDURATION:6\n#EXTINF:6,\nseg0.ts\n";
  mock_body2 = NULL;
  sondarHls(&f, "https://origin.test/live/media.m3u8", NULL);
  CHECK(f.playlist == 1 && !strcmp(f.segUrl, "https://origin.test/live/seg0.ts"),
        "sondarHls accepts UTF-8 BOM before #EXTM3U");

  // 2. Auto resolution picks highest BANDWIDTH when RESOLUTION is absent
  memset(&f, 0, sizeof f);
  mock_res = 0; mock_fetch_n = 0; mock_http = 200;
  mock_body = "#EXTM3U\n"
              "#EXT-X-STREAM-INF:BANDWIDTH=1200000\nlow.m3u8\n"
              "#EXT-X-STREAM-INF:BANDWIDTH=6500000\nhigh.m3u8\n"
              "#EXT-X-STREAM-INF:BANDWIDTH=3000000\nmid.m3u8\n";
  mock_body2 = "#EXTM3U\n#EXTINF:4,\nseg.ts\n";
  sondarHls(&f, "https://origin.test/live/master.m3u8", NULL);
  CHECK(!strcmp(mock_last_url2, "https://origin.test/live/high.m3u8"),
        "sondarHls Auto picks highest BANDWIDTH variant when RESOLUTION is omitted");

  // 3. Blank / comment lines between #EXT-X-STREAM-INF and URI
  memset(&f, 0, sizeof f);
  mock_res = 2; mock_fetch_n = 0; mock_http = 200;
  mock_body = "#EXTM3U\n"
              "#EXT-X-STREAM-INF:BANDWIDTH=5000000,RESOLUTION=1920x1080\n"
              "\n"
              "#comment line\n"
              "fhd.m3u8\n";
  mock_body2 = "#EXTM3U\n#EXTINF:4,\nseg.ts\n";
  sondarHls(&f, "https://origin.test/live/master.m3u8", NULL);
  CHECK(!strcmp(mock_last_url2, "https://origin.test/live/fhd.m3u8"),
        "sondarHls skips blank and comment lines after #EXT-X-STREAM-INF");

  // 4. Malformed RESOLUTION= without 'x' on same line must not scan into next line URI
  memset(&f, 0, sizeof f);
  mock_res = 0; mock_fetch_n = 0; mock_http = 200;
  mock_body = "#EXTM3U\n"
              "#EXT-X-STREAM-INF:BANDWIDTH=1000000,RESOLUTION=broken\n"
              "x1080.m3u8\n"
              "#EXT-X-STREAM-INF:BANDWIDTH=5000000,RESOLUTION=1280x720\n"
              "hd.m3u8\n";
  mock_body2 = "#EXTM3U\n#EXTINF:4,\nseg.ts\n";
  sondarHls(&f, "https://origin.test/live/master.m3u8", NULL);
  CHECK(!strcmp(mock_last_url2, "https://origin.test/live/hd.m3u8"),
        "sondarHls bounds RESOLUTION 'x' lookup to current line");

  // 5. AVERAGE-BANDWIDTH must not shadow BANDWIDTH when comparing variants
  memset(&f, 0, sizeof f);
  mock_res = 0; mock_fetch_n = 0; mock_http = 200;
  mock_body = "#EXTM3U\n"
              "#EXT-X-STREAM-INF:AVERAGE-BANDWIDTH=1500000,BANDWIDTH=8000000\npeak8m.m3u8\n"
              "#EXT-X-STREAM-INF:AVERAGE-BANDWIDTH=4000000,BANDWIDTH=5000000\npeak5m.m3u8\n";
  mock_body2 = "#EXTM3U\n#EXTINF:4,\nseg.ts\n";
  sondarHls(&f, "https://origin.test/live/master.m3u8", NULL);
  CHECK(!strcmp(mock_last_url2, "https://origin.test/live/peak8m.m3u8"),
        "sondarHls parses BANDWIDTH instead of AVERAGE-BANDWIDTH");
}

static void test_livetv_regras(void) {
  char out[32];
  // Truncated UTF-8 ending in lone 0xC4 / 0xC5 must not read past NUL
  unsigned char *bad_c4 = malloc(2);
  unsigned char *bad_c5 = malloc(2);
  assert(bad_c4 && bad_c5);
  bad_c4[0] = 0xC4; bad_c4[1] = 0x00;
  bad_c5[0] = 0xC5; bad_c5[1] = 0x00;
  nv_dobrar((const char *)bad_c4, out, sizeof out);
  CHECK(out[0] == (char)0xC4 && out[1] == 0,
        "nv_dobrar does not over-read truncated 0xC4 sequence");
  nv_dobrar((const char *)bad_c5, out, sizeof out);
  CHECK(out[0] == (char)0xC5 && out[1] == 0,
        "nv_dobrar does not over-read truncated 0xC5 sequence");
  free(bad_c4);
  free(bad_c5);

  // T304: liveContinueWatching parity types
  CHECK(nv_tipo_canal("tvchannel") && nv_tipo_canal("TVCHANNELS"),
        "nv_tipo_canal accepts tvchannel/tvchannels aliases");
#ifdef NV_HAS_CW_EH_LIVE
  CHECK(nv_cw_eh_live("channel", 1) && nv_cw_eh_live(" channels ", 0) &&
        nv_cw_eh_live("live", 0) && nv_cw_eh_live("tvchannel", 0) &&
        nv_cw_eh_live("TVCHANNELS", 0) && nv_cw_eh_live("stream", 1),
        "T304 nv_cw_eh_live blocks all JS LIVE_CONTENT_TYPES even with episode metadata");
  CHECK(nv_cw_eh_live("tv", 0) && !nv_cw_eh_live("tv", 1),
        "T304 nv_cw_eh_live treats unnumbered tv as live and episodic tv as series");
  CHECK(!nv_cw_eh_live("movie", 0) && !nv_cw_eh_live("series", 1) &&
        !nv_cw_eh_live("anime", 0) && !nv_cw_eh_live("cloud", 0) &&
        !nv_cw_eh_live(NULL, 0) && !nv_cw_eh_live("   ", 0),
        "T304 nv_cw_eh_live leaves movie/series/anime/cloud/empty untouched");
#else
  CHECK(0, "T304 nv_cw_eh_live missing in src/livetv_regras.h");
#endif
}

static void test_livecat_guards(void) {
  dados_iniciar(NULL);
  livecat_postar_teste(mock_worker);
  // 1. n <= 0 or out == NULL must return 0 safely without crashing or posting
  mock_posts = 0;
  CHECK(livecat_sugerir(NULL, NULL, 0, NULL, NULL) == 0 && mock_posts == 0,
        "livecat_sugerir handles n=0 and NULL pointers safely");
  const char *nm[1] = { "News TV" };
  unsigned char sem[1] = { 1 };
  CHECK(livecat_sugerir(nm, sem, 1, NULL, NULL) == 0 && mock_posts == 0,
        "livecat_sugerir handles out=NULL safely");

  // 2. Network failure with no expiry must NOT rewrite livecat.txt
  char *before = dados_ler("livecat.txt");
  mock_post_status = 500; mock_posts = 0;
  const char *out[1] = { NULL };
  CHECK(livecat_sugerir(nm, sem, 1, out, NULL) == 0 && mock_posts == 1 && out[0] == NULL,
        "livecat_sugerir returns 0 on HTTP 500");
  char *after = dados_ler("livecat.txt");
  CHECK((before == NULL && after == NULL) ||
        (before != NULL && after != NULL && !strcmp(before, after)),
        "livecat_sugerir does not write cache file on failed fetch with no changes");
  free(before); free(after);
}

static void test_livetvdiag_navigation(void) {
  // Defensive negative L.botao clamp in livetvdiag_evento
  memset(&L, 0, sizeof L);
  L.estado = E_PRONTO;
  L.redeMedida = 1;
  L.botao = -5;
  SDL_Event e;
  memset(&e, 0, sizeof e);
  e.type = SDL_KEYDOWN;
  e.key.keysym.sym = SDLK_RIGHT;
  livetvdiag_evento(&e);
  CHECK(L.botao == 1, "livetvdiag_evento clamps negative focus index before stepping right");

  // Back exits cleanly
  e.key.keysym.sym = SDLK_ESCAPE;
  livetvdiag_evento(&e);
  CHECK(L.sair == 1 && L.estado == E_PRONTO, "livetvdiag_evento Back sets sair flag cleanly");
}

static void test_livestall_underflow(void) {
  NvLiveStall s;
  nv_ls_zerar(&s);
  s.pendente = 1;
  s.bufferParado = 1;
  s.tentativa = 0;
  s.quando = 5000;
  int r = nv_ls_passo(&s, 1000, 10.0, 1, 0, 0, 0);
  CHECK(r == NV_LS_NADA && s.tentativa >= 0,
        "nv_ls_passo recovery cancel never underflows tentativa below 0");
}

int main(void) {
  test_juntar_url();
  test_sondar_hls();
  test_livetv_regras();
  test_livecat_guards();
  test_livetvdiag_navigation();
  test_livestall_underflow();
  printf(failures ? "live182_parity: %d FAILURE(S)\n" : "live182_parity: ALL PASS\n", failures);
  return failures ? 1 : 0;
}
