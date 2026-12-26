// Buscas recentes: lista por perfil em disco. Regras e porques em buscasrec.h.
//
// FORMATO: texto, um termo por linha, o mais recente primeiro, com uma linha de
// comentario "#" no topo para quem abrir o arquivo por ssh na TV saber o que e.
// Texto e nao binario pelo mesmo motivo de bibliotecaui-p<N>.txt: ~500 bytes no
// pior caso (10 x 47), e ler com `cat` vale mais que qualquer economia.
//
// GRAVACAO POR dados_gravar (a atomica, descarga de 700 ms no Tizen), e nao
// dados_gravar_leve: e dado do usuario, nao cache re-obtivel — perder a lista
// porque a TV desligou 10 s depois da busca e justamente o defeito a evitar. O
// custo e uma gravacao por busca CONFIRMADA (nao por letra; ver busca.c).
#include "buscasrec.h"
#include "dados.h"
#include "perfis.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Ate onde buscasrec_esquecer varre. CONTA_PERFIL_MAX e 8 hoje; 16 cobre o
// dobro pelo mesmo motivo de FONTEPREF_PERFIS em fontepref.c — sao
// dados_apagar em arquivo que quase sempre nao existe, custo zero.
#define BR_PERFIS 16

static char termos[BUSCASREC_MAX][BUSCASREC_TERMO];
static int  nTermos = 0;
static int  perfilCarregado = -1;   // -1 = nada lido ainda

static const char *arquivo(int p) {
  static char nome[48];
  if (p <= 0) snprintf(nome, sizeof nome, "buscas.txt");
  else        snprintf(nome, sizeof nome, "buscas-p%d.txt", p);
  return nome;
}

// Branco UTF-8 removido por String.prototype.trim() no web (NBSP, U+1680,
// U+2000..U+200A, U+2028/2029/202F, U+205F, U+3000). Devolve os bytes ou 0.
static int brancoUtf8(const unsigned char *p) {
  if (*p < 0x80)
    return (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r' ||
            *p == '\v' || *p == '\f') ? 1 : 0;
  if (p[0] == 0xC2 && p[1] == 0xA0) return 2;                  /* NBSP */
  if (p[0] == 0xE1 && p[1] == 0x9A && p[2] == 0x80) return 3;  /* U+1680 */
  if (p[0] == 0xE2 && p[1] == 0x80 && p[2] &&
      ((p[2] >= 0x80 && p[2] <= 0x8A) || p[2] == 0xA8 ||
       p[2] == 0xA9 || p[2] == 0xAF)) return 3;
  if (p[0] == 0xE2 && p[1] == 0x81 && p[2] == 0x9F) return 3;  /* U+205F */
  if (p[0] == 0xE3 && p[1] == 0x80 && p[2] == 0x80) return 3;  /* U+3000 */
  return 0;
}

// Copia `s` aparado nas pontas (como trim() no web) para `dst`, e troca
// controle no MEIO por espaco — uma quebra de linha dentro do termo partiria
// o registro em dois na proxima leitura. Nunca corta no meio de um UTF-8.
static void aparar(const char *s, char *dst, size_t tam) {
  const unsigned char *ini = (const unsigned char *)s, *fim;
  size_t n, i;
  if (!s || tam == 0) { if (dst && tam) dst[0] = 0; return; }
  while (*ini) { int b = brancoUtf8(ini); if (!b) break; ini += b; }
  fim = ini + strlen((const char *)ini);
  while (fim > ini) {
    const unsigned char *p = fim - 1;
    while (p > ini && ((*p & 0xC0) == 0x80)) p--;
    if (p > ini) {
      int b = brancoUtf8(p);
      if (b && p + b == fim) { fim = p; continue; }
    }
    break;
  }
  n = (size_t)(fim - ini);
  if (n >= tam) {
    n = tam - 1;
    while (n > 0 && ((unsigned char)ini[n] & 0xC0) == 0x80) n--;
  }
  for (i = 0; i < n; i++) {
    unsigned char c = (unsigned char)ini[i];
    dst[i] = c < 0x20 ? ' ' : (char)c;
  }
  dst[n] = 0;
}

