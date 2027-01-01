#include "legsdh.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// O ALGORITMO do web (subtitleSdhFilter.js), na mesma ordem: copia o texto
// para "plain" pulando tags (mapeando cada char de plain de volta ao trecho
// de origem), faz as QUATRO passadas de remocao sobre o plain que sobra
// (chevrons, rotulo de falante, colchetes, parenteses), guarda as LINHAS com
// conteudo (e o \n entre elas) e reconstrói da ORIGEM: so os trechos mapeados
// e removidos saem; tags e desenhos do ASS, que nunca entraram no plain,
// ficam.

typedef struct {
  char *plain;          // texto sem tags
  size_t *orig;         // offset na origem de cada char de plain
  unsigned char *tams;  // bytes da origem que cada char de plain cobre
  size_t n, cap;
  int desenhando, teveDesenho;
} Plain;

static void plainInit(Plain *p) {
  p->cap = 256;
  p->plain = malloc(p->cap);
  p->orig = malloc(p->cap * sizeof *p->orig);
  p->tams = malloc(p->cap);
  p->n = p->desenhando = p->teveDesenho = 0;
}

static void plainFree(Plain *p) { free(p->plain); free(p->orig); free(p->tams); }

static void plainPush(Plain *p, char c, size_t origem, unsigned char tam) {
  if (p->n == p->cap) {
    p->cap *= 2;
    p->plain = realloc(p->plain, p->cap);
    p->orig = realloc(p->orig, p->cap * sizeof *p->orig);
    p->tams = realloc(p->tams, p->cap);
  }
  p->plain[p->n] = c;
  p->orig[p->n] = origem;
  p->tams[p->n] = tam;
  p->n++;
}

static int ehEspacoTab(char c) { return c == ' ' || c == '\t'; }

// A tag do modo plain: </?(b|i|u|c|v|lang|ruby|rt)([ .][^>]*)?> sem caixa.
static size_t tagHtml(const char *s) {
  size_t k = s[1] == '/' ? 2 : 1;
  const char *nome = s + k;
  unsigned tamNome;
  if (s[0] != '<') return 0;
  if (!strncmp(nome, "lang", 4)) tamNome = 4;
  else if (!strncmp(nome, "ruby", 4)) tamNome = 4;
  else if (!strncmp(nome, "rt", 2)) tamNome = 2;
  else if (*nome == 'b' || *nome == 'i' || *nome == 'u' || *nome == 'c' || *nome == 'v') tamNome = 1;
  else return 0;
  k += tamNome;
  if (s[k] == '>') return k + 1;
  if (s[k] == ' ' || s[k] == '.') {
    size_t j = k + 1;
    while (s[j] && s[j] != '>') j++;
    if (s[j] == '>') return j + 1;
  }
  return 0;
}

// O bloco {..} do ASS; \\pN entra/sai do modo desenho.
static size_t tagAss(const char *s, Plain *p) {
  size_t j = 1, ultN = 0;
  int teveN = 0;
  if (s[0] != '{') return 0;
  while (s[j] && s[j] != '}') {
    if (s[j] == '\\' && s[j + 1] == 'p' && isdigit((unsigned char)s[j + 2])) {
      size_t d = j + 2;
      int v = 0;
      while (isdigit((unsigned char)s[d])) { v = v * 10 + (s[d] - '0'); d++; }
      ultN = v;
      teveN = 1;
      j = d;
      continue;
    }
    j++;
  }
  if (s[j] != '}') return 0;
  if (teveN) p->desenhando = ultN > 0;
  return j + 1;
}

// Monta o plain a partir da origem, na modalidade pedida.
static void plainMonta(Plain *p, const char *s, int ass) {
  size_t i = 0;
  plainInit(p);
  while (s[i]) {
    size_t tag;
    if (ass) {
      if (s[i] == '{' && (tag = tagAss(s + i, p)) > 0) { i += tag; continue; }
      if (p->desenhando) { p->teveDesenho = 1; i++; continue; }
      if (s[i] == '\\' && (s[i + 1] == 'N' || s[i + 1] == 'n' || s[i + 1] == 'h')) {
        plainPush(p, s[i + 1] == 'h' ? ' ' : '\n', i, 2);
        i += 2;
        continue;
      }
    } else {
      if (s[i] == '<' && (tag = tagHtml(s + i)) > 0) { i += tag; continue; }
    }
    plainPush(p, s[i], i, 1);
    i++;
  }
}

