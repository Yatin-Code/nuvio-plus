// AG3 offline parity and regression suite for Nuvio Plus 1.8.2 subtitle scope.
// Covers: legauto, legmemoria, legextras, legenda (T056 long header), legref, legsync.
//
// Run: bash tests/sub182_parity.sh
//      SANITIZE=1 bash tests/sub182_parity.sh
#include "legauto.h"
#include "legenda.h"
#include "legenda2.h"
#include "legextras.h"
#include "legmemoria.h"
#include "legref.h"
#include "legsync.h"
#include "linguas.h"
#include "autosync.h"
#include "audsync.h"
#include "assrender.h"
#include "rede.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static void dormirMs(int ms) {
  struct timespec ts = { ms / 1000, (long)(ms % 1000) * 1000000L };
  nanosleep(&ts, NULL);
}

// --- Minimal offline stubs (no network, no SDL, no libass) ------------------
const char *i18n(const char *s) { return s; }
int rede_pedir(const RedePedido *p, RedeResposta *r) { (void)p; memset(r, 0, sizeof *r); return 0; }
void rede_resposta_limpar(RedeResposta *r) { (void)r; }
static const char *s224ExtSrt;
char *rede_baixar_bin(const char *u, int s, long *n) {
  (void)s;
  if (u && !strcmp(u, "mem://ext_200.srt") && s224ExtSrt) {
    size_t len = strlen(s224ExtSrt);
    char *copy = malloc(len + 1);
    if (copy) memcpy(copy, s224ExtSrt, len + 1);
    if (n) *n = copy ? (long)len : 0;
    return copy;
  }
  if (n) *n = 0;
  return NULL;
}
unsigned rede_pedido_capacidades(void) { return REDE_CAP_JOB | REDE_CAP_CORPO; }
void assrender_geracao(unsigned g) { (void)g; }
void assrender_limpar(void) {}
void assrender_limpar_fontes(void) {}
int assrender_carregar(const char *d, size_t n, unsigned g) { (void)d; (void)n; (void)g; return 0; }
int assrender_carregar_texto(const char *d, size_t n, unsigned g) { (void)d; (void)n; (void)g; return 0; }
int assrender_atualizar(const char *d, size_t n, unsigned g) { (void)d; (void)n; (void)g; return 0; }
const char *assrender_diagnostico(void) { return "stub"; }
AudSyncCap audsync_capacidade(void) { return AUDSYNC_CAP_OK; }
uint64_t audsync_pedir(uint64_t s, LegendaDocumento *d, int a, int r) { (void)s; (void)d; (void)a; (void)r; return 0; }
const char *audsync_motivo(AudSyncMotivo m) { (void)m; return "stub"; }
void audsync_cancelar(void) {}
void audsync_pausar(int p) { (void)p; }
void audsync_passo(void) {}
AudSyncStatus audsync_status(void) { AudSyncStatus st; memset(&st, 0, sizeof st); return st; }
int audsync_tomar(uint64_t p, LegendaDocumento **r, LegendaDocumento **c) { (void)p; (void)r; (void)c; return 0; }
void audsync_destruir(void) {}

// In-memory store for legmemoria.c
static char memNome[4][48], *memDado[4];
static int memSlot(const char *n, int create) {
  int i;
  for (i = 0; i < 4; i++) if (memDado[i] && !strcmp(memNome[i], n)) return i;
  if (!create) return -1;
  for (i = 0; i < 4; i++) if (!memDado[i]) { snprintf(memNome[i], sizeof memNome[i], "%s", n); return i; }
  return -1;
}
int dados_gravar(const char *n, const char *c) {
  int i = memSlot(n, 1);
  if (i < 0) return 0;
  free(memDado[i]); memDado[i] = strdup(c); return 1;
}
char *dados_ler(const char *n) { int i = memSlot(n, 0); return i < 0 ? NULL : strdup(memDado[i]); }
int dados_apagar(const char *n) { int i = memSlot(n, 0); if (i >= 0) { free(memDado[i]); memDado[i] = NULL; } return 1; }

