/* T112: real call-path regression for the Home structural snapshot in
 * homeestado.c. Exercises homeestado_iniciar, homeestado_salvar,
 * homeestado_salvar_se_geracao, homeestado_geracao, homeestado_mudancas and
 * homeestado_esquecer over fake flat-file storage. No duplicate poster cache. */
#define _POSIX_C_SOURCE 200809L
#include "catalog43_common.h"
#include "homeestado.h"
#include <time.h>

extern void cat43_set_owner(const char *o);
extern void cat43_set_profile(int p);
extern void cat43_set_config(int c);
extern void cat43_set_ordem_conta(const char *const *chaves, int n, int oculta);

static int falhas;
static void confere(const char *que, int ok) {
  printf("  %-76s %s\n", que, ok ? "ok" : "FALHOU");
  if (!ok) falhas++;
}

static unsigned hashDonoTest(const char *s) {
  unsigned h = 2166136261u;
  for (; *s; s++) h = (h ^ (unsigned char)*s) * 16777619u;
  return (h ^ 0xffu) * 16777619u;
}

static void nomeArquivo(char *dst, size_t tam, const char *dono, int perfil) {
  snprintf(dst, tam, "home-estado-%08x-p%d.txt", hashDonoTest(dono), perfil);
}

static void saveRows(const char *a, const char *b) {
  CatFileira rows[2] = {0};
  snprintf(rows[0].chave, sizeof rows[0].chave, "%s", a);
  snprintf(rows[1].chave, sizeof rows[1].chave, "%s", b);
  homeestado_salvar(rows, 2);
}

