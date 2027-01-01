#include "nextarq.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

// Os tres padroes do web (filenameEpisodeMatcher.js), sem lookbehind para os
// motores antigos de TV:
//   sxe   = /([sS])([\s._-]*)(\d{1,3})([\s._-]*)([eE])([\s._-]*)(\d{1,4})/
//   cross = /(^|[^0-9])(\d{1,2})([xX])(\d{1,4})/
//   soEp  = /\b([eE][pP]?)([.\s]?)(\d{1,4})\b/
// Esquerda primeiro; em cada inicio, a maior sequencia de digitos antes de
// recuar (o mesmo greedy com backtrack do motor). Separador e digito nao se
// confundem, so a contagem de digitos recua. Como no exec do web, o PRIMEIRO
// casamento de cada padrao e o unico: se ele nao for o episodio atual, o
// proximo padrao tenta — os seguintes do mesmo padrao, nao.

static int ehSep(int c) {
  return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\v' ||
         c == '\f' || c == '.' || c == '_' || c == '-';
}
static int ehPalavra(int c) { return isalnum(c) || c == '_'; }   // \w do JS

typedef struct {
  size_t ini;              // inicio do casamento (cross: a ancoragem ^|[^0-9])
  int d1, d2;              // digitos de cada numero
  size_t n1Ini, n2Ini;     // onde cada numero comeca
  int t, e;                // os dois numeros
  size_t sep1, sep2, sep3; // comprimento de cada separador (sxe)
  size_t pref;             // cross: 1 se o casamento inclui o caractere anterior
  size_t epLen, epSep;     // soEp: comprimento de "e"/"ep" e do separador
} Casa;

static int numDe(const char *n, size_t ini, int digitos) {
  char tmp[8];
  if (digitos <= 0 || digitos > 7) return -1;
  memcpy(tmp, n + ini, (size_t)digitos);
  tmp[digitos] = 0;
  return atoi(tmp);
}

// "04" com 2 digitos -> "05"; "5" com 1 -> "5"; 100 com 2 -> "100" (nunca corta,
// o padStart do web so enche com zero a esquerda).
static size_t pad(int valor, int digitos, char *dst, size_t livre) {
  char num[16];
  int n = snprintf(num, sizeof num, "%0*d", digitos, valor);
  if (n < 0 || (size_t)n >= livre) return 0;
  memcpy(dst, num, (size_t)n);
  return (size_t)n;
}

static int achaSxe(const char *n, Casa *m) {
  size_t i;
  for (i = 0; n[i]; i++) {
    size_t p;
    int d1;
    if (n[i] != 's' && n[i] != 'S') continue;
    p = i + 1;
    m->sep1 = 0;
    while (ehSep((unsigned char)n[p])) { p++; m->sep1++; }
    m->n1Ini = p;
    d1 = 0;
    while (d1 < 3 && isdigit((unsigned char)n[p])) { p++; d1++; }
    for (; d1 >= 1; d1--) {
      size_t q = m->n1Ini + (size_t)d1;
      int d2;
      m->sep2 = 0;
      while (ehSep((unsigned char)n[q])) { q++; m->sep2++; }
      if (n[q] != 'e' && n[q] != 'E') continue;
      q++;
      m->sep3 = 0;
      while (ehSep((unsigned char)n[q])) { q++; m->sep3++; }
      m->n2Ini = q;
      d2 = 0;
      while (d2 < 4 && isdigit((unsigned char)n[q])) { q++; d2++; }
      if (!d2) continue;
      m->ini = i;
      m->d1 = d1;
      m->d2 = d2;
      m->t = numDe(n, m->n1Ini, d1);
      m->e = numDe(n, m->n2Ini, d2);
      return 1;
    }
  }
  return 0;
}

static int achaCross(const char *n, Casa *m) {
  size_t i;
  for (i = 0; n[i]; i++) {
    size_t p;
    int d1;
    if (i > 0 && isdigit((unsigned char)n[i - 1])) continue;   // [^0-9] ou inicio
    p = i;
    d1 = 0;
    while (d1 < 2 && isdigit((unsigned char)n[p])) { p++; d1++; }
    for (; d1 >= 1; d1--) {
      size_t q = i + (size_t)d1;
      int d2;
      if (n[q] != 'x' && n[q] != 'X') continue;
      q++;
      d2 = 0;
      while (d2 < 4 && isdigit((unsigned char)n[q])) { q++; d2++; }
      if (!d2) continue;
      m->pref = i > 0 ? 1 : 0;
      m->ini = i - m->pref;
      m->n1Ini = i;
      m->n2Ini = q - (size_t)d2;
      m->d1 = d1;
      m->d2 = d2;
      m->t = numDe(n, i, d1);
      m->e = numDe(n, m->n2Ini, d2);
      return 1;
    }
  }
  return 0;
}