// ---- as quatro passadas, sobre o plain VIVO (sobras da passada anterior) --

typedef struct {
  char *texto;         // o plain atual, terminado em 0
  size_t *ind;         // vivo -> indice ORIGINAL no Plain
  size_t n;
} Vivo;

// O plain VIVO depois das passadas: so os chars ainda nao removidos (o web
// refiltra indices apos cada passada; os casamentos nao atravessam o que ja
// saiu).
static void vivoInitFiltrado(Vivo *v, const Plain *p, const unsigned char *removido) {
  size_t i;
  v->n = 0;
  v->texto = malloc(p->n + 1);
  v->ind = malloc(p->n * sizeof *v->ind);
  for (i = 0; i < p->n; i++)
    if (!removido[i]) { v->texto[v->n] = p->plain[i]; v->ind[v->n] = i; v->n++; }
  v->texto[v->n] = 0;
}

static void vivoFree(Vivo *v) { free(v->texto); free(v->ind); }

// Marca [ini + prefixo, fim) do VIVO como removidos (por indice original).
static void vivoCorta(Vivo *v, unsigned char *removido, size_t ini, size_t fim, size_t prefixo) {
  size_t k;
  for (k = ini + prefixo; k < fim; k++) removido[v->ind[k]] = 1;
}

// [<>]{2,}[ \t]*
static void passadaChevrons(Vivo *v, unsigned char *removido) {
  size_t i = 0;
  while (v->texto[i]) {
    size_t j;
    if (v->texto[i] != '<' && v->texto[i] != '>') { i++; continue; }
    j = i;
    while (v->texto[j] == '<' || v->texto[j] == '>') j++;
    if (j - i >= 2) {
      while (ehEspacoTab(v->texto[j])) j++;
      vivoCorta(v, removido, i, j, 0);
      i = j;
      continue;
    }
    i = j;
  }
}

// isSdhSpeakerLabel: [..] -> sim; sem letra -> nao; sem minuscula -> sim;
// sem texto na frente -> nao; senao <= 3 palavras e nenhuma comeca minuscula.
static int rotuloSdh(const char *rotulo, size_t n, int textoNaFrente) {
  size_t i;
  int temLetra = 0, temMinuscula = 0, palavras = 0, naPalavra = 0, minusculaInicio = 0;
  if (n && rotulo[0] == '[') return 1;
  for (i = 0; i < n; i++) {
    if (isalpha((unsigned char)rotulo[i])) {
      temLetra = 1;
      if (islower((unsigned char)rotulo[i])) temMinuscula = 1;
    }
  }
  if (!temLetra) return 0;
  if (!temMinuscula) return 1;
  if (!textoNaFrente) return 0;
  for (i = 0; i < n; i++) {
    if (ehEspacoTab(rotulo[i])) naPalavra = 0;
    else if (!naPalavra) { naPalavra = 1; palavras++; if (islower((unsigned char)rotulo[i])) minusculaInicio = 1; }
  }
  return palavras <= 3 && !minusculaInicio;
}