// Minusculas Unicode (toLowerCase() no SearchHistoryStore) sem tirar acento,
// para latino, romeno e cirilico; byte invalido vira espaco. Vive aqui porque
// tests/buscasrec.sh compila este arquivo sozinho, sem buscanorm.c.
static void minusculas(const char *s, char *dst, size_t tam) {
  const unsigned char *p = (const unsigned char *)s;
  size_t k = 0, n = s ? strlen(s) : 0;
  if (!dst || !tam) return;
  while (n > 0) {
    unsigned cp = p[0];
    int len = 1, j;
    if (cp >= 0xC2 && cp <= 0xDF) { len = 2; cp &= 0x1Fu; }
    else if (cp >= 0xE0 && cp <= 0xEF) { len = 3; cp &= 0x0Fu; }
    else if (cp >= 0xF0 && cp <= 0xF4) { len = 4; cp &= 0x07u; }
    else if (cp >= 0x80) cp = ' ';
    if (len > 1) {
      if ((size_t)len > n) cp = ' ';
      else {
        for (j = 1; j < len; j++) {
          if ((p[j] & 0xC0) != 0x80) { cp = ' '; break; }
          cp = (cp << 6) | (p[j] & 0x3Fu);
        }
      }
      if (cp == ' ') len = 1;
    }
    if (cp != ' ') {
      if (cp >= 'A' && cp <= 'Z') cp += 0x20;
      else if (cp >= 0xC0 && cp <= 0xDE && cp != 0xD7) cp += 0x20;
      else if (((cp >= 0x100 && cp <= 0x137) || (cp >= 0x14A && cp <= 0x177)) && !(cp & 1)) cp++;
      else if (cp == 0x178) cp = 0xFF;
      else if (((cp >= 0x139 && cp <= 0x148) || (cp >= 0x179 && cp <= 0x17D)) && (cp & 1)) cp++;
      else if (cp == 0x218 || cp == 0x21A) cp++;
      else if (cp >= 0x410 && cp <= 0x42F) cp += 0x20;
      else if (cp >= 0x400 && cp <= 0x40F) cp = cp == 0x401 ? 0x451 : cp + 0x50;
      else if (cp >= 0x490 && cp <= 0x4BF && !(cp & 1)) cp++;
    }
    { int g = cp < 0x80 ? 1 : cp < 0x800 ? 2 : cp < 0x10000 ? 3 : 4;
      if (k + (size_t)g >= tam) break;
      if (g == 1) dst[k] = (char)cp;
      else if (g == 2) {
        dst[k] = (char)(0xC0 | (cp >> 6)); dst[k + 1] = (char)(0x80 | (cp & 0x3F));
      } else if (g == 3) {
        dst[k] = (char)(0xE0 | (cp >> 12)); dst[k + 1] = (char)(0x80 | ((cp >> 6) & 0x3F));
        dst[k + 2] = (char)(0x80 | (cp & 0x3F));
      } else {
        dst[k] = (char)(0xF0 | (cp >> 18)); dst[k + 1] = (char)(0x80 | ((cp >> 12) & 0x3F));
        dst[k + 2] = (char)(0x80 | ((cp >> 6) & 0x3F)); dst[k + 3] = (char)(0x80 | (cp & 0x3F));
      }
      k += (size_t)g; }
    p += len; n -= (size_t)len;
  }
  dst[k] = 0;
}

// Igualdade apos minusculas Unicode: "Élégance" == "élégance" e
// "ДРУЗЬЯ" == "друзья", sem dobrar acentos.
static int iguais(const char *a, const char *b) {
  char aa[BUSCASREC_TERMO * 4], bb[BUSCASREC_TERMO * 4];
  minusculas(a, aa, sizeof aa);
  minusculas(b, bb, sizeof bb);
  return !strcmp(aa, bb);
}

// 1 quando `curto` (ja em minusculas ou nao) e prefixo de `longo`.
static int prefixoDe(const char *curto, const char *longo) {
  char aa[BUSCASREC_TERMO * 4], bb[BUSCASREC_TERMO * 4];
  size_t n;
  minusculas(curto, aa, sizeof aa);
  minusculas(longo, bb, sizeof bb);
  n = strlen(aa);
  return n > 0 && !strncmp(aa, bb, n);
}

