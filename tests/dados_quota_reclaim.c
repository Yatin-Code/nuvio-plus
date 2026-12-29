// T079: uma gravacao duravel evicta o maior payload reconstruivel quando a
// cota da origem enche, preservando dados do usuario e caches menores; falha
// limpa quando nao ha nada reconstruivel a liberar.
#include "../src/dados.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static int falhas;
static void ok(int c, const char *m) {
  printf("%s %s\n", c ? "ok   " : "FALHA", m);
  if (!c) falhas++;
}
static void criar(const char *caminho, const char *conteudo) {
  FILE *f = fopen(caminho, "w");
  if (!f) { fprintf(stderr, "nao criou %s\n", caminho); exit(2); }
  fputs(conteudo, f);
  fclose(f);
}
static char *lerArq(const char *caminho) {
  FILE *f = fopen(caminho, "rb");
  long n;
  char *b;
  if (!f) return NULL;
  fseek(f, 0, SEEK_END); n = ftell(f); fseek(f, 0, SEEK_SET);
  if (n < 0) { fclose(f); return NULL; }
  b = malloc((size_t)n + 1);
  if (!b) { fclose(f); return NULL; }
  n = (long)fread(b, 1, (size_t)n, f);
  b[n] = 0;
  fclose(f);
  return b;
}
static char *repetir(char c, size_t n) {
  char *s = malloc(n + 1);
  size_t i;
  if (!s) exit(2);
  for (i = 0; i < n; i++) s[i] = c;
  s[n] = 0;
  return s;
}

int main(void) {
  char dir[600], sub[600], maior[600], menor[600], usuario[600], alvo[600];
  char *payload, *lido;
  dados_iniciar("/dev/null");
  if (!dados_dir()[0]) { fprintf(stderr, "sem pasta gravavel\n"); return 2; }
  snprintf(dir, sizeof dir, "%s", dados_dir());
  snprintf(sub, sizeof sub, "%s/trailer", dir);
  mkdir(sub, 0755);
  snprintf(maior, sizeof maior, "%s/big.bin", sub);
  snprintf(menor, sizeof menor, "%s/mkvass-exemplo.txt", dir);
  snprintf(usuario, sizeof usuario, "%s/ajustes.txt", dir);
  snprintf(alvo, sizeof alvo, "%s/collectionsState", dir);
  /* NUVIO_QUOTA_CAP=4096: 3000 + 600 + 120 = 3720. Uma escrita de 2600
   * exige liberar o maior cache (3000), nao o menor (600). */
  payload = repetir('c', 2600);
  criar(maior, repetir('m', 3000));
  criar(menor, repetir('s', 600));
  criar(usuario, "dado-do-usuario");

  ok(dados_gravar("collectionsState", payload) == 1, "duravel venceu apos reclaim");
  ok(!lerArq(maior), "maior payload reconstruivel foi evictado");
  ok(lerArq(menor) != NULL, "cache menor preservado");
  lido = lerArq(usuario);
  ok(lido && !strcmp(lido, "dado-do-usuario"), "dado do usuario preservado");
  free(lido);
  lido = lerArq(alvo);
  ok(lido && !strcmp(lido, payload), "novo valor gravado intacto");
  free(lido);
  remove(alvo);
  remove(menor);

  /* Sem payload reconstruivel: a escrita falha sem destruir o arquivo antigo. */
  free(payload);
  payload = repetir('c', 4100);
  ok(dados_gravar("collectionsState", payload) == 0, "falha sem cache liberavel");
  lido = lerArq(usuario);
  ok(lido && !strcmp(lido, "dado-do-usuario"), "usuario intacto apos falha");
  free(lido);
  remove(usuario);
  free(payload);
  printf("%s\n", falhas ? "FALHAS" : "PASS");
  return falhas ? 1 : 0;
}
