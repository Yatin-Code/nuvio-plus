// Coverage-17 R14 / T350: recent-search normalization against
// reference-js/data/local/searchHistoryStore.js (save/remove/list).
//
// SearchHistoryStore lowercases the query with String.prototype.toLowerCase()
// for dedupe and removes existing entries that are a prefix of the new query;
// it also trims Unicode whitespace. The native buscasrec.c used ASCII-only case
// folding and exact dedupe, so accented and Cyrillic repeats piled up and
// longer refinements kept their shorter prefixes on screen.
#include "buscasrec.h"
#include "dados.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static int perfil = 1;
int perfis_ativo(void) { return perfil; }

static int falhas;
static void confere(const char *o_que, int ok) {
  printf("  %-62s %s\n", o_que, ok ? "ok" : "FALHOU");
  if (!ok) falhas++;
}
static void recarregar(void) { int p = perfil; perfil = 99; buscasrec_n(); perfil = p; }

int main(void) {
  const char *dir = getenv("NUVIO_DADOS");
  if (!dir || !*dir) { puts("NUVIO_DADOS nao definido"); return 2; }
  dados_iniciar(dir);

  puts("buscas recentes vs SearchHistoryStore:");
  buscasrec_limpar();
  buscasrec_registrar("\xc3\x89l\xc3\xa9gance");
  buscasrec_registrar("\xc3\xa9l\xc3\xa9gance");
  recarregar();
  confere("repetido acentuado com caixa diferente nao duplica",
          buscasrec_n() == 1 && !strcmp(buscasrec_termo(0), "\xc3\xa9l\xc3\xa9gance"));

  buscasrec_limpar();
  buscasrec_registrar("\xd0\x94\xd0\xa0\xd0\xa3\xd0\x97\xd0\xac\xd0\xaf");
  buscasrec_registrar("\xd0\xb4\xd1\x80\xd1\x83\xd0\xb7\xd1\x8c\xd1\x8f");
  recarregar();
  confere("repetido cirilico com caixa diferente nao duplica", buscasrec_n() == 1);

  buscasrec_limpar();
  buscasrec_registrar("matrix");
  buscasrec_registrar("matrixs");
  recarregar();
  confere("prefixo some ao registrar termo mais longo (save)",
          buscasrec_n() == 1 && !strcmp(buscasrec_termo(0), "matrixs"));

  buscasrec_limpar();
  buscasrec_registrar("dune");
  buscasrec_registrar("dune part two");
  recarregar();
  confere("prefixo multi-palavra tambem some",
          buscasrec_n() == 1 && !strcmp(buscasrec_termo(0), "dune part two"));

  buscasrec_limpar();
  buscasrec_registrar("matrixs");
  buscasrec_registrar("matrix");
  recarregar();
  confere("termo mais curto NAO apaga o mais longo (save)",
          buscasrec_n() == 2 && !strcmp(buscasrec_termo(0), "matrix") &&
          !strcmp(buscasrec_termo(1), "matrixs"));

  buscasrec_limpar();
  buscasrec_registrar("\xc2\xa0" "dune" "\xc2\xa0");
  recarregar();
  confere("espaco nao separavel (NBSP) e aparado como no trim()",
          buscasrec_n() == 1 && !strcmp(buscasrec_termo(0), "dune"));

  buscasrec_limpar();
  buscasrec_registrar("Dune");
  buscasrec_registrar("DUNE");
  recarregar();
  confere("troca de caixa no topo atualiza a grafia",
          buscasrec_n() == 1 && !strcmp(buscasrec_termo(0), "DUNE"));

  { char caminho[512];
    struct stat antes, depois;
    snprintf(caminho, sizeof caminho, "%s/buscas-p1.txt", dir);
    int temAntes = stat(caminho, &antes) == 0;
    buscasrec_registrar("DUNE");
    int temDepois = stat(caminho, &depois) == 0;
    confere("mesma grafia no topo nao reescreve o arquivo",
            temAntes && temDepois && antes.st_ino == depois.st_ino &&
#ifdef __APPLE__
            antes.st_mtimespec.tv_sec == depois.st_mtimespec.tv_sec &&
            antes.st_mtimespec.tv_nsec == depois.st_mtimespec.tv_nsec &&
#else
            antes.st_mtim.tv_sec == depois.st_mtim.tv_sec &&
            antes.st_mtim.tv_nsec == depois.st_mtim.tv_nsec &&
#endif
            buscasrec_n() == 1 && !strcmp(buscasrec_termo(0), "DUNE")); }

  buscasrec_limpar();
  printf("search182_recentes: %s\n", falhas ? "FALHOU" : "tudo ok");
  return falhas ? 1 : 0;
}