// ^([ \t]*-[ \t]*)?([A-Za-z0-9 ()'#.,]+|\[[^\]\r\n]*\]):(?=\s|$)[ \t]*
static void passadaRotulo(Vivo *v, unsigned char *removido) {
  size_t i = 0;
  while (v->texto[i]) {
    size_t p, iniRotulo, fimRotulo, fim;
    int temTraco = 0, bracket = 0;
    size_t tracoFim = 0;
    if (i > 0 && v->texto[i - 1] != '\n') { i++; continue; }
    p = i;
    while (ehEspacoTab(v->texto[p])) p++;
    if (v->texto[p] == '-') {
      temTraco = 1;
      p++;
      while (ehEspacoTab(v->texto[p])) p++;
      tracoFim = p - i;
    }
    iniRotulo = p;
    if (v->texto[p] == '[') {
      size_t j = p + 1;
      while (v->texto[j] && v->texto[j] != ']' && v->texto[j] != '\n') j++;
      if (v->texto[j] != ']') { i++; continue; }
      fimRotulo = j + 1;
      bracket = 1;
    } else {
      size_t j = p;
      while (isalnum((unsigned char)v->texto[j]) || v->texto[j] == ' ' ||
             v->texto[j] == '(' || v->texto[j] == ')' || v->texto[j] == '\'' ||
             v->texto[j] == '#' || v->texto[j] == '.' || v->texto[j] == ',') j++;
      if (j == p) { i++; continue; }
      fimRotulo = j;
    }
    if (v->texto[fimRotulo] != ':') { i++; continue; }
    fim = fimRotulo + 1;
    { char depois = v->texto[fim];
      if (depois && !ehEspacoTab(depois) && depois != '\n') { i++; continue; } }
    while (ehEspacoTab(v->texto[fim])) fim++;
    {
      int textoNaFrente = 0;
      size_t k = fim;
      while (v->texto[k] && v->texto[k] != '\n') {
        if (!ehEspacoTab(v->texto[k])) { textoNaFrente = 1; break; }
        k++;
      }
      if (bracket || rotuloSdh(v->texto + iniRotulo, fimRotulo - iniRotulo, textoNaFrente)) {
        vivoCorta(v, removido, i, fim, temTraco ? tracoFim : 0);
        i = fim;
        continue;
      }
    }
    i = fimRotulo;
  }
}

// \[[^\]]*\][ \t]*
static void passadaColchetes(Vivo *v, unsigned char *removido) {
  size_t i = 0;
  while (v->texto[i]) {
    size_t j;
    if (v->texto[i] != '[') { i++; continue; }
    j = i + 1;
    while (v->texto[j] && v->texto[j] != ']') j++;
    if (v->texto[j] != ']') { i++; continue; }
    j++;
    while (ehEspacoTab(v->texto[j])) j++;
    vivoCorta(v, removido, i, j, 0);
    i = j;
  }
}

// Conteudo permitido dentro do parentesis (o mesmo conjunto do web, e as
// variantes fullwidth com o MESMO conjunto ASCII). (?![0-9]*\)): grupo so de
// digitos nao vale.
static int parenConteudoOk(const char *s, size_t n) {
  size_t i;
  int soDigitos = n > 0;
  for (i = 0; i < n; i++) {
    char c = s[i];
    if (!(isalnum((unsigned char)c) || c == ' ' || c == '\'' || c == '#' ||
          c == '.' || c == ',' || c == '"' || c == '\\' || c == '-' ||
          c == '\r' || c == '\n')) return 0;
    if (!isdigit((unsigned char)c)) soDigitos = 0;
  }
  return !soDigitos;
}

static void passadaParenteses(Vivo *v, unsigned char *removido) {
  size_t i = 0;
  while (v->texto[i]) {
    size_t m, fimFecho;
    if (v->texto[i] != '(' && (unsigned char)v->texto[i] != 0xef) { i++; continue; }
    if ((unsigned char)v->texto[i] == 0xef) {
      // （ (ef bc 88) ... ） (ef bc 89)
      if ((unsigned char)v->texto[i + 1] != 0xbc || (unsigned char)v->texto[i + 2] != 0x88) { i++; continue; }
      m = i + 3;
      while (v->texto[m]) {
        if ((unsigned char)v->texto[m] == 0xef && (unsigned char)v->texto[m + 1] == 0xbc &&
            (unsigned char)v->texto[m + 2] == 0x89) break;
        m++;
      }
      if (!v->texto[m] || !parenConteudoOk(v->texto + i + 3, m - (i + 3))) { i++; continue; }
      fimFecho = m + 3;
      while (ehEspacoTab(v->texto[fimFecho])) fimFecho++;
      vivoCorta(v, removido, i, fimFecho, 0);
      i = fimFecho;
      continue;
    }
    m = i + 1;
    while (v->texto[m] && v->texto[m] != ')') m++;
    if (v->texto[m] != ')' || !parenConteudoOk(v->texto + i + 1, m - (i + 1))) { i++; continue; }
    fimFecho = m + 1;
    while (ehEspacoTab(v->texto[fimFecho])) fimFecho++;
    vivoCorta(v, removido, i, fimFecho, 0);
    i = fimFecho;
  }
}

