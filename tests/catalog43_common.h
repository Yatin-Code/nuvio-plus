/* Fake flat-file storage for offline catalog43 tests. Only dados_gravar/ler/
 * apagar are exposed to production code, matching the native TV file API and
 * the cursor-only legacy constraint (no directory-listing primitive). */
#ifndef NV_CATALOG43_COMMON_H
#define NV_CATALOG43_COMMON_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CAT43_MAX_ARQS 128

typedef struct {
  char nome[96];
  char *conteudo;
} Cat43Arq;

static Cat43Arq cat43_arqs[CAT43_MAX_ARQS];
static int cat43_nArqs;

static void cat43_limpar_arquivos(void) {
  int i;
  for (i = 0; i < cat43_nArqs; i++) free(cat43_arqs[i].conteudo);
  cat43_nArqs = 0;
}

static int cat43_idx(const char *nome) {
  int i;
  for (i = 0; i < cat43_nArqs; i++)
    if (!strcmp(cat43_arqs[i].nome, nome)) return i;
  return -1;
}


char *dados_ler(const char *nome) {
  int i = cat43_idx(nome);
  if (i < 0) return NULL;
  return strdup(cat43_arqs[i].conteudo);
}

int dados_gravar(const char *nome, const char *conteudo) {
  int i = cat43_idx(nome);
  char *copia = strdup(conteudo);
  if (!copia) return 0;
  if (i >= 0) {
    free(cat43_arqs[i].conteudo);
    cat43_arqs[i].conteudo = copia;
    return 1;
  }
  if (cat43_nArqs >= CAT43_MAX_ARQS) { free(copia); return 0; }
  snprintf(cat43_arqs[cat43_nArqs].nome, sizeof cat43_arqs[0].nome, "%s", nome);
  cat43_arqs[cat43_nArqs++].conteudo = copia;
  return 1;
}

int dados_apagar(const char *nome) {
  int i = cat43_idx(nome);
  if (i < 0) return 0;
  free(cat43_arqs[i].conteudo);
  cat43_arqs[i] = cat43_arqs[cat43_nArqs - 1];
  cat43_nArqs--;
  return 1;
}

/* Reescreve uma linha do arquivo gravado (ex.: savedAt ou nvhs), como o teste
 * JS edita `record.savedAt` no IndexedDB falso para simular vencimento. */
static inline int cat43_substituir_linha(const char *nome, const char *prefixo,
                                  const char *novaLinha) {
  int i = cat43_idx(nome);
  char *novo, *linha, *saida;
  const char *p;
  size_t tam;
  if (i < 0) return 0;
  tam = strlen(cat43_arqs[i].conteudo) + strlen(novaLinha) + 4;
  novo = (char *)calloc(1, tam);
  if (!novo) return 0;
  p = cat43_arqs[i].conteudo;
  saida = novo;
  while (*p) {
    const char *fim = strchr(p, '\n');
    size_t n = fim ? (size_t)(fim - p) : strlen(p);
    linha = (char *)malloc(n + 1);
    if (!linha) { free(novo); return 0; }
    memcpy(linha, p, n); linha[n] = 0;
    if (!strncmp(linha, prefixo, strlen(prefixo)))
      n = (size_t)sprintf(saida, "%s\n", novaLinha);
    else
      n = (size_t)sprintf(saida, "%.*s\n", (int)n, p);
    saida += n;
    free(linha);
    if (!fim) break;
    p = fim + 1;
  }
  free(cat43_arqs[i].conteudo);
  cat43_arqs[i].conteudo = novo;
  return 1;
}

#endif
