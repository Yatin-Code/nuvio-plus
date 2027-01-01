#include "legzip.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <zlib.h>

#define ZIP_LOCAL    0x04034b50u
#define ZIP_CENTRAL  0x02014b50u
#define ZIP_EOCD     0x06054b50u
#define ZIP64_LOCATOR 0x07064b50u
#define LEGZIP_MAX_BYTES (8u * 1024u * 1024u)
#define LEGZIP_MAX_ENTRADAS 256

static const char *const EXTENSOES[] = {
  "srt", "vtt", "webvtt", "ass", "ssa", "ttml", "dfxp"
};

static unsigned le32(const unsigned char *p) {
  return (unsigned)p[0] | ((unsigned)p[1] << 8) | ((unsigned)p[2] << 16) | ((unsigned)p[3] << 24);
}
static unsigned le16(const unsigned char *p) { return (unsigned)p[0] | ((unsigned)p[1] << 8); }

static int comecaCom(const unsigned char *b, size_t n, const unsigned char *sig, size_t k) {
  size_t i;
  if (n < k) return 0;
  for (i = 0; i < k; i++) if (b[i] != sig[i]) return 0;
  return 1;
}

static int extensaoLegenda(const char *nome, size_t n) {
  size_t i, ponto = n;
  char ext[8];
  for (i = n; i > 0; i--) if (nome[i - 1] == '.') { ponto = i - 1; break; }
  if (ponto >= n || n - ponto - 1 >= sizeof ext) return 0;
  memcpy(ext, nome + ponto + 1, n - ponto - 1);
  ext[n - ponto - 1] = 0;
  for (i = 0; ext[i]; i++) ext[i] = (char)tolower((unsigned char)ext[i]);
  for (i = 0; i < (int)(sizeof EXTENSOES / sizeof EXTENSOES[0]); i++)
    if (!strcmp(ext, EXTENSOES[i])) return 1;
  return 0;
}

static int ehSep(char c) { return c == ' ' || c == '.' || c == '_' || c == '-'; }

// Le ate `max` digitos a partir de `p`. Devolve a contagem (>= 1) e escreve o
// valor; 0 se o primeiro caractere nao e digito.
static int leDigitos(const char *p, int max, int *valor) {
  int d = 0, v = 0;
  while (d < max && isdigit((unsigned char)p[d])) { v = v * 10 + (p[d] - '0'); d++; }
  *valor = v;
  return d;
}

// Nome de entrada aproveitavel: o nome do ARQUIVO (o caminho deixa de contar),
// sem o lixo do macOS (._ e __MACOSX) e so com extensao de legenda.
static size_t nomeLegenda(const unsigned char *bruto, size_t n, char *dst, size_t tam) {
  char caminho[512];
  size_t i, arquivo = 0, k;
  if (n >= sizeof caminho || n == 0) return 0;
  memcpy(caminho, bruto, n);
  caminho[n] = 0;
  for (i = 0; i < n; i++) if (caminho[i] == '\\') caminho[i] = '/';
  for (i = 0; caminho[i]; i++) if (caminho[i] == '/') arquivo = i + 1;
  if (!caminho[arquivo]) return 0;
  if (caminho[arquivo] == '.' && caminho[arquivo + 1] == '_') return 0;
  if (strstr(caminho, "__MACOSX")) return 0;   // o web testa cada segmento; um so basta
  k = n - arquivo;
  if (!extensaoLegenda(caminho + arquivo, k)) return 0;
  if (k >= tam) k = tam - 1;
  memcpy(dst, caminho + arquivo, k);
  dst[k] = 0;
  return k;
}