// Devolve 1 quando a linha tem algum char que nao seja espaco ou traco.
static int linhaTemConteudo(const char *s, size_t n) {
  size_t i;
  for (i = 0; i < n; i++) if (s[i] != ' ' && s[i] != '\t' && s[i] != '-') return 1;
  return 0;
}

// O filtro inteiro sobre um texto: devolve um buffer malloc com a origem
// menos os trechos removidos.
static char *filtrar(const char *origem, size_t nOrigem, int ass) {
  Plain p;
  unsigned char *removido, *tirado;
  unsigned char *manter;
  Vivo v;
  size_t i, k, tem = 0;
  long long novaAnterior = -1;
  char *fora;
  size_t saida;
  /* O web normaliza \r\n? -> \n antes de tudo (normalizeBody) e trabalha no
   * texto normalizado. Copia limitada: o plain nunca passa do fim. */
  {
    char *norm = malloc(nOrigem + 1);
    size_t j = 0, li;
    for (li = 0; li < nOrigem; li++) {
      if (origem[li] == '\r') {
        if (li + 1 < nOrigem && origem[li + 1] == '\n') li++;
        norm[j++] = '\n';
      } else norm[j++] = origem[li];
    }
    norm[j] = 0;
    plainMonta(&p, norm, ass);
    free(norm);
  }
  removido = calloc(p.n ? p.n : 1, 1);
  vivoInitFiltrado(&v, &p, removido);
  passadaChevrons(&v, removido);
  vivoFree(&v);
  vivoInitFiltrado(&v, &p, removido);
  passadaRotulo(&v, removido);
  vivoFree(&v);
  vivoInitFiltrado(&v, &p, removido);
  passadaColchetes(&v, removido);
  vivoFree(&v);
  vivoInitFiltrado(&v, &p, removido);
  passadaParenteses(&v, removido);
  vivoFree(&v);
  vivoInitFiltrado(&v, &p, removido);
  /* Linhas com conteudo ficam, e o \n ENTRE elas tambem (o web so atualiza o
   * lembrete do \n quando a linha fica). */
  manter = calloc(p.n ? p.n : 1, 1);
  i = 0;
  while (i < v.n) {
    size_t fim = i;
    while (v.texto[fim] && v.texto[fim] != '\n') fim++;
    if (linhaTemConteudo(v.texto + i, fim - i)) {
      if (novaAnterior >= 0) manter[v.ind[novaAnterior]] = 1;
      for (k = i; k < fim; k++) manter[v.ind[k]] = 1;
      novaAnterior = v.texto[fim] == '\n' ? (long long)fim : -1;
    }
    i = fim + (v.texto[fim] == '\n' ? 1 : 0);
  }
  vivoFree(&v);
  for (i = 0; i < p.n; i++) if (manter[i]) { tem = 1; break; }
  if (!tem && !p.teveDesenho) {
    plainFree(&p); free(removido); free(manter);
    return strdup("");
  }
  /* Reconstruir do texto normalizado: um trecho sai quando o char de plain
   * que o cobre nao ficou. Tags e desenhos (fora do plain) permanecem. */
  tirado = calloc(nOrigem + 1, 1);
  for (i = 0; i < p.n; i++)
    if (!manter[i])
      for (k = 0; k < p.tams[i]; k++) tirado[p.orig[i] + k] = 1;
  fora = malloc(nOrigem + 1);
  saida = 0;
  {
    char *norm = malloc(nOrigem + 1);
    size_t j = 0, li;
    for (li = 0; li < nOrigem; li++) {
      if (origem[li] == '\r') {
        if (li + 1 < nOrigem && origem[li + 1] == '\n') li++;
        norm[j++] = '\n';
      } else norm[j++] = origem[li];
    }
    norm[j] = 0;
    for (i = 0; i < j; i++)
      if (!tirado[i]) fora[saida++] = norm[i];
    free(norm);
  }
  fora[saida] = 0;
  plainFree(&p);
  free(removido); free(manter); free(tirado);
  return fora;
}

