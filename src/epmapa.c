#include "epmapa.h"
#include <ctype.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Janela de casamento por data de exibicao (AirDateMatcher): dois episodios
// casam quando cada um e o UNICO da outra lista exibido em 60 h, e um VIZINHO
// tambem casa ao lado. Sem casamento proprio, o episodio segue o confirmado
// mais proximo, ate 30 posicoes.
#define AR_JANELA_MS (60LL * 60 * 60 * 1000)
#define AR_ANCORAGEM 30

// --- titulo normalizado ------------------------------------------------------
//
// toLowerCase, tudo que nao e [a-z0-9] vira espaco, espacos colapsados
// (normalizeEpisodeTitle). O cache do web e so performance; aqui calcula na
// hora, listas deste porte.
int epmapa_titulo_norm(const char *titulo, char *dst, size_t tam) {
  size_t n = 0;
  int espaco = 1;   // ja "podado" no inicio
  const char *s;
  if (!dst || !tam) return 0;
  dst[0] = 0;
  if (!titulo) return 1;
  for (s = titulo; *s; s++) {
    unsigned char c = (unsigned char)*s;
    if (isalnum(c)) {
      if (n + 1 >= tam) break;                 // trunca como o resto do app
      if (espaco && n > 0) dst[n++] = ' ';
      espaco = 0;
      dst[n++] = (char)tolower(c);
    } else {
      espaco = 1;                              // separador: um espaco, nao dois
    }
  }
  dst[n] = 0;
  return 1;
}

// "episode|ep|e <digitos>" repete o numero: nunca prova um casamento.
int epmapa_titulo_util(const char *tituloNorm) {
  const char *s = tituloNorm;
  const char *num;
  if (!s || !*s) return 0;
  if (!strncmp(s, "episode ", 8)) num = s + 8;
  else if (!strncmp(s, "ep ", 3)) num = s + 3;
  else if (!strncmp(s, "e ", 2)) num = s + 2;
  else return 1;
  if (*num < '0' || *num > '9') return 1;      // so recusa numero puro
  for (; *num >= '0' && *num <= '9'; num++) {}
  return *num != 0 ? 1 : 0;
}

// --- data de exibicao ---------------------------------------------------------
//
// Instante ISO-8601 ("T" EXIGE zona Z ou +hh:mm) ou data solta (meia-noite
// UTC), a regra do parseEpisodeAiredAtMs do web. 0 = invalido/ausente.
static int doisDigitos(const char *s) {
  if (s[0] < '0' || s[0] > '9' || s[1] < '0' || s[1] > '9') return -1;
  return (s[0] - '0') * 10 + (s[1] - '0');
}

// Dias desde 1970-01-01 (algoritmo de Howard Hinnant, domínio proleptico).
static long long diasDaEpoca(int ano, int mes, int dia) {
  long long y = ano;
  long long era, yoe, doe;
  y -= mes <= 2;
  era = (y >= 0 ? y : y - 399) / 400;
  yoe = y - era * 400;
  doe = (153LL * (mes + (mes > 2 ? -3 : 9)) + 2) / 5 + dia - 1;
  doe = doe + yoe * 365 + yoe / 4 - yoe / 100;
  return era * 146097LL + doe - 719468LL;
}

long long epmapa_ar_ms(const char *valor) {
  int ano, mes, dia, hh = 0, mm = 0, ss = 0;
  long long ms;
  const char *s = valor;
  if (!s || !*s) return 0;
  while (*s == ' ' || *s == '\t') s++;
  ano = doisDigitos(s) * 100 + doisDigitos(s + 2);
  if (s[4] != '-') return 0;
  mes = doisDigitos(s + 5);
  if (mes < 1 || mes > 12 || s[7] != '-') return 0;
  dia = doisDigitos(s + 8);
  if (dia < 1 || dia > 31) return 0;
  s += 10;
  if (!*s) return diasDaEpoca(ano, mes, dia) * 86400000LL;   // data solta
  if (*s != 'T' && *s != 't') return 0;
  s++;
  hh = doisDigitos(s);
  if (hh < 0 || hh > 23 || s[2] != ':') return 0;
  mm = doisDigitos(s + 3);
  if (mm < 0 || mm > 59 || s[5] != ':') return 0;
  ss = doisDigitos(s + 6);
  if (ss < 0 || ss > 60) return 0;
  s += 8;
  ms = 0;
  if (*s == '.') {                     // fracao de 1 a 9 digitos -> ms
    int dig = 0;
    long long esc = 100;
    s++;
    while (*s >= '0' && *s <= '9' && dig < 3) { ms += (*s++ - '0') * esc; esc /= 10; dig++; }
    while (*s >= '0' && *s <= '9') s++;  // digitos demais: sub-ms, ignora
  }
  if (*s == 'Z' || *s == 'z') s++;
  else if (*s == '+' || *s == '-') {   // +hh:mm (o web tambem aceita -00:00)
    int zh = doisDigitos(s + 1), zm;
    long long delta;
    if (zh < 0 || zh > 18 || s[3] != ':') return 0;
    zm = doisDigitos(s + 4);
    if (zm < 0 || zm > 59) return 0;
    delta = ((long long)zh * 60 + zm) * 60000LL;
    ms += *s == '+' ? -delta : delta;
    s += 6;
  } else {
    return 0;                          // "T" sem zona: invalido
  }
  if (*s) return 0;                    // nada pode sobrar
  return diasDaEpoca(ano, mes, dia) * 86400000LL + hh * 3600000LL +
         mm * 60000LL + ss * 1000LL + ms;
}