int main(void) {
  char arq[96], linha[256];
  char *blob;
  long long agora = (long long)time(NULL);
  unsigned g;
  HomeContexto antes, depois;
  const char *ordemConta[2] = { "a_movie_top", "b_series_new" };

  cat43_limpar_arquivos();
  cat43_set_owner("owner-A"); cat43_set_profile(1); cat43_set_config(1);
  cat43_set_ordem_conta(NULL, 0, 0);

  printf("T112 caminho real: gravacao, versao, savedAt e ordem das chaves:\n");
  homeestado_iniciar();
  confere("arranque sem snapshot valido", !homeestado_contexto_valido());
  saveRows("row-a", "row-b");
  confere("publicacao torna snapshot valido", homeestado_contexto_valido());
  nomeArquivo(arq, sizeof arq, "owner-A", 1);
  blob = dados_ler(arq);
  confere("arquivo gravado com cabecalho de versao 3", blob &&
          !strncmp(blob, "nvhs\t3\n", 7));
  confere("assinatura snap=3 (sem ordemConta)", blob &&
          strstr(blob, "|snap=3|") != NULL);
  confere("savedAt gravado", blob && strstr(blob, "savedAt\t") != NULL);
  confere("linhas gravadas na ordem", blob &&
          strstr(blob, "row\trow-a\nrow\trow-b\n") != NULL);
  free(blob);

  homeestado_iniciar();
  confere("reinicio restaura snapshot", homeestado_contexto_valido());
  confere("duas chaves restauradas", homeestado_quantidade_fileiras() == 2);
  confere("ordem preservada (a=0, b=1)",
          homeestado_ordem_fileira("row-a") == 0 &&
          homeestado_ordem_fileira("row-b") == 1);

  printf("\nT112 ordem/visibilidade da conta nao invalidam o snapshot:\n");
  homeestado_contexto(&antes);
  g = homeestado_geracao();
  cat43_set_ordem_conta(ordemConta, 2, 1);
  homeestado_contexto(&depois);
  confere("homeestado_mudancas ainda relata ORDEM_CONTA",
          (homeestado_mudancas(&antes, &depois) & HOMEESTADO_MUDOU_ORDEM_CONTA) != 0);
  confere("geracao nao muda (assinatura nao inclui ordemConta)",
          homeestado_geracao() == g);
  confere("chaves buscadas continuam validas", homeestado_contexto_valido());
  homeestado_iniciar();
  confere("reinicio com outra ordem da conta reaproveita as chaves",
          homeestado_contexto_valido() && homeestado_tem_fileira("row-a"));
  cat43_set_ordem_conta(NULL, 0, 0);

  printf("\nT112 vencimento, versao antiga e fallback:\n");
  /* 13 h > TTL de 12 h: record vencido e apagado na leitura */
  saveRows("row-a", "row-b");
  snprintf(linha, sizeof linha, "savedAt\t%lld", agora - 13LL * 60 * 60);
  confere("savedAt adulterado para 13 h atras", cat43_substituir_linha(arq, "savedAt\t", linha));
  homeestado_iniciar();
  confere("snapshot vencido recusado", !homeestado_contexto_valido());
  confere("arquivo vencido apagado", cat43_idx(arq) < 0);
  confere("fallback util: nova publicacao funciona", (saveRows("row-c", "row-d"),
          homeestado_contexto_valido() && homeestado_tem_fileira("row-c")));

  /* versao antiga: apagada na leitura, nao interpretada como formato novo */
  snprintf(linha, sizeof linha, "nvhs\t%d", HOMEESTADO_SNAP_VERSAO - 1);
  confere("versao rebaixada para 2", cat43_substituir_linha(arq, "nvhs\t", linha));
  homeestado_iniciar();
  confere("versao antiga recusada e apagada", !homeestado_contexto_valido() && cat43_idx(arq) < 0);

  /* formato legado snap=2 sem cabecalho nvhs */
  dados_gravar(arq, "ctx\towner=1:owner-A|p=1|l=0|snap=2|ad=0|cfg=0\nrow\trow-old\n");
  homeestado_iniciar();
  confere("arquivo legado sem nvhs recusado e apagado",
          !homeestado_contexto_valido() && cat43_idx(arq) < 0);

  /* savedAt ausente/corrompido: recusado sem ler torto */
  saveRows("row-a", "row-b");
  cat43_substituir_linha(arq, "savedAt\t", "savedAt\t-nao-numero");
  homeestado_iniciar();
  confere("savedAt corrompido recusado e apagado", !homeestado_contexto_valido() && cat43_idx(arq) < 0);

  saveRows("row-a", "row-b");
  snprintf(linha, sizeof linha, "savedAt\t%lld", agora + 86400);
  cat43_substituir_linha(arq, "savedAt\t", linha);
  homeestado_iniciar();
  confere("data futura recusada", !homeestado_contexto_valido());
  saveRows("row-a", "row-b");
  cat43_substituir_linha(arq, "nvhs\t", "nvhs\t3junk");
  homeestado_iniciar();
  confere("versao com sufixo recusada", !homeestado_contexto_valido());
  saveRows("row-a", "row-b");
  blob = dados_ler(arq);
  if (blob && *blob) { blob[strlen(blob)-1] = 0; dados_gravar(arq, blob); }
  free(blob);
  homeestado_iniciar();
  confere("ultima linha truncada recusada", !homeestado_contexto_valido());

  printf("\nT112 isolamento de conta/perfil e publicacao tardia:\n");
  cat43_limpar_arquivos();
  cat43_set_owner("owner-A"); cat43_set_profile(1); cat43_set_config(1);
  homeestado_iniciar(); saveRows("row-A1-a", "row-A1-b");
  g = homeestado_geracao();
  cat43_set_owner("owner-B");
  confere("troca de dono invalida estado em memoria",
          (homeestado_geracao(), !homeestado_contexto_valido()));
  {
    CatFileira stale[1] = {0};
    snprintf(stale[0].chave, sizeof stale[0].chave, "stale-A");
    confere("publicador tardio nao persiste apos troca de dono",
            !homeestado_salvar_se_geracao(stale, 1, g));
  }
  homeestado_iniciar();
  confere("dono B sem snapshot proprio comeca sem chaves de A",
          !homeestado_contexto_valido() && !homeestado_tem_fileira("row-A1-a"));
  saveRows("row-B1-a", "row-B1-b");
  homeestado_iniciar();
  confere("dono B restaura so as chaves dele",
          homeestado_contexto_valido() && homeestado_tem_fileira("row-B1-a") &&
          !homeestado_tem_fileira("row-A1-a"));
  cat43_set_profile(2); homeestado_iniciar();
  confere("perfil 2 do dono B nao ve perfil 1",
          !homeestado_contexto_valido() && !homeestado_tem_fileira("row-B1-a"));
  saveRows("row-B2-a", "row-B2-b");
  cat43_set_owner("owner-A"); cat43_set_profile(1); homeestado_iniciar();
  confere("volta a dono A/perfil 1 restaura so as chaves dele",
          homeestado_tem_fileira("row-A1-a") && homeestado_tem_fileira("row-A1-b") &&
          !homeestado_tem_fileira("row-B1-a") && !homeestado_tem_fileira("row-B2-a"));

  printf("\nT112 mudanca de configuracao continua invalidando:\n");
  cat43_set_config(2);
  confere("config explicita invalida geracao",
          (homeestado_geracao(), !homeestado_contexto_valido()));
  homeestado_iniciar();
  confere("reinicio com config nova recusa snapshot antigo", !homeestado_contexto_valido());

  printf("\n%s\n", falhas ? "FALHOU" : "PASSOU");
  return falhas ? 1 : 0;
}