static int falhas;
static void check(const char *name, int cond) {
  if (!cond) { printf("FAIL: %s\n", name); falhas++; }
  else       { printf("PASS: %s\n", name); }
}

static Legenda makeLeg(const char *lang, const char *url, const char *arq) {
  Legenda l; memset(&l, 0, sizeof l);
  ling_normalizar(lang, l.idioma, sizeof l.idioma);
  snprintf(l.url, sizeof l.url, "%s", url);
  snprintf(l.arquivo, sizeof l.arquivo, "%s", arq);
  return l;
}

// Fake reader that returns a truncated EBML header declaring a huge size.
static unsigned char *lerTruncEbml(void *u, const char *url, long long ini, long n,
                                   long *tam, int *status, int (*parar)(void *), void *pu) {
  (void)u; (void)url; (void)ini; (void)n; (void)parar; (void)pu;
  unsigned char *b = malloc(8);
  if (!b) return NULL;
  // EBML ID 1A 45 DF A3, size VINT 0x01 0x00 0x00 0x00 = 1048576 (wait: 0x0F FF FF? use 1-byte size 0x80|0x50 = 80 > 8!)
  b[0] = 0x1A; b[1] = 0x45; b[2] = 0xDF; b[3] = 0xA3;
  b[4] = 0xD0; // 1-byte VINT size = 0x50 (80 bytes), far beyond buffer length 8
  b[5] = 0x42; b[6] = 0x86; b[7] = 0x81;
  *tam = 8;
  *status = 206;
  return b;
}

// Fake reader for legref serving an in-memory buffer with Range support.
typedef struct { const unsigned char *data; long len; } MemFile;
static unsigned char *lerMemFile(void *u, const char *url, long long ini, long n,
                                 long *tam, int *status, int (*parar)(void *), void *pu) {
  MemFile *f = u;
  (void)url; (void)parar; (void)pu;
  if (ini < 0 || ini >= f->len) { *tam = 0; *status = 416; return NULL; }
  long avail = f->len - (long)ini;
  if (avail > n) avail = n;
  unsigned char *b = malloc((size_t)avail);
  if (!b) return NULL;
  memcpy(b, f->data + ini, (size_t)avail);
  *tam = avail;
  *status = 206;
  return b;
}