static void gravar(void) {
  char txt[64 + BUSCASREC_MAX * (BUSCASREC_TERMO + 1)];
  size_t k;
  int i;
  if (nTermos == 0) { dados_apagar(arquivo(perfilCarregado)); return; }
  k = (size_t)snprintf(txt, sizeof txt,
                       "# Buscas recentes deste perfil, mais recente primeiro.\n");
  for (i = 0; i < nTermos && k < sizeof txt; i++)
    k += (size_t)snprintf(txt + k, sizeof txt - k, "%s\n", termos[i]);
  dados_gravar(arquivo(perfilCarregado), txt);
}

// Le o perfil ativo se ele mudou. Arquivo editado a mao com duplicata, termo
// curto ou mais de 10 linhas e SANEADO na leitura pelas mesmas regras da
// gravacao — a lista em memoria nunca viola o contrato de buscasrec.h.
static void garantir(void) {
  int p = perfis_ativo();
  char *b, *linha, *prox;
  if (p == perfilCarregado) return;
  perfilCarregado = p;
  nTermos = 0;
  b = dados_ler(arquivo(p));
  if (!b) return;
  for (linha = b; linha && *linha && nTermos < BUSCASREC_MAX; linha = prox) {
    char t[BUSCASREC_TERMO];
    int i, dup = 0;
    prox = strchr(linha, '\n');
    if (prox) *prox++ = 0;
    if (linha[0] == '#') continue;
    aparar(linha, t, sizeof t);
    if (strlen(t) < 2) continue;
    for (i = 0; i < nTermos && !dup; i++) dup = iguais(termos[i], t);
    if (dup) continue;
    memcpy(termos[nTermos++], t, sizeof t);
  }
  free(b);
}

int buscasrec_n(void) { garantir(); return nTermos; }

const char *buscasrec_termo(int i) {
  garantir();
  return (i >= 0 && i < nTermos) ? termos[i] : "";
}

int buscasrec_registrar(const char *termo) {
  char t[BUSCASREC_TERMO];
  int i, w, mudou = 0;
  garantir();
  aparar(termo, t, sizeof t);
  if (strlen(t) < 2) return 0;
  // SearchHistoryStore.save: some o que e igual ou prefixo do termo novo,
  // comparando sem caixa (Unicode). "matrixs" substitui "matrix"; o inverso
  // nao apaga o termo mais longo.
  { int mesmoTopo = (nTermos > 0 && !strcmp(termos[0], t));
    for (i = 0, w = 0; i < nTermos; i++) {
      if (iguais(termos[i], t) || prefixoDe(termos[i], t)) {
        if (!(mesmoTopo && i == 0)) mudou = 1;
        continue;
      }
      if (w != i) memcpy(termos[w], termos[i], BUSCASREC_TERMO);
      w++;
    }
    // Ja no topo com a MESMA grafia e sem prefixo removido: nao regravar poupa
    // uma descarga para o IndexedDB a cada entrada nos resultados da mesma busca.
    if (mesmoTopo && !mudou) return 1;
    nTermos = w; }
  // Desloca todos ate o teto e poe o termo no topo. O decimo primeiro cai fora.
  { int ate = nTermos < BUSCASREC_MAX ? nTermos : BUSCASREC_MAX - 1;
    memmove(termos[1], termos[0], (size_t)ate * BUSCASREC_TERMO);
    if (nTermos < BUSCASREC_MAX) nTermos++; }
  memcpy(termos[0], t, sizeof t);
  gravar();
  return 1;
}

void buscasrec_remover(int i) {
  garantir();
  if (i < 0 || i >= nTermos) return;
  memmove(termos[i], termos[i + 1], (size_t)(nTermos - i - 1) * BUSCASREC_TERMO);
  nTermos--;
  gravar();
}

void buscasrec_limpar(void) {
  garantir();
  nTermos = 0;
  gravar();
}

void buscasrec_esquecer(void) {
  int p;
  // TODOS os perfis, e nao so o ativo: ao sair da conta os perfis somem junto
  // (perfis_esquecer), e um buscas-p3.txt que ficasse seria lido pela proxima
  // pessoa que caisse no perfil 3 da conta dela. Mesmo argumento de
  // fontepref_esquecer.
  for (p = 0; p <= BR_PERFIS; p++) dados_apagar(arquivo(p));
  nTermos = 0;
  perfilCarregado = -1;
}