static int achaSoEp(const char *n, Casa *m) {
  size_t i;
  for (i = 0; n[i]; i++) {
    size_t p;
    if (n[i] != 'e' && n[i] != 'E') continue;
    if (i > 0 && ehPalavra((unsigned char)n[i - 1])) continue;   // \b antes
    p = i + 1;
    m->epLen = 1;
    if (n[p] == 'p' || n[p] == 'P') { p++; m->epLen = 2; }
    m->epSep = 0;
    if (n[p] == '.' || ehSep((unsigned char)n[p])) { p++; m->epSep = 1; }
    m->n2Ini = p;
    {
      // \d{1,4} greedy com o \b depois: recua ate achar a borda da palavra.
      int tenta = 0;
      while (tenta < 4 && isdigit((unsigned char)n[p + (size_t)tenta])) tenta++;
      for (; tenta >= 1; tenta--) {
        char depois = n[p + (size_t)tenta];
        if (depois && ehPalavra((unsigned char)depois)) continue;
        m->ini = i;
        m->d2 = tenta;
        m->e = numDe(n, m->n2Ini, tenta);
        return 1;
      }
    }
  }
  return 0;
}

static int vazio(const char *s) {
  for (; *s; s++) if (!isspace((unsigned char)*s)) return 0;
  return 1;
}

// Monta `dst` = prefixo + pecas + o que sobra do nome. `pecas` ja vem com os
// tokens reescritos; o corte do casamento e [ini, fim).
static int montar(const char *nome, const Casa *m, size_t fim,
                  const char *token, size_t tokenLen,
                  char *dst, unsigned tam) {
  size_t resto = strlen(nome + fim);
  if ((size_t)m->ini + tokenLen + resto + 1 > (size_t)tam) return 0;
  memcpy(dst, nome, (size_t)m->ini);
  memcpy(dst + m->ini, token, tokenLen);
  memcpy(dst + m->ini + tokenLen, nome + fim, resto + 1);
  return 1;
}

int nextarq_construir(const char *nome, int tAtual, int eAtual,
                      int tProx, int eProx, char *dst, unsigned tam) {
  Casa m;
  char token[64];
  size_t k = 0, fim;
  int tNovo;
  if (!nome || vazio(nome) || !dst || !tam) return 0;
  tNovo = tProx < 0 ? tAtual : tProx;
  if (achaSxe(nome, &m) && tAtual >= 0 && m.t == tAtual && m.e == eAtual) {
    if (m.sep1 > 8 || m.sep2 > 8 || m.sep3 > 8) return 0;
    token[k++] = nome[m.ini];                              // o 's'/'S'
    memcpy(token + k, nome + m.ini + 1, m.sep1); k += m.sep1;
    k += pad(tNovo, m.d1, token + k, sizeof token - k);
    if (!k) return 0;
    memcpy(token + k, nome + m.n1Ini + m.d1, m.sep2); k += m.sep2;
    token[k++] = nome[m.n1Ini + m.d1 + m.sep2];            // o 'e'/'E'
    memcpy(token + k, nome + m.n1Ini + m.d1 + m.sep2 + 1, m.sep3); k += m.sep3;
    k += pad(eProx, m.d2, token + k, sizeof token - k);
    if (!k) return 0;
    fim = m.n2Ini + (size_t)m.d2;
    return montar(nome, &m, fim, token, k, dst, tam);
  }
  if (achaCross(nome, &m) && tAtual >= 0 && m.t == tAtual && m.e == eAtual) {
    if (m.pref) token[k++] = nome[m.ini];                  // o caractere antes
    k += pad(tNovo, m.d1, token + k, sizeof token - k);
    if (!k) return 0;
    token[k++] = nome[m.n1Ini + m.d1];                     // o 'x'/'X'
    k += pad(eProx, m.d2, token + k, sizeof token - k);
    if (!k) return 0;
    fim = m.n2Ini + (size_t)m.d2;
    return montar(nome, &m, fim, token, k, dst, tam);
  }
  if (achaSoEp(nome, &m) && m.e == eAtual) {
    memcpy(token + k, nome + m.ini, m.epLen); k += m.epLen;   // "E"/"EP"
    if (m.epSep) token[k++] = nome[m.ini + m.epLen];          // "." ou espaco
    k += pad(eProx, m.d2, token + k, sizeof token - k);
    if (!k) return 0;
    fim = m.n2Ini + (size_t)m.d2;
    return montar(nome, &m, fim, token, k, dst, tam);
  }
  return 0;
}

int nextarq_extrair(const char *nome, int *temporada, int *episodio) {
  Casa m;
  if (!nome || vazio(nome)) return 0;
  if (achaSxe(nome, &m) || achaCross(nome, &m)) {
    if (temporada) *temporada = m.t;
    if (episodio) *episodio = m.e;
    return 1;
  }
  if (achaSoEp(nome, &m)) {
    if (temporada) *temporada = -1;
    if (episodio) *episodio = m.e;
    return 1;
  }
  return 0;
}

int nextarq_igual(const char *a, const char *b) {
  size_t na, nb;
  if (!a || !b) return 0;
  while (*a && isspace((unsigned char)*a)) a++;
  while (*b && isspace((unsigned char)*b)) b++;
  na = strlen(a);
  nb = strlen(b);
  while (na && isspace((unsigned char)a[na - 1])) na--;
  while (nb && isspace((unsigned char)b[nb - 1])) nb--;
  if (!na || !nb || na != nb) return 0;
  return !strncasecmp(a, b, na);
}