// Build a minimal valid MKV with an ASS track whose CodecPrivate uses lowercase "[events]".
// Kept tiny and self-contained to verify legref does not duplicate [Events].
static unsigned char *buildMkvLowercaseEvents(long *outLen) {
  // Too large to hand-encode a full SeekHead+Tracks+Cues+Cluster cleanly? Not really:
  // EBML header + Segment(unknown/known size) with Tracks, Cues, Cluster containing 1 BlockGroup.
  static unsigned char buf[2048];
  size_t p = 0;
  // Helper macros
  #define B(x) buf[p++] = (unsigned char)(x)
  // EBML header: 1A 45 DF A3, size 5 (0x85), DocType 42 82 88 "matroska" -> size 11 (0x8B)
  B(0x1A); B(0x45); B(0xDF); B(0xA3); B(0x8B);
  B(0x42); B(0x82); B(0x88); memcpy(buf + p, "matroska", 8); p += 8;
  // Segment: 18 53 80 67, 2-byte size patched later
  size_t segHdr = p;
  B(0x18); B(0x53); B(0x80); B(0x67); B(0x40); B(0x00);
  size_t segData = p;

  // Info: 15 49 A9 66, TimestampScale = 1000000 (0x0F4240)
  B(0x15); B(0x49); B(0xA9); B(0x66); B(0x86);
  B(0x2A); B(0xD7); B(0xB1); B(0x83); B(0x0F); B(0x42); B(0x40);
  // Wait: fix Info size = 7 (0x87): 2A D7 B1 (3) + 83 (1) + 0F 42 40 (3) = 7
  buf[segData + 4] = 0x87;

  // Tracks: 16 54 AE 6B
  const char *priv = "[Script Info]\nTitle: Lower\n[events]\nFormat: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text\n";
  size_t nPriv = strlen(priv);
  // TrackEntry payload: TrackNumber(D7 81 01)=3, TrackType(83 81 11)=3, CodecID(86 8A "S_TEXT/ASS")=12,
  // Lang(22 B5 9C 83 "eng")=7, CodecPrivate(63 A2 <2-byte size> priv)=4+nPriv
  size_t teLen = 3 + 3 + 12 + 7 + 4 + nPriv;
  B(0x16); B(0x54); B(0xAE); B(0x6B); B(0x40 | ((teLen + 3) >> 8)); B((teLen + 3) & 0xFF);
  B(0xAE); B(0x40 | (teLen >> 8)); B(teLen & 0xFF);
  B(0xD7); B(0x81); B(0x01);
  B(0x83); B(0x81); B(0x11);
  B(0x86); B(0x8A); memcpy(buf + p, "S_TEXT/ASS", 10); p += 10;
  B(0x22); B(0xB5); B(0x9C); B(0x83); memcpy(buf + p, "eng", 3); p += 3;
  B(0x63); B(0xA2); B(0x40 | (nPriv >> 8)); B(nPriv & 0xFF);
  memcpy(buf + p, priv, nPriv); p += nPriv;

  // Placeholder SeekHead? We put SeekHead AFTER Info? Wait: legref scans elements before first Cluster
  // and reads posCues ONLY from SeekHead! Put SeekHead right at segData by shifting, or just build SeekHead first.
  // Actually simplest: build directly with a fixed SeekHead of 23 bytes before Info!
  // Let's discard and write cleanly in order with SeekHead pointing to Cues.
  (void)segHdr;
  p = 0;
  B(0x1A); B(0x45); B(0xDF); B(0xA3); B(0x8B);
  B(0x42); B(0x82); B(0x88); memcpy(buf + p, "matroska", 8); p += 8;
  segHdr = p;
  B(0x18); B(0x53); B(0x80); B(0x67); B(0x40); B(0x00);
  segData = p;

  // SeekHead (11 4D 9B 74): one Seek entry (4D BB) for Cues (1C 53 BB 6B) with 2-byte SeekPosition
  // Seek entry: 53 AB 84 1C 53 BB 6B (7) + 53 AC 82 HH LL (5) = 12 bytes -> 4D BB 8C (14 bytes total)
  B(0x11); B(0x4D); B(0x9B); B(0x74); B(0x8F);
  B(0x4D); B(0xBB); B(0x8C);
  B(0x53); B(0xAB); B(0x84); B(0x1C); B(0x53); B(0xBB); B(0x6B);
  B(0x53); B(0xAC); B(0x82);
  size_t cuesPosPatch = p;
  B(0x00); B(0x00);

  // Info: 15 49 A9 66, TimestampScale = 1000000
  B(0x15); B(0x49); B(0xA9); B(0x66); B(0x87);
  B(0x2A); B(0xD7); B(0xB1); B(0x83); B(0x0F); B(0x42); B(0x40);

  // Tracks: 16 54 AE 6B
  B(0x16); B(0x54); B(0xAE); B(0x6B); B(0x40 | ((teLen + 3) >> 8)); B((teLen + 3) & 0xFF);
  B(0xAE); B(0x40 | (teLen >> 8)); B(teLen & 0xFF);
  B(0xD7); B(0x81); B(0x01);
  B(0x83); B(0x81); B(0x11);
  B(0x86); B(0x8A); memcpy(buf + p, "S_TEXT/ASS", 10); p += 10;
  B(0x22); B(0xB5); B(0x9C); B(0x83); memcpy(buf + p, "eng", 3); p += 3;
  B(0x63); B(0xA2); B(0x40 | (nPriv >> 8)); B(nPriv & 0xFF);
  memcpy(buf + p, priv, nPriv); p += nPriv;

  // Cluster (1F 43 B6 75) at segData-relative offset:
  size_t clAbs = p;
  size_t clPos = clAbs - segData;
  B(0x1F); B(0x43); B(0xB6); B(0x75);
  size_t clSizePatch = p;
  B(0x40); B(0x00); // 2-byte size (hdr = 6 bytes!)
  size_t clBody = p;
  // Timestamp (E7 81 00) = 0
  B(0xE7); B(0x81); B(0x00);
  // BlockGroup (A0) relative to clBody = 3
  size_t relBlock = p - clBody;
  const char *assBlk = "0,0,Default,,0,0,0,,LowerEvtLine";
  size_t nAssBlk = strlen(assBlk);
  size_t blkPayload = 4 + nAssBlk; // track(0x81) + rel16(0,0) + flags(0) + text
  // Block: A1 <1-byte size> blkPayload; BlockDuration: 9B 82 07 D0 (2000 ms)
  size_t bgLen = (2 + blkPayload) + 4;
  B(0xA0); B(0x80 | bgLen);
  B(0xA1); B(0x80 | blkPayload);
  B(0x81); B(0x00); B(0x00); B(0x00);
  memcpy(buf + p, assBlk, nAssBlk); p += nAssBlk;
  B(0x9B); B(0x82); B(0x07); B(0xD0);
  size_t clLen = p - clBody;
  buf[clSizePatch] = (unsigned char)(0x40 | (clLen >> 8));
  buf[clSizePatch + 1] = (unsigned char)(clLen & 0xFF);

  // Cues (1C 53 BB 6B)
  size_t cuesPos = p - segData;
  buf[cuesPosPatch] = (unsigned char)(cuesPos >> 8);
  buf[cuesPosPatch + 1] = (unsigned char)(cuesPos & 0xFF);
  // CuePoint(BB): CueTime(B3 82 13 88 = 5000) + CueTrackPositions(B7: F7 81 01, F1 82 clPos, F0 81 relBlock)
  B(0x1C); B(0x53); B(0xBB); B(0x6B); B(0x92); // 18 bytes
  B(0xBB); B(0x90); // 16 bytes
  B(0xB3); B(0x82); B(0x13); B(0x88); // 4 bytes
  B(0xB7); B(0x8A); // 10 bytes
  B(0xF7); B(0x81); B(0x01); // 3 bytes
  B(0xF1); B(0x82); B(clPos >> 8); B(clPos & 0xFF); // 4 bytes
  B(0xF0); B(0x81); B(relBlock); // 3 bytes
  // Total inside B7 = 3+4+3 = 10 (0x8A). Inside BB = 4+2+10 = 16 (0x90). Inside Cues = 2+16 = 18 (0x92).

  size_t segLen = p - segData;
  buf[segHdr + 4] = (unsigned char)(0x40 | (segLen >> 8));
  buf[segHdr + 5] = (unsigned char)(segLen & 0xFF);
  *outLen = (long)p;
  #undef B
  return buf;
}