// --- comparadores e ordem -----------------------------------------------------
static int entradaValida(const EmapaEp *e) {
  return e && e->temporada > 0 && e->episodio > 0;
}

static int comparar(const void *x, const void *y) {
  const EmapaEp *a = (const EmapaEp *)x, *b = (const EmapaEp *)y;
  if (a->temporada != b->temporada) return a->temporada - b->temporada;
  return a->episodio - b->episodio;
}

// Copia ordenada (sortEpisodes) em bloco proprio (dono libera); devolve o
// numero de entradas validas, ou -1 sem memoria. Listas de novelas passam de
// mil episodios: sem teto.
static int ordenar(const EmapaEp *lista, int n, EmapaEp **dst) {
  EmapaEp *v;
  int i, m = 0;
  *dst = NULL;
  if (n <= 0) return 0;
  v = (EmapaEp *)malloc(sizeof *v * (size_t)n);
  if (!v) return -1;
  for (i = 0; i < n; i++)
    if (entradaValida(&lista[i])) v[m++] = lista[i];
  if (m <= 0) { free(v); return 0; }
  qsort(v, (size_t)m, sizeof *v, comparar);
  *dst = v;
  return m;
}

static int contarTemporadas(const EmapaEp *l, int n, int *temporadas, int *contagens, int max) {
  int i, t = 0;
  for (i = 0; i < n; i++) {
    int k;
    if (!entradaValida(&l[i])) continue;
    for (k = 0; k < t; k++)
      if (temporadas[k] == l[i].temporada) break;
    if (k == t) {
      if (t >= max) continue;
      temporadas[t] = l[i].temporada; contagens[t] = 0; t++;
    }
    contagens[k]++;
  }
  return t;
}

int epmapa_mesma_estrutura(const EmapaEp *a, int na, const EmapaEp *b, int nb) {
  int ta[64], ca[64], tb[64], cb[64];
  int qa = contarTemporadas(a, na, ta, ca, 64);
  int qb = contarTemporadas(b, nb, tb, cb, 64);
  int i, k;
  if (qa != qb) return 0;
  for (i = 0; i < qa; i++) {
    for (k = 0; k < qb; k++) if (tb[k] == ta[i]) break;
    if (k == qb || cb[k] != ca[i]) return 0;
  }
  return 1;
}

int epmapa_mesmos_numeros(const EmapaEp *a, int na, const EmapaEp *b, int nb) {
  int ta[64], tb[64], ca[64], cb[64], qa, qb, i, k;
  qa = contarTemporadas(a, na, ta, ca, 64);
  qb = contarTemporadas(b, nb, tb, cb, 64);
  if (qa != qb) return 0;
  for (i = 0; i < qa; i++) {             // temporadas em ordem de aparicao, so
    for (k = 0; k < qb; k++) if (tb[k] == ta[i]) break;
    if (k == qb) return 0;
  }
  // A MESMA ORDEM: o web ordena as chaves antes de comparar.
  for (i = 1; i < qa; i++) { int v = ta[i], c = ca[i], j = i - 1;
    while (j >= 0 && ta[j] > v) { ta[j + 1] = ta[j]; ca[j + 1] = ca[j]; j--; }
    ta[j + 1] = v; ca[j + 1] = c; }
  for (i = 1; i < qb; i++) { int v = tb[i], c = cb[i], j = i - 1;
    while (j >= 0 && tb[j] > v) { tb[j + 1] = tb[j]; cb[j + 1] = cb[j]; j--; }
    tb[j + 1] = v; cb[j + 1] = c; }
  for (i = 0; i < qa; i++) if (ta[i] != tb[i]) return 0;
  return 1;
}

