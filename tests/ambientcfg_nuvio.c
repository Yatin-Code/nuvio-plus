// CHECKPOINT 31 (A1-A5) — o store oficial do Modo Ambiente
// (ambientModeStore.js): ligado por padrao e separado do timeout, opcoes
// [1,2,5,10,15,30] com padrao 5, catalogos ate 3 com a 4a revertida, e o
// mapa para as escolhas de esmaecer do descanso (15/30 min so com a flag).
#define NV_TPK_NUVIO_HOME 1
#include "../src/ambientcfg.c"
#include <assert.h>
#include <stdio.h>
#include <string.h>

// dados em memoria: um arquivo nomeado por vez basta para o round-trip.
static char arqNome[64], arqCorpo[2048];
static const char *origensAplicadas[3];
static int nOrigensAplicadas;
int perfis_ativo(void) { return 2; }
int dados_gravar(const char *nome, const char *conteudo) {
  snprintf(arqNome, sizeof arqNome, "%s", nome);
  snprintf(arqCorpo, sizeof arqCorpo, "%s", conteudo);
  return 1;
}
char *dados_ler(const char *nome) {
  if (strcmp(nome, arqNome)) return NULL;
  return arqCorpo;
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
  assert(!strcmp(arqNome, "ambient-p2.txt"));   // arquivo por perfil ativo
  assert(ambientcfg_timeout_min() == 15);
  assert(strstr(arqCorpo, "timeout\t15\n") != NULL);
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
  assert(strstr(arqCorpo, "catalog\taddon-c\n") != NULL);
  assert(strstr(arqCorpo, "catalog\taddon-d") == NULL);

  // definir_catalogos trunca/deduplica na normalizacao.
  {
    const char *lista[] = { "x", "x", "y", "z", "w" };
    ambientcfg_definir_catalogos(lista, 5);
    assert(ambientcfg_catalogos_n() == 3);
    assert(!strcmp(ambientcfg_catalogo(0), "x") && !strcmp(ambientcfg_catalogo(2), "z"));
    assert(ambientcfg_catalogo(3) == NULL);
  }

  // Recarga do arquivo gravado (outra sessao): estado volta igual.
  {
    char salvo[2048];
    snprintf(salvo, sizeof salvo, "%s", arqCorpo);
    carregado = 0; nCatalogos = 0; habilitado = 1; timeoutMin = 5;
    snprintf(arqCorpo, sizeof arqCorpo, "%s", salvo);
    ambientcfg_carregar();
    assert(ambientcfg_timeout_min() == 1);
    assert(ambientcfg_catalogos_n() == 3 && ambientcfg_catalogo_tem("y"));
  }

  printf("ambientcfg official: ok\n");
  return 0;
}
