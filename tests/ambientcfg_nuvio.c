// CHECKPOINT 31 (A1-A5) — o store oficial do Modo Ambiente
// (ambientModeStore.js): ligado por padrao e separado do timeout, opcoes
// [1,2,5,10,15,30] com padrao 5, catalogos ate 3 com a 4a revertida, e o
// mapa para as escolhas de esmaecer do descanso (15/30 min so com a flag).
#define NV_TPK_NUVIO_HOME 1
#include "../src/ambientcfg.c"
#include <assert.h>
#include <stdio.h>
#include <string.h>

// dados em memoria: ate 4 perfis para testar isolamento de troca de perfil.
static char arqNomes[4][64], arqCorpos[4][2048];
static const char *origensAplicadas[3];
static int nOrigensAplicadas;
static int perfilSimulado = 2;
int perfis_ativo(void) { return perfilSimulado; }
static int slotDe(const char *nome) {
  int i;
  for (i = 0; i < 4; i++) if (arqNomes[i][0] && !strcmp(nome, arqNomes[i])) return i;
  return -1;
}
int dados_gravar(const char *nome, const char *conteudo) {
  int s = slotDe(nome);
  if (s < 0) for (s = 0; s < 4; s++) if (!arqNomes[s][0]) break;
  if (s >= 4) return 0;
  snprintf(arqNomes[s], sizeof arqNomes[s], "%s", nome);
  snprintf(arqCorpos[s], sizeof arqCorpos[s], "%s", conteudo);
  return 1;
}
char *dados_ler(const char *nome) {
  int s = slotDe(nome);
  size_t len;
  char *buf;
  if (s < 0) return NULL;
  len = strlen(arqCorpos[s]);
  buf = (char *)malloc(len + 1);
  assert(buf != NULL);
  memcpy(buf, arqCorpos[s], len + 1);
  return buf;
}
void descanso_ambiente_selecionar_origens(const char *const *lista, int n) {
  int i;
  nOrigensAplicadas = n;
  for (i = 0; i < n && i < 3; i++) origensAplicadas[i] = lista[i];
}

int main(void) {
  // Padroes oficiais sem arquivo: ligado, 5 min, nenhum catalogo.
  assert(ambientcfg_habilitado() == 1);
  assert(ambientcfg_timeout_min() == 5);
  assert(ambientcfg_catalogos_n() == 0);

  // Normalizacao: fora das opcoes volta para 5 (normalizeAmbientSettings).
  assert(ambientcfg_normaliza_timeout(1) == 1);
  assert(ambientcfg_normaliza_timeout(30) == 30);
  assert(ambientcfg_normaliza_timeout(7) == 5);
  assert(ambientcfg_normaliza_timeout(0) == 5);
  assert(ambientcfg_opcoes_n() == 6 && ambientcfg_opcao(5) == 30);
  assert(ambientcfg_indice_opcao(15) == 4 && ambientcfg_indice_opcao(9) == 2);

  // Timeout e ligado persistem e recarregam (arquivo re-lido do zero).
  ambientcfg_definir_timeout_min(15);
  assert(slotDe("ambient-p2.txt") >= 0);         // arquivo por perfil ativo
  assert(ambientcfg_timeout_min() == 15);
  assert(strstr(arqCorpos[slotDe("ambient-p2.txt")], "timeout\t15\n") != NULL);
  ambientcfg_definir_habilitado(0);
  assert(ambientcfg_escolha_esmaecer() == 0);       // desligado = nunca
  ambientcfg_definir_habilitado(1);
  assert(ambientcfg_escolha_esmaecer() == 6);       // 15 min -> escolha 6
  ambientcfg_definir_timeout_min(30);
  assert(ambientcfg_escolha_esmaecer() == 7);       // 30 min -> escolha 7
  ambientcfg_definir_timeout_min(1);
  assert(ambientcfg_escolha_esmaecer() == 2);

  // Catalogos: ate 3, duplicada nao entra, 4a e revertida (nao aplicada).
  ambientcfg_catalogo_alternar("addon-a");
  ambientcfg_catalogo_alternar("addon-a");
  assert(ambientcfg_catalogos_n() == 0);            // alternar de novo tira
  ambientcfg_catalogo_alternar("addon-a");
  ambientcfg_catalogo_alternar("addon-b");
  ambientcfg_catalogo_alternar("addon-c");
  ambientcfg_catalogo_alternar("addon-d");          // 4a: oficial reverte
  assert(ambientcfg_catalogos_n() == 3);
  assert(ambientcfg_catalogo_tem("addon-b") && !ambientcfg_catalogo_tem("addon-d"));
  assert(nOrigensAplicadas == 3 && !strcmp(origensAplicadas[0], "addon-a"));
  assert(strstr(arqCorpos[slotDe("ambient-p2.txt")], "catalog\taddon-c\n") != NULL);
  assert(strstr(arqCorpos[slotDe("ambient-p2.txt")], "catalog\taddon-d") == NULL);

  // definir_catalogos trunca/deduplica na normalizacao.
  {
    const char *lista[] = { "x", "x", "y", "z", "w" };
    ambientcfg_definir_catalogos(lista, 5);
    assert(ambientcfg_catalogos_n() == 3);
    assert(!strcmp(ambientcfg_catalogo(0), "x") && !strcmp(ambientcfg_catalogo(2), "z"));
    assert(ambientcfg_catalogo(3) == NULL);
  }

  // Troca de perfil: perfil 1 sem arquivo nasce nos padroes oficiais sem
  // vazar nem sobrescrever os ajustes do perfil 2.
  perfilSimulado = 1;
  assert(ambientcfg_habilitado() == 1);
  assert(ambientcfg_timeout_min() == 5);
  assert(ambientcfg_catalogos_n() == 0);
  ambientcfg_definir_timeout_min(10);
  ambientcfg_definir_habilitado(0);
  assert(slotDe("ambient-p1.txt") >= 0);
  assert(strstr(arqCorpos[slotDe("ambient-p1.txt")], "timeout\t10\n") != NULL);
  assert(strstr(arqCorpos[slotDe("ambient-p1.txt")], "enabled\t0\n") != NULL);
  // Volta ao perfil 2: recupera timeout 1, enabled 1 e catalogos x/y/z intactos.
  perfilSimulado = 2;
  assert(ambientcfg_habilitado() == 1);
  assert(ambientcfg_timeout_min() == 1);
  assert(ambientcfg_catalogos_n() == 3 && ambientcfg_catalogo_tem("y"));

  // Recarga do arquivo gravado (outra sessao): estado volta igual.
  {
    carregado = 0; carregadoPerfil = -1; nCatalogos = 0; habilitado = 1; timeoutMin = 5;
    ambientcfg_carregar();
    assert(ambientcfg_timeout_min() == 1);
    assert(ambientcfg_catalogos_n() == 3 && ambientcfg_catalogo_tem("y"));
  }

  printf("ambientcfg official: ok\n");
  return 0;
}
