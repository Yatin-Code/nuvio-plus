// Isolated local-file read status and allocation-failure checks. No network.
#include "dados.h"
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static int failBuffer;
void *__real_malloc(size_t);
void *__wrap_malloc(size_t n) {
  if (failBuffer) { failBuffer = 0; errno = ENOMEM; return NULL; }
  return __real_malloc(n);
}
int main(int argc, char **argv) {
  char *out = (char *)1;
  assert(argc == 2);
  assert(setenv("NUVIO_DADOS", argv[1], 1) == 0);
  dados_iniciar(NULL);
  assert(dados_ler_verificado("missing.txt", &out) == 0 && out == NULL);
  assert(dados_gravar("present.txt", "fixture data"));
  assert(dados_ler_verificado("present.txt", &out) == 1 && out && !strcmp(out, "fixture data"));
  free(out); out = NULL;
  failBuffer = 1;
  assert(dados_ler_verificado("present.txt", &out) == -1 && !out && !failBuffer);
  assert(dados_ler_verificado("../invalid", &out) == -1 && !out);
  char path[1024];
  assert(snprintf(path, sizeof path, "%s/not-file", dados_dir()) > 0);
  assert(mkdir(path, 0700) == 0);
  assert(dados_ler_verificado("not-file", &out) == -1 && !out);
  puts("PASS checked device file reads");
  return 0;
}
