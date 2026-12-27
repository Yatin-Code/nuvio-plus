#ifndef NV_TRAILERMETA_H
#define NV_TRAILERMETA_H
#include "js.h"
#include <string.h>
#include <strings.h>
#include <ctype.h>

// Same six-card bound as the TMDB extras row. Keep signed URLs in memory
// only. The native trailer player has a 1024-byte source buffer.
#define TMETA_MAX 6
typedef struct {
  char yt[12], url[1024], nome[160], descricao[512], mini[1024], tipo[32], idioma[24];
} TrailerMeta;
typedef struct { int n; TrailerMeta itens[TMETA_MAX]; } TrailerLista;

static inline void tmetaTrim(char *s) {
  size_t a = 0, b = strlen(s);
  while (a < b && isspace((unsigned char)s[a])) a++;
  while (b > a && isspace((unsigned char)s[b-1])) b--;
  memmove(s, s+a, b-a);
  s[b-a] = 0;
}

static inline int tmetaHttp(const char *s) {
  int n = !strncasecmp(s, "https://", 8) ? 8 : !strncasecmp(s, "http://", 7) ? 7 : 0;
  if (!n || !s[n] || strchr("/?#", s[n])) return 0;
  for (s += n; *s; s++)
    if ((unsigned char)*s <= 32 || *s == 127 || *s == '\\') return 0;
  return 1;
}

static inline void tmetaYt(const char *s, char id[12]) {
  static const char *const links[] = {"youtube.com/watch?v=", "youtube.com/embed/",
                                       "youtu.be/", "youtube.com/shorts/"};
  const char *chars = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_-";
  if (strlen(s) == 11 && strspn(s, chars) == 11) { memcpy(id, s, 12); return; }
  for (; *s; ++s) {
    if (*s != 'y' && *s != 'Y') continue;
    for (size_t i = 0; i < sizeof links / sizeof *links; ++i) {
      size_t n = strlen(links[i]);
      if (!strncasecmp(s, links[i], n) && strspn(s+n, chars) >= 11) {
        memcpy(id, s+n, 11); id[11] = 0; return;
      }
    }
  }
}

// Advance past a string as well as an object. js_fim only advances on
// containers. Stop on incomplete strings rather than looping forever.
static inline const char *tmetaFim(const char *s) {
  if (*s != '"') return js_fim(s);
  for (++s; *s; ++s) {
    if (*s == '"') return s+1;
    if (*s == '\\' && s[1]) ++s;
  }
  return s;
}

static inline void tmetaCampos(TrailerMeta *x, const char *p, const char *f) {
  char key[1024] = "";
  memset(x, 0, sizeof *x);
  if (*p == '"') {
    if (js_cadeia(p, key, sizeof key)) { tmetaTrim(key); tmetaYt(key, x->yt); }
    return;
  }
#define TMREAD(k,v) do { js_texto_raiz_em(p, f, k, v, sizeof(v)); tmetaTrim(v); } while (0)
  TMREAD("url", x->url);
  if (strlen(x->url) >= sizeof x->url - 1 || !tmetaHttp(x->url)) x->url[0] = 0;
  TMREAD("ytId", key);
  if (!key[0]) TMREAD("youtubeId", key);
  if (!key[0]) TMREAD("source", key);
  if (!key[0] && x->url[0]) strcpy(key, x->url);
  if (!key[0]) TMREAD("link", key);
  tmetaYt(key, x->yt);
  if (x->yt[0]) x->url[0] = 0;
  TMREAD("name", x->nome);
  if (!x->nome[0]) TMREAD("title", x->nome);
  js_texto_linhas(p, f, "description", x->descricao, sizeof x->descricao);
  tmetaTrim(x->descricao);
  if (!x->nome[0] && strlen(x->descricao) < sizeof x->nome) strcpy(x->nome, x->descricao);
  TMREAD("thumbnail", x->mini);
  if (strlen(x->mini) >= sizeof x->mini - 1 || !tmetaHttp(x->mini)) x->mini[0] = 0;
  TMREAD("type", x->tipo);
  TMREAD("lang", x->idioma);
  if (!x->idioma[0]) TMREAD("language", x->idioma);
#undef TMREAD
}

static inline void tmetaLer(const char *body, TrailerLista *out) {
  static const char *const campos[] = {"trailers", "trailerStreams", "trailerYtIds"};
  out->n = 0;
  if (!body) return;
  for (int k = 0; k < 3; k++) {
    const char *p = js_array(body, NULL, campos[k]);
    // Scan additional streams for fallback metadata even when the row is full.
    for (int j = 0; p && j < 128; ++j) {
      const char *f = tmetaFim(p);
      if (f <= p || (p[0] == '{' && f[-1] != '}')) break;
      TrailerMeta x;
      tmetaCampos(&x, p, f);
      p = js_prox(f);
      if (!x.yt[0] && !x.url[0]) continue;
      if (k == 2) strcpy(x.nome, "Trailer");
      int i;
      for (i = 0; i < out->n; i++) {
        TrailerMeta *a = &out->itens[i];
        if (x.yt[0] ? strcmp(a->yt, x.yt) : strcmp(a->url, x.url)) continue;
        if (k == 1 && x.yt[0]) {
          if (!a->nome[0]) strcpy(a->nome, x.nome);
          if (!a->descricao[0]) strcpy(a->descricao, x.descricao);
          if (!a->mini[0]) strcpy(a->mini, x.mini);
        }
        break;
      }
      if (i == out->n && i < TMETA_MAX) out->itens[out->n++] = x;
    }
  }
  for (int i = 0; i < out->n; ++i) {
    TrailerMeta *x = &out->itens[i];
    if (!strcmp(x->descricao, x->nome)) x->descricao[0] = 0;
  }
}

// Native TPK cannot embed YouTube. Select the first playable direct entry.
static inline const TrailerMeta *tmetaDireto(const TrailerLista *l) {
  for (int i = 0; i < l->n; ++i) if (l->itens[i].url[0]) return &l->itens[i];
  return NULL;
}
// Copy a matching published trailer to the UI thread.
int desc_trailer_direto(const char *id, const char *tipo, TrailerMeta *out);
#endif