// s(\d{1,2})[ ._-]*e(\d{1,3})(?:[ ._-]*e(\d{1,3}))? com a borda do web
// ((?:^|[^a-z0-9]) antes e (?![0-9]) depois de cada numero). Achou: devolve 1
// e preenche temporada (>= 0) e os episodios (1 ou 2).
static int tagSxe(const char *s, int *temporada, int *eps, int *nEps) {
  size_t i;
  for (i = 0; s[i]; i++) {
    size_t p;
    int d1, v1;
    if ((s[i] != 's' && s[i] != 'S')) continue;
    if (i > 0 && isalnum((unsigned char)s[i - 1])) continue;
    p = i + 1;
    while (ehSep(s[p])) p++;
    d1 = leDigitos(s + p, 2, &v1);
    for (; d1 >= 1; d1--) {
      size_t q = p + (size_t)d1;
      int d2, v2;
      if (isdigit((unsigned char)s[q])) continue;          // (?![0-9]) da temporada
      while (ehSep(s[q])) q++;
      if (s[q] != 'e' && s[q] != 'E') continue;
      q++;
      d2 = leDigitos(s + q, 3, &v2);
      for (; d2 >= 1; d2--) {
        size_t r = q + (size_t)d2;
        int d3, v3;
        if (isdigit((unsigned char)s[r])) continue;        // (?![0-9]) do episodio
        *temporada = v1;
        eps[0] = v2;
        *nEps = 1;
        r = q + (size_t)d2;
        while (ehSep(s[r])) r++;
        if (s[r] == 'e' || s[r] == 'E') {   // o [ ._-]* do web pode ser vazio
          d3 = leDigitos(s + r + 1, 3, &v3);
          if (d3 >= 1 && !isdigit((unsigned char)s[r + 1 + (size_t)d3])) {
            eps[1] = v3;
            *nEps = 2;
          }
        }
        return 1;
      }
    }
  }
  return 0;
}

// (\d{1,2})x(\d{2,3}) com a ancoragem [^0-9] antes e (?![0-9]) depois.
static int tagCross(const char *s, int *temporada, int *eps, int *nEps) {
  size_t i;
  for (i = 0; s[i]; i++) {
    int d1, v1, d2, v2;
    if (i > 0 && isdigit((unsigned char)s[i - 1])) continue;
    d1 = leDigitos(s + i, 2, &v1);
    for (; d1 >= 1; d1--) {
      size_t q = i + (size_t)d1;
      int d;
      if (s[q] != 'x' && s[q] != 'X') continue;
      q++;
      d2 = leDigitos(s + q, 3, &v2);
      for (; d2 >= 2; d2--) {
        if (isdigit((unsigned char)s[q + (size_t)d2])) continue;
        *temporada = v1;
        eps[0] = v2;
        *nEps = 1;
        return 1;
      }
      d = d2;   // sem casamento neste tamanho: tenta menos digitos do x
      (void)d;
    }
  }
  return 0;
}

// (?:episode|ep|e)[ ._-]?(\d{1,3}) com \b antes (o web: (?:^|[^a-z0-9])) e
// (?![0-9]) depois. "EP03", "e.03", "episode 3".
static int tagSoEp(const char *s, int *eps, int *nEps) {
  size_t i;
  for (i = 0; s[i]; i++) {
    size_t p;
    int d, v;
    if (s[i] != 'e' && s[i] != 'E') continue;
    if (i > 0 && isalnum((unsigned char)s[i - 1])) continue;
    p = i + 1;
    if (s[p] == 'p' || s[p] == 'P') p++;   // [eE][pP]?
    while (ehSep(s[p])) p++;
    d = leDigitos(s + p, 3, &v);
    for (; d >= 1; d--) {
      if (isdigit((unsigned char)s[p + (size_t)d])) continue;
      eps[0] = v;
      *nEps = 1;
      return 1;
    }
  }
  return 0;
}

static int tagDoNome(const char *nome, int *temporada, int *eps, int *nEps) {
  *temporada = -1;
  *nEps = 0;
  if (tagSxe(nome, temporada, eps, nEps)) return 1;
  if (tagCross(nome, temporada, eps, nEps)) return 1;
  return tagSoEp(nome, eps, nEps);
}