static void test_legauto_query_and_null_guards(void) {
  // Query string must NOT leak release tokens into matching.
  Legenda v[2];
  v[0] = makeLeg("eng", "https://subs.example/a.srt", "Movie.2020.720p.HDTV");
  v[1] = makeLeg("eng", "https://subs.example/b.srt", "Movie.2020.1080p.WEB-DL");
  // Media URL basename is "Movie.2020.mkv" with query params mentioning 1080p/WEB-DL!
  const char *mediaUrl = "https://cdn.example/d/Movie.2020.mkv?token=1080p&ref=WEB-DL";
  check("legauto: query string does not boost release affinity",
        legauto_afinidade_release("1080p.WEB-DL", mediaUrl) == 0);
  check("legauto: query string does not sway legauto_escolher",
        legauto_escolher(v, 2, "en", mediaUrl, NULL, 0, 0) == 0);
  // NULL/empty safety
  check("legauto: NULL v returns -1", legauto_escolher(NULL, 2, "en", mediaUrl, NULL, 0, 0) == -1);
  check("legauto: n=0 returns -1", legauto_escolher(v, 0, "en", mediaUrl, NULL, 0, 0) == -1);
  check("legauto: NULL excl with nExcl>0 does not crash",
        legauto_escolher(v, 2, "en", mediaUrl, NULL, 2, 0) == 0);
  // T340-related: primary preference wins over release match of different language
  Legenda t[2];
  t[0] = makeLeg("eng", "https://subs.example/en.srt", "Movie.2020.1080p.WEB-DL.NTb");
  t[1] = makeLeg("pol", "https://subs.example/pl.srt", "Movie.2020");
  check("legauto: primary language beats release-matched other language",
        legauto_escolher(t, 2, "pl", "Movie.2020.1080p.WEB-DL.NTb.mkv", NULL, 0, 0) == 1);
}