// --- casador por data de exibicao (AirDateMatcher) -----------------------------
typedef struct {
  long long ar;
  int indice;
} ArOrd;

typedef struct {
  ArOrd *ord;
  int n;
} ArIndice;

// Devolve 0 ok, -1 sem memoria.
static int arIndice(const EmapaEp *l, int n, ArIndice *ix) {
  int i;
  ix->ord = NULL;
  ix->n = 0;
  if (n <= 0) return 0;
  ix->ord = (ArOrd *)malloc(sizeof *ix->ord * (size_t)n);
  if (!ix->ord) return -1;
  for (i = 0; i < n; i++)
    if (l[i].arMs > 0) { ix->ord[ix->n].ar = l[i].arMs; ix->ord[ix->n].indice = i; ix->n++; }
  // Ordena por arMs (as entradas de cada lista ja vem ordenadas por T/E; o
  // desempate pelo indice de lista preserva a ordem estavel do JS).
  for (i = 1; i < ix->n; i++) {
    ArOrd v = ix->ord[i]; int j = i - 1;
    while (j >= 0 && ix->ord[j].ar > v.ar) { ix->ord[j + 1] = ix->ord[j]; j--; }
    ix->ord[j + 1] = v;
  }
  return 0;
}

// Os indices das entradas da lista exibidas dentro da janela de 60 h.
static int arDentro(const ArIndice *ix, long long ar, int *saida, int max) {
  int i, m = 0;
  for (i = 0; i < ix->n && m < max; i++)
    if (ix->ord[i].ar >= ar - AR_JANELA_MS && ix->ord[i].ar <= ar + AR_JANELA_MS)
      saida[m++] = ix->ord[i].indice;
  return m;
}

typedef struct {
  const EmapaEp *fonte, *alvo;
  int nFonte, nAlvo;
  ArIndice ixFonte, ixAlvo;
} ArCasador;

// O unico alvo na janela de `indice`, se a fonte tambem e unica para ele.
static int arCandidato(ArCasador *c, int indice) {
  int dentroA[8], dentroB[8], na, nb, alvo;
  long long arFonte, arAlvo;
  if (indice < 0 || indice >= c->nFonte) return -1;
  arFonte = c->fonte[indice].arMs;
  if (arFonte <= 0) return -1;
  na = arDentro(&c->ixAlvo, arFonte, dentroA, 8);
  if (na != 1) return -1;
  alvo = dentroA[0];
  arAlvo = c->alvo[alvo].arMs;
  if (arAlvo <= 0) return -1;
  nb = arDentro(&c->ixFonte, arAlvo, dentroB, 8);
  if (nb != 1 || dentroB[0] != indice) return -1;
  return alvo;
}

// Confirmado: o candidato e unico dos dois lados E um vizinho casa ao lado.
static int arConfirmado(ArCasador *c, int indice) {
  int alvo = arCandidato(c, indice);
  if (alvo < 0) return -1;
  if (arCandidato(c, indice - 1) == alvo - 1 || arCandidato(c, indice + 1) == alvo + 1)
    return alvo;
  return -1;
}

// Ancora no confirmado mais proximo (ate 30 posicoes) e segue o deslocamento.
static int arAncorado(ArCasador *c, int indice) {
  int d, lado, ancora;
  for (d = 1; d <= AR_ANCORAGEM; d++)
    for (lado = -1; lado <= 1; lado += 2) {
      ancora = arConfirmado(c, indice + lado * d);
      if (ancora >= 0) return ancora - lado * d;
    }
  return -1;
}