char *legsdh_texto(const char *entrada) {
  if (!entrada) return strdup("");
  return filtrar(entrada, strlen(entrada), 0);
}

// ---- o ARQUIVO ASS inteiro (stripAssSubtitleSdh do web) --------------------
// Linha a linha: cabecalho [..] liga/desliga a secao Events; Format: nomeia os
// campos; Dialogue: filtra so o ULTIMO campo (o texto). Sem Format no arquivo,
// o formato vem do formato da propria linha (inferHeaderlessAssFormat).



static int secaoEhEvents(const char *s) {
  size_t i = 0, j;
  char nome[16];
  while (ehEspacoTab(s[i])) i++;
  if (s[i] != '[') return 0;
  j = i + 1;
  while (s[j] && s[j] != ']' && j - i < sizeof nome) j++;
  if (s[j] != ']' || j - i >= sizeof nome) return 0;
  memcpy(nome, s + i + 1, j - i - 1);
  nome[j - i - 1] = 0;
  return !strcasecmp(nome, "events");
}

static int horaCerta(const char *s, size_t n) {
  size_t i, doisPontos = 0;
  if (!n) return 0;
  for (i = 0; i < n; i++) {
    if (s[i] == ':') doisPontos++;
    else if (!isdigit((unsigned char)s[i]) && s[i] != '.' && s[i] != ',') return 0;
  }
  return doisPontos >= 2;
}

static int inteiroOuMarked(const char *s, size_t n) {
  size_t i = 0;
  if (n >= 7 && !strncasecmp(s, "marked=", 7)) { i = 7; }
  if (i >= n) return 0;
  for (; i < n; i++) if (!isdigit((unsigned char)s[i])) return 0;
  return 1;
}

// O inicio do TEXTO numa linha Dialogue (o ultimo campo). 0 = nao sei.
static size_t inicioDoTexto(const char *resto, int nCampos) {
  int f;
  size_t inicio = 0;
  if (nCampos <= 0) {
    // inferir: f0,f1 = timestamps -> start,end,text; senao f0 = inteiro/marked
    // e f1,f2 = timestamps -> o padrao de 10 campos. Texto e o ultimo campo.
    size_t v1 = strcspn(resto, ",");
    size_t v2, v3;
    if (resto[v1] != ',') return 0;
    if (horaCerta(resto, v1)) return v1 + 1;   // start,end,text: 1 virgula
    v2 = strcspn(resto + v1 + 1, ",");
    if (resto[v1 + 1 + v2] != ',') return 0;
    v3 = strcspn(resto + v1 + 1 + v2 + 1, ",");
    if (resto[v1 + 1 + v2 + 1 + v3] != ',') return 0;
    if (!inteiroOuMarked(resto, v1)) return 0;
    if (!horaCerta(resto + v1 + 1, v2) || !horaCerta(resto + v1 + 1 + v2 + 1, v3)) return 0;
    return v1 + 1 + v2 + 1 + v3 + 1;           // o padrao: 3 virgulas
  }
  for (f = 0; f < nCampos - 1; f++) {
    size_t virg = strcspn(resto + inicio, ",");
    if (resto[inicio + virg] != ',') return 0;
    inicio += virg + 1;
  }
  return inicio;
}