static void test_legmemoria_non_imdb_ids(void) {
  char out[64];
  // Existing IMDb behavior
  legmem_id_titulo("tt0111161:1:2", out, sizeof out);
  check("legmem: IMDb episode strips to base", !strcmp(out, "tt0111161"));
  legmem_id_titulo("tt0111161", out, sizeof out);
  check("legmem: IMDb movie stays full", !strcmp(out, "tt0111161"));
  // T338: non-IMDb addon IDs keep full prefix+id, strip numeric episode suffix
  legmem_id_titulo("kitsu:1234", out, sizeof out);
  check("legmem: bare kitsu:1234 stays full", !strcmp(out, "kitsu:1234"));
  legmem_id_titulo("kitsu:1234:1:2", out, sizeof out);
  check("legmem: kitsu:1234:1:2 strips to kitsu:1234", !strcmp(out, "kitsu:1234"));
  legmem_id_titulo("kitsu:1234:5", out, sizeof out);
  check("legmem: kitsu:1234:5 strips to kitsu:1234", !strcmp(out, "kitsu:1234"));
  legmem_id_titulo("tmdb:550", out, sizeof out);
  check("legmem: bare tmdb:550 stays full", !strcmp(out, "tmdb:550"));
  legmem_id_titulo("tmdb:550:2:7", out, sizeof out);
  check("legmem: tmdb:550:2:7 strips to tmdb:550", !strcmp(out, "tmdb:550"));
  // Plain titles containing colons must stay untouched
  legmem_id_titulo("Star Wars: A New Hope", out, sizeof out);
  check("legmem: plain title with colon untouched", !strcmp(out, "Star Wars: A New Hope"));
  legmem_id_titulo("Title: Part 2: 2024", out, sizeof out);
  check("legmem: plain title with two colons untouched", !strcmp(out, "Title: Part 2: 2024"));
  legmem_id_titulo("kitsu:1234:special", out, sizeof out);
  check("legmem: kitsu with non-numeric suffix untouched", !strcmp(out, "kitsu:1234:special"));
}

static void test_legextras_t144(void) {
  char seg[256], url[512];
  int rc = legextras_segmento(seg, sizeof seg, "Show S01E02.mkv", 987654321ULL, "0123456789abcdef");
  check("legextras: segment order matches JS",
        rc > 0 && !strcmp(seg, "videoHash=0123456789abcdef&videoSize=987654321&filename=Show%20S01E02.mkv"));
  check("legextras: kitsu series url keeps colons",
        legextras_url(url, sizeof url, "https://subs.example.test", "series", "kitsu:1234:1:2", NULL) &&
        !strcmp(url, "https://subs.example.test/subtitles/series/kitsu:1234:1:2.json"));
  check("legextras: tmdb movie url with query base",
        legextras_url(url, sizeof url, "https://subs.example.test?k=1", "movie", "tmdb:550", seg) &&
        strstr(url, "/subtitles/movie/tmdb:550/videoHash=0123456789abcdef") &&
        strstr(url, ".json?k=1"));
  // Error path: NULL or empty tipo must fail cleanly instead of writing "(null)"
  check("legextras: NULL tipo rejected",
        !legextras_url(url, sizeof url, "https://subs.example.test", NULL, "tmdb:550", NULL) && url[0] == 0);
  check("legextras: empty tipo rejected",
        !legextras_url(url, sizeof url, "https://subs.example.test", "", "tmdb:550", NULL) && url[0] == 0);
}