// Metade do web (pako.inflateRaw): raw deflate, com teto de expansao.
static unsigned char *inflar(const unsigned char *dados, size_t n, size_t esperado,
                             size_t *nSaida, int *estourou) {
  z_stream z;
  unsigned char *saida;
  size_t cap = esperado && esperado <= LEGZIP_MAX_BYTES ? esperado : 4096;
  int rc;
  if (esperado > LEGZIP_MAX_BYTES) { *estourou = 1; return NULL; }
  saida = malloc(cap);
  if (!saida) return NULL;
  memset(&z, 0, sizeof z);
  rc = inflateInit2(&z, -15);
  if (rc != Z_OK) { free(saida); return NULL; }
  z.next_in = (Bytef *)(size_t)(const void *)dados;   // const-safe para a API do zlib
  z.avail_in = (uInt)n;
  {
    size_t total = 0;
    for (;;) {
      unsigned char *maior;
      if (total == cap) {
        if (cap >= LEGZIP_MAX_BYTES) { *estourou = 1; break; }
        cap = cap * 2 > LEGZIP_MAX_BYTES ? LEGZIP_MAX_BYTES : cap * 2;
        maior = realloc(saida, cap);
        if (!maior) break;
        saida = maior;
      }
      z.next_out = saida + total;
      z.avail_out = (uInt)(cap - total);
      rc = inflate(&z, Z_NO_FLUSH);
      total = cap - z.avail_out;
      if (rc == Z_STREAM_END) {
        inflateEnd(&z);
        *nSaida = total;
        return saida;
      }
      if (rc != Z_OK) break;
      if (z.avail_in == 0 && z.avail_out > 0) break;   // entrada acabou sem fim
    }
  }
  inflateEnd(&z);
  free(saida);
  return NULL;
}