// --- o motor (remapEpisodeBetweenLists) ----------------------------------------
static int epmapaMotor(int temporadaPedida, int episodioPedida, const char *videoId,
                       const char *titulo, const EmapaEp *fonteL, int nFonte,
                       const EmapaEp *alvoL, int nAlvo, int prefereMesmoNumero,
                       EmapaEp *fora) {
  EmapaEp *fonte = NULL, *alvo = NULL;
  ArCasador c;
  int nF, nA, i, fonteIndice = -1, rc = 0;
  char norm[160];
  memset(&c, 0, sizeof c);
  if (nFonte <= 0 || nAlvo <= 0 || !fora) return 0;
  nF = ordenar(fonteL, nFonte, &fonte);
  if (nF < 0) return 0;
  nA = ordenar(alvoL, nAlvo, &alvo);
  if (nA < 0) goto fim;
  if (!nF || !nA) goto fim;

  // O episodio atual na FONTE: videoId primeiro, senao temporada/episodio.
  if (videoId && *videoId)
    for (i = 0; i < nF; i++)
      if (!strcmp(fonte[i].videoId, videoId)) { fonteIndice = i; break; }
  if (fonteIndice < 0 && episodioPedida > 0)
    for (i = 0; i < nF; i++)
      if (fonte[i].temporada == temporadaPedida && fonte[i].episodio == episodioPedida) {
        fonteIndice = i; break;
      }
  if (fonteIndice < 0) goto fim;

  // TITULO UNICO na alvo (o pedido manda; senao o titulo do episodio da fonte).
  epmapa_titulo_norm(titulo && *titulo ? titulo : fonte[fonteIndice].titulo,
                     norm, sizeof norm);
  if (epmapa_titulo_util(norm)) {
    int casamentos = -1, unicos = 0;
    char alvoNorm[160];
    for (i = 0; i < nA; i++) {
      epmapa_titulo_norm(alvo[i].titulo, alvoNorm, sizeof alvoNorm);
      if (!strcmp(alvoNorm, norm)) { unicos++; casamentos = i; if (unicos > 1) break; }
    }
    if (unicos == 1) { *fora = alvo[casamentos]; rc = 1; goto fim; }
  }

  // DATA DE EXIBICAO confirmada, com vizinho de apoio.
  c.fonte = fonte; c.alvo = alvo; c.nFonte = nF; c.nAlvo = nA;
  if (arIndice(alvo, nA, &c.ixAlvo) == 0 && arIndice(fonte, nF, &c.ixFonte) == 0) {
    int alvoPorAr = arConfirmado(&c, fonteIndice);
    if (alvoPorAr >= 0) { *fora = alvo[alvoPorAr]; rc = 1; goto fim; }

    // Indice global desloca quando a contagem de uma temporada anterior
    // difere; numa ESCRITA mantem o numero se o alvo tem esse episodio.
    if (prefereMesmoNumero) {
      for (i = 0; i < nA; i++)
        if (alvo[i].temporada == fonte[fonteIndice].temporada &&
            alvo[i].episodio == fonte[fonteIndice].episodio) {
          *fora = alvo[i]; rc = 1; goto fim;
        }
    }

    alvoPorAr = arAncorado(&c, fonteIndice);
    if (alvoPorAr >= 0 && alvoPorAr < nA) { *fora = alvo[alvoPorAr]; rc = 1; goto fim; }
  }

  // POSICAO: o i-esimo da fonte e o i-esimo da alvo.
  if (fonteIndice < nA) { *fora = alvo[fonteIndice]; rc = 1; }
fim:
  free(fonte); free(alvo);
  free(c.ixFonte.ord); free(c.ixAlvo.ord);
  return rc;
}

int epmapa_remap(int temporadaPedida, int episodioPedida, const char *videoId,
                 const char *titulo, const EmapaEp *fonte, int nFonte,
                 const EmapaEp *alvo, int nAlvo, int prefereMesmoNumero,
                 EmapaEp *fora) {
  return epmapaMotor(temporadaPedida, episodioPedida, videoId, titulo, fonte,
                     nFonte, alvo, nAlvo, prefereMesmoNumero, fora);
}

int epmapa_addon_para_provedor(int temporadaPedida, int episodioPedida,
                               const char *videoId, const char *titulo,
                               const EmapaEp *addon, int nAddon,
                               const EmapaEp *provedor, int nProvedor,
                               int prefereMesmoNumero, EmapaEp *fora) {
  return epmapaMotor(temporadaPedida, episodioPedida, videoId, titulo, addon,
                     nAddon, provedor, nProvedor, prefereMesmoNumero, fora);
}

int epmapa_provedor_para_addon(int temporadaPedida, int episodioPedida,
                               const char *videoId, const char *titulo,
                               const EmapaEp *addon, int nAddon,
                               const EmapaEp *provedor, int nProvedor,
                               EmapaEp *fora) {
  // A leitura troca as listas: a fonte e o PROVEDOR, o alvo e o add-on.
  return epmapaMotor(temporadaPedida, episodioPedida, videoId, titulo,
                     provedor, nProvedor, addon, nAddon, 0, fora);
}