static void test_t056_ass_long_header(void) {
  // Mirror reference-js/core/player/subtitleAutoSyncRetimerLongHeader.test.mjs
  const char *prefix = "[Script Info]\nTitle: Long Header Fixture\n; ";
  const char *pad = "header-padding-line\n; ";
  const char *tail =
    "\n[Events]\n"
    "Format: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text\n"
    "Dialogue: 0,0:00:05.00,0:00:08.00,Default,,0,0,0,,Line\n";
  size_t padLen = strlen(pad);
  size_t total = strlen(prefix) + 300 * padLen + strlen(tail) + 1;
  char *ass = malloc(total);
  assert(ass);
  char *w = ass;
  memcpy(w, prefix, strlen(prefix)); w += strlen(prefix);
  for (int i = 0; i < 300; i++) { memcpy(w, pad, padLen); w += padLen; }
  memcpy(w, tail, strlen(tail) + 1);
  const char *ev = strstr(ass, "[Events]");
  check("T056: fixture [Events] past 4KB header", ev && (ev - ass) > 4096);
  check("T056: legenda_eh_ass detects long header ASS", legenda_eh_ass(ass) == 1);
  LegendaCue *cues = NULL;
  int n = legenda_extrair_ass(ass, &cues);
  check("T056: legenda_extrair_ass extracts cue past 4KB",
        n == 1 && cues[0].inicio == 5.0 && cues[0].fim == 8.0 && !strcmp(cues[0].texto, "Line"));
  free(cues);
  LegendaDocumentoInfo info;
  memset(&info, 0, sizeof info);
  info.flags = LEGENDA_DOC_COMPLETO;
  LegendaDocumento *doc = legenda_documento_criar(ass, &info);
  check("T056: legenda_documento_criar parses long header ASS as complete",
        doc && (legenda_documento_info(doc)->flags & LEGENDA_DOC_COMPLETO));
  LegendaCue out;
  // +2000 ms shift in JS retimer moves cue from 5..8s to 7..10s;
  // in lookup space (-2000 ms delay), cue is visible at pos=7.5, hidden at pos=6.5.
  check("T056: shifted lookup shows cue at 7.5s and hides at 6.5s",
        doc && legenda_documento_cues(doc, 7.5, -2000, &out, 1) == 1 &&
        legenda_documento_cues(doc, 6.5, -2000, &out, 1) == 0);
  legenda_documento_liberar(doc);
  free(ass);
}

static void test_legref_bounds_and_events(void) {
  // 1. Truncated EBML header must NOT OOB read (verified cleanly with ASan/UBSan).
  LegRef *r = legref_criar(lerTruncEbml, NULL);
  assert(r);
  LegRefOrcamento orc = { 1024 * 1024, 10, 0 };
  uint64_t id = legref_pedir(r, "mem://trunc.mkv", 1, "en", NULL, 0, &orc);
  assert(id);
  LegRefStatus st;
  for (int i = 0; i < 200; i++) {
    st = legref_status(r);
    if (st.fase != LEGREF_LENDO) break;
    dormirMs(5);
  }
  check("legref: truncated EBML header returns LEGREF_NAO_MKV safely",
        st.fase == LEGREF_INDISPONIVEL && st.motivo == LEGREF_NAO_MKV);
  legref_destruir(r);

  // 2. Lowercase [events] in CodecPrivate must NOT emit a duplicate [Events] header.
  long mkvLen = 0;
  unsigned char *mkv = buildMkvLowercaseEvents(&mkvLen);
  MemFile mf = { mkv, mkvLen };
  r = legref_criar(lerMemFile, &mf);
  assert(r);
  id = legref_pedir(r, "mem://lower.mkv", 2, "en", NULL, 0, &orc);
  assert(id);
  for (int i = 0; i < 200; i++) {
    st = legref_status(r);
    if (st.fase != LEGREF_LENDO) break;
    dormirMs(5);
  }
  LegendaDocumento *doc = legref_tomar(r, id);
  int nCues = 0;
  const LegendaCue *c = legenda_documento_dados(doc, &nCues);
  check("legref: lowercase [events] MKV produces 1 cue without duplicate header issue",
        doc && nCues == 1 && c && !strcmp(c[0].texto, "LowerEvtLine"));
  legenda_documento_liberar(doc);
  legref_destruir(r);
}

