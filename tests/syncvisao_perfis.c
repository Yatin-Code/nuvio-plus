// Linhas POR PERFIL do cartao de conta do oficial (get_sync_overview).
// So com NV_TPK_NUVIO_HOME: tests/syncvisao_perfis.sh compila com a flag.
//
// O ciclo nativo roda so o perfil ativo, entao as contagens dos outros perfis
// nascem de get_sync_overview — o mesmo RPC que o oficial chama em
// fetchAccountSyncOverview. Aqui: o parser puro contra fixtures (uniao de ids
// dos buckets, ordenacao, id 0 so no Total, perfil so no bucket profiles,
// numero como string, array embrulhado, documento invalido) e o ciclo real
// de sync.c contra o fake de tests/syncordem.c, com o perfil 2 ativo e a
// linha do perfil 1 conferida — a que o legado nunca teve como preencher.
#define main syncordem_main
#include "syncordem.c"
#include "nvtmp.h"
#undef main
#include <assert.h>

static int falhasVp;
static void confereL(const char *o_que, long obtido, long esperado) {
  int ok = obtido == esperado;
  printf("  %-58s %s (%ld)\n", o_que, ok ? "ok" : "FALHOU", obtido);
  if (!ok) { printf("      esperado %ld\n", esperado); falhasVp++; }
}
static void confereTxt(const char *o_que, const char *obtido, const char *esperado) {
  int ok = obtido && !strcmp(obtido, esperado);
  printf("  %-58s %s (%s)\n", o_que, ok ? "ok" : "FALHOU", obtido ? obtido : "(null)");
  if (!ok) { printf("      esperado %s\n", esperado); falhasVp++; }
}

int main(void) {
  SyncVisaoPerfil linhas[8];
  SyncVisao tot;
  int n;

  setvbuf(stdout, NULL, _IOLBF, 0);
  puts("-- parser: uniao de ids, ordem, Total e defaults do oficial");
  n = sync_visao_perfis_parse(
      "{\"watch_progress\":{\"2\":5,\"0\":7,\"1\":3},\"addons\":{\"2\":1,\"1\":2},"
      "\"profiles\":{\"3\":{\"name\":\"So Nome\",\"color\":\"#ABCDEF\"},"
      "\"1\":{\"name\":\"Um\"}},\"watched_items\":{\"1\":\"9\"}}",
      linhas, 8, &tot);
  confereL("linhas (1,2 dos buckets + 3 so do profiles)", n, 3);
  confereL("ordem: linha 0 e o perfil 1", linhas[0].perfil, 1);
  confereL("perfil 1 addons", linhas[0].addons, 2);
  confereL("perfil 1 progresso", linhas[0].progresso, 3);
  confereL("perfil 1 assistidos (string numerica)", linhas[0].assistidos, 9);
  confereL("perfil 1 biblioteca ausente vira 0", linhas[0].biblioteca, 0);
  confereTxt("perfil 1 nome do bucket profiles", linhas[0].nome, "Um");
  confereL("ordem: linha 1 e o perfil 2", linhas[1].perfil, 2);
  confereL("perfil 2 addons", linhas[1].addons, 1);
  confereL("perfil 2 progresso", linhas[1].progresso, 5);
  confereL("ordem: linha 2 e o perfil 3", linhas[2].perfil, 3);
  confereL("perfil 3 (so profiles) addons zerado", linhas[2].addons, 0);
  confereTxt("perfil 3 nome", linhas[2].nome, "So Nome");
  confereTxt("perfil 3 cor", linhas[2].cor, "#ABCDEF");
  confereL("total addons", tot.addons, 3);
  confereL("total progresso soma ate o id 0", tot.progresso, 15);
  confereL("total assistidos", tot.assistidos, 9);
  confereL("total plugins sem bucket", tot.plugins, 0);

  puts("-- parser: formatos embrulhados e invalidos");
  n = sync_visao_perfis_parse("[{\"addons\":{\"4\":2}}]", linhas, 8, &tot);
  confereL("array [objeto] desembrulha", n, 1);
  confereL("perfil 4 addons", linhas[0].addons, 2);
  confereL("total addons do array", tot.addons, 2);
  n = sync_visao_perfis_parse("[]", linhas, 8, &tot);
  confereL("array vazio e overview vazio", n, 0);
  confereL("total do array vazio", tot.addons + tot.progresso, 0);
  confereL("lixo nao e documento", sync_visao_perfis_parse("lixo", linhas, 8, &tot), -1);
  confereL("NULL nao e documento", sync_visao_perfis_parse(NULL, linhas, 8, &tot), -1);
  confereL("numero solto nao e documento", sync_visao_perfis_parse("42", linhas, 8, &tot), -1);

  puts("-- parser: valores que nao contam");
  n = sync_visao_perfis_parse("{\"addons\":{\"1\":-3,\"2\":\"x\",\"3\":2.9}}",
                              linhas, 8, &tot);
  confereL("negativo, nao-numero e fracionario viram linhas", n, 3);
  confereL("negativo conta 0", linhas[0].addons, 0);
  confereL("nao-numero conta 0", linhas[1].addons, 0);
  confereL("fracionario trunca", linhas[2].addons, 2);
  confereL("total so do valido", tot.addons, 2);

  puts("-- parser: max menor que o numero de linhas");
  n = sync_visao_perfis_parse("{\"addons\":{\"1\":1,\"2\":2}}", linhas, 1, &tot);
  confereL("devolve o total de linhas mesmo truncando a copia", n, 2);
  confereL("copia a primeira (menor id)", linhas[0].perfil, 1);

  puts("-- ciclo real (fake de syncordem): perfil 2 ativo, linha do 1 publicada");
  escolher(2);
  confereL("antes do ciclo nada publicado", sync_visao_perfis(linhas, 8), -1);
  confereL("antes do ciclo sem totais", sync_visao_total(&tot), 0);
  ciclo();
  n = sync_visao_perfis(linhas, 8);
  confereL("linhas publicadas apos o ciclo", n, 2);
  if (n == 2) {
    confereL("linha do perfil NAO ativo: perfil", linhas[0].perfil, 1);
    confereL("perfil 1 addons do overview", linhas[0].addons, 7);
    confereL("perfil 1 biblioteca do overview", linhas[0].biblioteca, 40);
    confereL("perfil 1 progresso do overview", linhas[0].progresso, 90);
    confereL("perfil 1 assistidos do overview", linhas[0].assistidos, 80);
    confereL("perfil 1 plugins ausente vira 0", linhas[0].plugins, 0);
    confereTxt("perfil 1 nome", linhas[0].nome, "Casa");
    confereL("linha do perfil ativo: perfil", linhas[1].perfil, 2);
    confereL("perfil 2 addons do overview", linhas[1].addons, 12);
    confereL("perfil 2 plugins do overview", linhas[1].plugins, 3);
  }
  confereL("totais publicados", sync_visao_total(&tot), 1);
  confereL("total addons (1+2)", tot.addons, 19);
  confereL("total plugins", tot.plugins, 3);
  confereL("total biblioteca (40+48)", tot.biblioteca, 88);
  confereL("total progresso (90+120)", tot.progresso, 210);
  confereL("total assistidos (80+96)", tot.assistidos, 176);
  { // O legado continua intocado: o resumo do ciclo segue sendo o do ativo.
    SyncVisao ativa;
    confereL("sync_visao do ciclo continua do ativo", sync_visao(&ativa) && ativa.perfil == 2, 1);
  }

  if (falhasVp) { printf("syncvisao_perfis: FALHOU (%d)\n", falhasVp); return 1; }
  puts("syncvisao_perfis: ok");
  return 0;
}