int legzip_extrair(const unsigned char *dados, size_t n, int temporada, int episodio,
                   unsigned char **saida, size_t *nSaida,
                   char *nome, size_t tamNome, LegZipResultado *motivo) {
  static const unsigned char RAR[6] = { 0x52, 0x61, 0x72, 0x21, 0x1a, 0x07 };
  static const unsigned char SETEZ[6] = { 0x37, 0x7a, 0xbc, 0xaf, 0x27, 0x1c };
  static const unsigned char ZIPL[4] = { 0x50, 0x4b, 0x03, 0x04 };
  static const unsigned char ZIPE[4] = { 0x50, 0x4b, 0x05, 0x06 };
  unsigned char *bytes[LEGZIP_MAX_ENTRADAS];
  size_t tams[LEGZIP_MAX_ENTRADAS];
  char nomes[LEGZIP_MAX_ENTRADAS][200];
  int nAchados = 0, i;
  size_t eocd, cursor, expandidos = 0;
  unsigned contagem;

  if (motivo) *motivo = LEGZIP_NAO_ARQUIVO;
  if (!dados || n < 4 || !saida || !nSaida) return LEGZIP_NAO_ARQUIVO;
  if (comecaCom(dados, n, RAR, 6) || comecaCom(dados, n, SETEZ, 6)) {
    if (motivo) *motivo = LEGZIP_FORMATO;
    return LEGZIP_FORMATO;
  }
  if (!comecaCom(dados, n, ZIPL, 4) && !comecaCom(dados, n, ZIPE, 4))
    return LEGZIP_NAO_ARQUIVO;
  if (n > LEGZIP_MAX_BYTES) { if (motivo) *motivo = LEGZIP_GRANDE; return LEGZIP_GRANDE; }

  {
    size_t minimo = n > 65557 ? n - 65557 : 0;
    int achou = 0;
    if (n >= 22) {
      for (eocd = n - 22; ; eocd--) {
        if (le32(dados + eocd) == ZIP_EOCD) { achou = 1; break; }
        if (eocd == minimo) break;
      }
    }
    if (!achou) { if (motivo) *motivo = LEGZIP_SEM_LEGENDA; return LEGZIP_SEM_LEGENDA; }
    if (eocd >= 20 && le32(dados + eocd - 20) == ZIP64_LOCATOR) {
      if (motivo) *motivo = LEGZIP_FORMATO;
      return LEGZIP_FORMATO;
    }
    contagem = le16(dados + eocd + 10);
    cursor = le32(dados + eocd + 16);
  }
  for (i = 0; i < (int)contagem && i < LEGZIP_MAX_ENTRADAS; i++) {
    unsigned bandeiras, metodo, tamComp, tamReal, nomeN, extraN, comentN, localOff;
    size_t nomeTam, inicioDados;
    char nome[200];
    if (cursor + 46 > n || le32(dados + cursor) != ZIP_CENTRAL) {
      if (motivo) *motivo = LEGZIP_SEM_LEGENDA;
      return LEGZIP_SEM_LEGENDA;
    }
    bandeiras = le16(dados + cursor + 8);
    metodo    = le16(dados + cursor + 10);
    tamComp   = le32(dados + cursor + 20);
    tamReal   = le32(dados + cursor + 24);
    nomeN     = le16(dados + cursor + 28);
    extraN    = le16(dados + cursor + 30);
    comentN   = le16(dados + cursor + 32);
    localOff  = le32(dados + cursor + 42);
    nomeTam = nomeLegenda(dados + cursor + 46, nomeN, nome, sizeof nome);
    cursor += 46u + nomeN + extraN + comentN;
    if (!nomeTam || (bandeiras & 0x1)) continue;
    if (metodo != 0 && metodo != 8) continue;
    if ((size_t)localOff + 30 > n || le32(dados + localOff) != ZIP_LOCAL) continue;
    {
      unsigned nomeLocal = le16(dados + localOff + 26);
      unsigned extraLocal = le16(dados + localOff + 28);
      inicioDados = (size_t)localOff + 30u + nomeLocal + extraLocal;
    }
    if (inicioDados + tamComp > n) continue;
    if (expandidos + tamReal > LEGZIP_MAX_BYTES) {
      if (motivo) *motivo = LEGZIP_GRANDE;
      return LEGZIP_GRANDE;
    }
    {
      unsigned char *dadosEntrada = NULL;
      size_t tamEntrada = 0;
      int estourou = 0;
      if (metodo == 0) {
        dadosEntrada = malloc(tamComp ? tamComp : 1);
        if (dadosEntrada) { memcpy(dadosEntrada, dados + inicioDados, tamComp); tamEntrada = tamComp; }
      } else {
        dadosEntrada = inflar(dados + inicioDados, tamComp, tamReal, &tamEntrada, &estourou);
      }
      if (estourou) { free(dadosEntrada); if (motivo) *motivo = LEGZIP_GRANDE; return LEGZIP_GRANDE; }
      if (!dadosEntrada) continue;
      expandidos += tamEntrada;
      if (expandidos > LEGZIP_MAX_BYTES) {
        free(dadosEntrada);
        if (motivo) *motivo = LEGZIP_GRANDE;
        return LEGZIP_GRANDE;
      }
      bytes[nAchados] = dadosEntrada;
      tams[nAchados] = tamEntrada;
      snprintf(nomes[nAchados], sizeof nomes[0], "%s", nome);
      nAchados++;
    }
  }
  if (!nAchados) { if (motivo) *motivo = LEGZIP_SEM_LEGENDA; return LEGZIP_SEM_LEGENDA; }

  if (nAchados == 1) i = 0;
  else if (episodio > 0) {
    int casadas[LEGZIP_MAX_ENTRADAS], nCasadas = 0, melhor;
    for (i = 0; i < nAchados; i++) {
      int t = -1, eps[2] = { -1, -1 }, nEps = 0, kk, casa = 0;
      if (!tagDoNome(nomes[i], &t, eps, &nEps)) continue;
      for (kk = 0; kk < nEps; kk++)
        if (eps[kk] == episodio && (t < 0 || temporada < 0 || t == temporada)) casa = 1;
      if (casa) casadas[nCasadas++] = i;
    }
    if (!nCasadas) { if (motivo) *motivo = LEGZIP_SEM_LEGENDA; return LEGZIP_SEM_LEGENDA; }
    melhor = casadas[0];
    for (i = 1; i < nCasadas; i++) if (tams[casadas[i]] > tams[melhor]) melhor = casadas[i];
    i = melhor;
  } else {
    int melhor = 0;
    for (i = 1; i < nAchados; i++) if (tams[i] > tams[melhor]) melhor = i;
    i = melhor;
  }
  *saida = bytes[i];
  *nSaida = tams[i];
  if (nome && tamNome) snprintf(nome, tamNome, "%s", nomes[i]);
  if (motivo) *motivo = LEGZIP_OK;
  return LEGZIP_OK;
}