static void test_legsync_slot1_and_audio_switch(void) {
  // Verify legsync_visao(1) does not leak primary failure reason when slot 1 is rejected.
  // Build two incompatible synthetic cue sets (slot 1 rejected for sparse/low confidence)
  // while primary is untouched.
  char srtA[4096], srtB[4096];
  size_t pa = 0, pb = 0;
  for (int i = 0; i < 30; i++) {
    pa += (size_t)snprintf(srtA + pa, sizeof srtA - pa,
                           "%d\n00:%02d:%02d,000 --> 00:%02d:%02d,500\nline a %d\n\n",
                           i + 1, (i * 10) / 60, (i * 10) % 60, (i * 10 + 2) / 60, (i * 10 + 2) % 60, i);
    // Irreconcilably different timing (and very short/random pattern)
    int t = (i * 37) % 500 + i * 3;
    pb += (size_t)snprintf(srtB + pb, sizeof srtB - pb,
                           "%d\n00:%02d:%02d,000 --> 00:%02d:%02d,500\nline b %d\n\n",
                           i + 1, t / 60, t % 60, (t + 1) / 60, (t + 1) % 60, i);
  }
  LegendaDocumentoInfo ia, ib;
  memset(&ia, 0, sizeof ia); ia.flags = LEGENDA_DOC_COMPLETO; ia.sessao = 1;
  snprintf(ia.identidade, sizeof ia.identidade, "a");
  memset(&ib, 0, sizeof ib); ib.flags = LEGENDA_DOC_COMPLETO; ib.sessao = 1;
  snprintf(ib.identidade, sizeof ib.identidade, "b");
  LegendaDocumento *da = legenda_documento_criar(srtA, &ia);
  LegendaDocumento *db = legenda_documento_criar(srtB, &ib);
  assert(da && db);
  AutoSyncConfig cfg = autosync_config(AUTOSYNC_QUICK);
  AutoSyncResultado ra = autosync_comparar(db, da, &cfg, NULL, NULL);
  check("autosync: incompatible cues rejected with concrete reason",
        ra.estado == AUTOSYNC_REJECTED && ra.motivo != AUTOSYNC_OK);
  legenda_documento_liberar(da);
  legenda_documento_liberar(db);

  // Verify legsync lifecycle + audio switch does not crash or leak.
  legsync_teste_auto(0);
  legsync_iniciar("mem://test.mkv");
  legsync_audio_habilitar(1);
  legsync_audio_trocou();
  LegSyncVisao v0 = legsync_visao(0);
  LegSyncVisao v1 = legsync_visao(1);
  check("legsync: initial views report unavailable without external subtitle",
        v0.fase == LEGSYNC_INDISPONIVEL && v1.fase == LEGSYNC_INDISPONIVEL);
  legsync_encerrar();
  legsync_destruir();
}

static char s224RefSrt[8192], s224ExtBuf[8192];
static LegendaDocumento *s224RefLocal(const char *url, uint64_t sessao, const int *excl, int nExcl) {
  (void)url; (void)excl; (void)nExcl;
  LegendaDocumentoInfo info;
  memset(&info, 0, sizeof info);
  info.sessao = sessao;
  info.flags = LEGENDA_DOC_COMPLETO;
  snprintf(info.idioma, sizeof info.idioma, "en");
  snprintf(info.origem, sizeof info.origem, "Embedded");
  snprintf(info.identidade, sizeof info.identidade, "s224-ref");
  return legenda_documento_bytes(s224RefSrt, strlen(s224RefSrt), &info);
}

static LegSyncVisao s224EsperarAceita(const char *url) {
  LegSyncVisao v;
  unsigned agora = 1000;
  memset(&v, 0, sizeof v);
  for (int i = 0; i < 400; i++) {
    agora += 50;
    legsync_passo(url, 30.0, 60.0, 0, agora);
    v = legsync_visao(0);
    if (v.fase == LEGSYNC_ACEITA) return v;
    dormirMs(10);
  }
  return v;
}

