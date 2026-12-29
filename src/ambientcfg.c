// Ver ambientcfg.h. As funcoes compilam sempre (os testes compilam
// ajustes.c com a flag sobre objetos sem ela), mas so sao CHAMADAS com a
// flag: sem ela o Legacy segue com os ajustes de descanso proprios
// (ajustes.c V_ESMAECER etc.) e este modulo e codigo morto.
#include "ambientcfg.h"
#include "dados.h"
#include "perfis.h"
#include "descanso.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

static const int OPCOES[] = { 1, 2, 5, 10, 15, 30 };
static int carregado, carregadoPerfil = -1, habilitado = 1, timeoutMin = 5;
static char catalogos[AMBIENTCFG_KEYS_MAX][AMBIENTCFG_KEY_MAX];
static int nCatalogos;

int ambientcfg_normaliza_timeout(int minutos) {
  int i;
  for (i = 0; i < 6; i++) if (OPCOES[i] == minutos) return minutos;
  return 5;   // padrao oficial (normalizeAmbientSettings)
}
int ambientcfg_opcoes_n(void) { return 6; }
int ambientcfg_opcao(int i) { return i >= 0 && i < 6 ? OPCOES[i] : 5; }
int ambientcfg_indice_opcao(int minutos) {
  int i;
  for (i = 0; i < 6; i++) if (OPCOES[i] == minutos) return i;
  return 2;   // 5 min
}

static void nomeArquivo(char *dst, size_t tam) {
  snprintf(dst, tam, "ambient-p%d.txt", perfis_ativo());
}

static void aplicarAoDescanso(void) {
  const char *lista[AMBIENTCFG_KEYS_MAX];
  int i;
  for (i = 0; i < nCatalogos; i++) lista[i] = catalogos[i];
  descanso_ambiente_selecionar_origens(lista, nCatalogos);
}

static void gravar(void) {
  char nome[64], corpo[1024];
  size_t u = 0;
  int i, r;
  nomeArquivo(nome, sizeof nome);
  r = snprintf(corpo + u, sizeof corpo - u, "enabled\t%d\ntimeout\t%d\n",
               habilitado, timeoutMin);
  if (r > 0) u = (size_t)r < sizeof corpo - u ? u + (size_t)r : sizeof corpo - 1;
  for (i = 0; i < nCatalogos && u + 1 < sizeof corpo; i++) {
    r = snprintf(corpo + u, sizeof corpo - u, "catalog\t%s\n", catalogos[i]);
    if (r > 0) u = (size_t)r < sizeof corpo - u ? u + (size_t)r : sizeof corpo - 1;
  }
  dados_gravar(nome, corpo);
}

void ambientcfg_carregar(void) {
  char nome[64], *t, *p, *fim;
  int perfil = perfis_ativo();
  if (carregado && carregadoPerfil == perfil) return;
  carregado = 1;
  carregadoPerfil = perfil;
  habilitado = 1; timeoutMin = 5; nCatalogos = 0;
  nomeArquivo(nome, sizeof nome);
  t = dados_ler(nome);
  if (!t) { aplicarAoDescanso(); return; }
  for (p = t; *p; p = fim ? fim + 1 : p + strlen(p)) {
    char *l = p;
    fim = strchr(p, '\n');
    if (fim) *fim = '\0';
    if (!*l) continue;
    if (!strncmp(l, "enabled\t", 8)) habilitado = atoi(l + 8) != 0;
    else if (!strncmp(l, "timeout\t", 8)) timeoutMin = ambientcfg_normaliza_timeout(atoi(l + 8));
    else if (!strncmp(l, "catalog\t", 8) && nCatalogos < AMBIENTCFG_KEYS_MAX) {
      const char *k = l + 8;
      int i, dup = 0;
      if (!*k) continue;
      for (i = 0; i < nCatalogos; i++) if (!strcmp(catalogos[i], k)) dup = 1;
      if (!dup) snprintf(catalogos[nCatalogos++], AMBIENTCFG_KEY_MAX, "%s", k);
    }
    if (!fim) break;
  }
  free(t);
  aplicarAoDescanso();
}

static void garantir(void) {
  if (!carregado || carregadoPerfil != perfis_ativo()) ambientcfg_carregar();
}

int ambientcfg_habilitado(void) { garantir(); return habilitado; }
void ambientcfg_definir_habilitado(int ligado) {
  garantir();
  habilitado = ligado ? 1 : 0;
  gravar();
}
int ambientcfg_timeout_min(void) { garantir(); return timeoutMin; }
void ambientcfg_definir_timeout_min(int minutos) {
  garantir();
  timeoutMin = ambientcfg_normaliza_timeout(minutos);
  gravar();
}
int ambientcfg_catalogos_n(void) { garantir(); return nCatalogos; }
const char *ambientcfg_catalogo(int i) {
  garantir();
  return i >= 0 && i < nCatalogos ? catalogos[i] : NULL;
}
int ambientcfg_catalogo_tem(const char *chave) {
  int i;
  garantir();
  if (!chave) return 0;
  for (i = 0; i < nCatalogos; i++) if (!strcmp(catalogos[i], chave)) return 1;
  return 0;
}
void ambientcfg_catalogo_alternar(const char *chave) {
  int i;
  garantir();
  if (!chave || !*chave) return;
  for (i = 0; i < nCatalogos; i++) {
    if (!strcmp(catalogos[i], chave)) {
      for (; i + 1 < nCatalogos; i++)
        memmove(catalogos[i], catalogos[i + 1], AMBIENTCFG_KEY_MAX);
      nCatalogos--;
      gravar(); aplicarAoDescanso();
      return;
    }
  }
  if (nCatalogos >= AMBIENTCFG_KEYS_MAX) return;   // oficial: a 4a reverte
  snprintf(catalogos[nCatalogos++], AMBIENTCFG_KEY_MAX, "%s", chave);
  gravar(); aplicarAoDescanso();
}
void ambientcfg_definir_catalogos(const char *const *chaves, int n) {
  int i;
  garantir();
  nCatalogos = 0;
  if (chaves) {
    for (i = 0; i < n && nCatalogos < AMBIENTCFG_KEYS_MAX; i++) {
      int j, dup = 0;
      if (!chaves[i] || !*chaves[i]) continue;
      for (j = 0; j < nCatalogos; j++) if (!strcmp(catalogos[j], chaves[i])) dup = 1;
      if (!dup) snprintf(catalogos[nCatalogos++], AMBIENTCFG_KEY_MAX, "%s", chaves[i]);
    }
  }
  gravar(); aplicarAoDescanso();
}
int ambientcfg_escolha_esmaecer(void) {
  garantir();
  if (!habilitado) return 0;
  switch (timeoutMin) {
    case 1: return 2;
    case 2: return 3;
    case 5: return 4;
    case 10: return 5;
    case 15: return 6;
    case 30: return 7;
    default: return 4;
  }
}