char *legsdh_ass(const char *entrada) {
  if (!entrada) return strdup("");
  {
    size_t n = strlen(entrada), cap = n + 64, saida = 0, i = 0;
    char *fora = malloc(cap);
    int inEvents = 0, nCampos = 0;
    char campos[16][16];
    while (i <= n) {
      const char *linha = entrada + i;
      size_t tamLinha = 0;
      while (linha[tamLinha] && linha[tamLinha] != '\n') tamLinha++;
      if (i == n && tamLinha == 0) break;
      {
        if (linha[strspn(linha, " \t")] == '[') {
          inEvents = secaoEhEvents(linha);
          nCampos = 0;
        } else if (inEvents) {
          if (tamLinha > 8 && !strncasecmp(linha + (linha[0] == ' ' ? strspn(linha, " \t") : 0), "Format", 6)) {
            size_t ini = strspn(linha, " \t");
            if (!strncasecmp(linha + ini, "Format", 6)) {
              size_t k = ini + 6;
              while (ehEspacoTab(linha[k])) k++;
              if (linha[k] == ':') {
                size_t p = k + 1, fimP = p;
                nCampos = 0;
                fimP = p;
                while (fimP < tamLinha) {
                  size_t virg = strcspn(linha + fimP, ",\r");
                  char nome[16];
                  size_t j = fimP, m = 0;
                  while (ehEspacoTab(linha[j])) j++;
                  while (j < fimP + virg && m + 1 < sizeof nome) nome[m++] = (char)tolower((unsigned char)linha[j++]);
                  nome[m] = 0;
                  while (m > 0 && nome[m - 1] == ' ') nome[--m] = 0;
                  if (m < sizeof campos[0]) { snprintf(campos[nCampos], sizeof campos[0], "%s", nome); nCampos++; }
                  if (linha[fimP + virg] != ',') break;
                  fimP = fimP + virg + 1;
                  if (nCampos >= 15) break;
                }
                if (!(nCampos >= 3 &&
                      (!strcmp(campos[0], "start") || !strcmp(campos[1], "end")) &&
                      !strcmp(campos[nCampos - 1], "text"))) nCampos = 0;
                (void)fimP;
              }
            }
          } else if (tamLinha > 9 && !strncasecmp(linha + strspn(linha, " \t"), "Dialogue", 8)) {
            size_t ini = strspn(linha, " \t");
            size_t doisPontos, restoIni, tamResto, textoIni = 0;
            const char *resto;
            int pode = 0;
            if (!strncasecmp(linha + ini, "Dialogue", 8)) {
              doisPontos = ini + 8;
              while (ehEspacoTab(linha[doisPontos])) doisPontos++;
              if (linha[doisPontos] == ':') {
                restoIni = doisPontos + 1;
                while (ehEspacoTab(linha[restoIni])) restoIni++;
                resto = linha + restoIni;
                tamResto = (linha[tamLinha - 1] == '\r' && tamLinha > restoIni)
                             ? tamLinha - 1 - restoIni : tamLinha - restoIni;
                if (nCampos > 0) {
                  textoIni = inicioDoTexto(resto, nCampos);
                  pode = textoIni > 0;
                } else {
                  textoIni = inicioDoTexto(resto, 0);
                  pode = textoIni > 0;
                }
                if (pode) {
                  // prefixo + texto filtrado + o \r de cauda
                  char *filtrado = filtrar(resto + textoIni, tamResto - textoIni, 1);
                  size_t precisa = restoIni + textoIni + strlen(filtrado) + (tamLinha - restoIni - tamResto) + 4;
                  if (saida + precisa + 2 > cap) {
                    cap = (saida + precisa + 2) * 2;
                    fora = realloc(fora, cap);
                  }
                  memcpy(fora + saida, linha, restoIni + textoIni);
                  saida += restoIni + textoIni;
                  memcpy(fora + saida, filtrado, strlen(filtrado));
                  saida += strlen(filtrado);
                  free(filtrado);
                  if (linha[tamLinha - 1] == '\r' && tamLinha > restoIni) fora[saida++] = '\r';
                  if (linha[tamLinha] == '\n') fora[saida++] = '\n';
                  fora[saida] = 0;
                  i += tamLinha + (linha[tamLinha] == '\n' ? 1 : 0);
                  continue;
                }
              }
            }
          }
        }
        /* linha sem mudanca */
        if (saida + tamLinha + 2 > cap) { cap = (saida + tamLinha + 2) * 2; fora = realloc(fora, cap); }
        memcpy(fora + saida, linha, tamLinha);
        saida += tamLinha;
        if (linha[tamLinha] == '\n') fora[saida++] = '\n';
        fora[saida] = 0;
        i += tamLinha + (linha[tamLinha] == '\n' ? 1 : 0);
      }
    }
    fora[saida] = 0;
    return fora;
  }
}