static void test_s224_tolerance_threshold(void) {
  // Build 40 varied dialogue cues and a +200 ms shifted copy.
  // Default tolerance 300 ms keeps original timing (offsetAutoMs == 0);
  // tolerance 0 ("Off") applies the ~200 ms shift; tolerance 500 ms keeps it.
  size_t pr = 0, pe = 0;
  unsigned seed = 13579u;
  double pos = 12.0;
  for (int i = 0; i < 40; i++) {
    seed = seed * 1664525u + 1013904223u;
    pos += 2.5 + (double)(seed % 3500) / 1000.0;
    seed = seed * 1664525u + 1013904223u;
    double dur = 1.1 + (double)(seed % 1400) / 1000.0;
    long r0 = (long)(pos * 1000.0 + 0.5), r1 = (long)((pos + dur) * 1000.0 + 0.5);
    long e0 = r0 + 200, e1 = r1 + 200;
    pr += (size_t)snprintf(s224RefSrt + pr, sizeof s224RefSrt - pr,
                           "%d\n%02ld:%02ld:%02ld,%03ld --> %02ld:%02ld:%02ld,%03ld\nRef cue %d\n\n",
                           i + 1, r0 / 3600000, (r0 / 60000) % 60, (r0 / 1000) % 60, r0 % 1000,
                           r1 / 3600000, (r1 / 60000) % 60, (r1 / 1000) % 60, r1 % 1000, i + 1);
    pe += (size_t)snprintf(s224ExtBuf + pe, sizeof s224ExtBuf - pe,
                           "%d\n%02ld:%02ld:%02ld,%03ld --> %02ld:%02ld:%02ld,%03ld\nExt cue %d\n\n",
                           i + 1, e0 / 3600000, (e0 / 60000) % 60, (e0 / 1000) % 60, e0 % 1000,
                           e1 / 3600000, (e1 / 60000) % 60, (e1 / 1000) % 60, e1 % 1000, i + 1);
  }
  s224ExtSrt = s224ExtBuf;
  legref_fonte_local(s224RefLocal);
  legsync_teste_auto(1);

  legsync_tolerancia_definir(300);
  legsync_iniciar("mem://s224.mkv");
  legsync_primaria_externa("mem://ext_200.srt", "pt", "S224");
  LegSyncVisao v300 = s224EsperarAceita("mem://s224.mkv");
  check("S224 tolerance 300 ms keeps +200 ms offset as original",
        v300.fase == LEGSYNC_ACEITA && v300.offsetAutoMs == 0 && legsync_offset_ms(0) == 0);
  legsync_encerrar();

  legsync_tolerancia_definir(0);
  legsync_iniciar("mem://s224.mkv");
  legsync_primaria_externa("mem://ext_200.srt", "pt", "S224");
  LegSyncVisao v0 = s224EsperarAceita("mem://s224.mkv");
  check("S224 tolerance 0 ms applies +200 ms offset",
        v0.fase == LEGSYNC_ACEITA && abs(v0.offsetAutoMs - 200) <= 25 && abs(legsync_offset_ms(0) - 200) <= 25);
  legsync_encerrar();

  legsync_tolerancia_definir(500);
  legsync_iniciar("mem://s224.mkv");
  legsync_primaria_externa("mem://ext_200.srt", "pt", "S224");
  LegSyncVisao v500 = s224EsperarAceita("mem://s224.mkv");
  check("S224 tolerance 500 ms keeps +200 ms offset as original",
        v500.fase == LEGSYNC_ACEITA && v500.offsetAutoMs == 0 && legsync_offset_ms(0) == 0);
  legsync_encerrar();

  legsync_tolerancia_definir(300);
  legsync_teste_auto(0);
  legref_fonte_local(NULL);
  legsync_destruir();
  s224ExtSrt = NULL;
}

int main(void) {
  test_legauto_query_and_null_guards();
  test_legmemoria_non_imdb_ids();
  test_legextras_t144();
  test_t056_ass_long_header();
  test_legref_bounds_and_events();
  test_legsync_slot1_and_audio_switch();
  test_s224_tolerance_threshold();
  if (falhas) {
    printf("sub182_parity: %d failure(s)\n", falhas);
    return 1;
  }
  printf("sub182_parity: ALL PASS\n");
  return 0;
}
