/* T113: profile invalidation without a directory-listing / getAllKeys
 * primitive, on the real homeestado call path. Seeds snapshots for several
 * profiles and owners via homeestado_iniciar + homeestado_salvar, then calls
 * homeestado_esquecer_perfil / homeestado_esquecer and checks isolation. */
#define _POSIX_C_SOURCE 200809L
#include "catalog43_common.h"
#include "homeestado.h"

extern void cat43_set_owner(const char *o);
extern void cat43_set_profile(int p);

static int falhas;
static void confere(const char *que, int ok) {
  printf("  %-80s %s\n", que, ok ? "ok" : "FALHOU");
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

static void saveRow(const char *chave) {
  CatFileira row[1] = {0};
  snprintf(row[0].chave, sizeof row[0].chave, "%s", chave);
  homeestado_salvar(row, 1);
}

int main(void) {
  char a1[96], a2[96], a3[96], b1[96], legado[] = "home-estado-v1.txt";

  cat43_limpar_arquivos();
  nomeArquivo(a1, sizeof a1, "owner-A", 1);
  nomeArquivo(a2, sizeof a2, "owner-A", 2);
  nomeArquivo(a3, sizeof a3, "owner-A", 3);
  nomeArquivo(b1, sizeof b1, "owner-B", 1);

  printf("T113 sementes por perfil/conta no caminho real:\n");
  cat43_set_owner("owner-A"); cat43_set_profile(1); homeestado_iniciar(); saveRow("a1-row");
  confere("perfil 1 de A gravado", cat43_idx(a1) >= 0);
  cat43_set_profile(2); homeestado_iniciar(); saveRow("a2-row");
  confere("perfil 2 de A gravado", cat43_idx(a2) >= 0);
  cat43_set_profile(3); homeestado_iniciar(); saveRow("a3-row");
  confere("perfil 3 de A gravado", cat43_idx(a3) >= 0);
  cat43_set_owner("owner-B"); cat43_set_profile(1); homeestado_iniciar(); saveRow("b1-row");
  confere("perfil 1 de B gravado", cat43_idx(b1) >= 0);
  confere("arquivo legado semeado", dados_gravar(legado, "ctx\tlegado\n"));

  printf("\nT113 invalidacao de UM perfil (sem getAllKeys):\n");
  cat43_set_owner("owner-A"); cat43_set_profile(1); homeestado_iniciar();
  homeestado_esquecer_perfil(2);
  confere("perfil 2 de A apagado", cat43_idx(a2) < 0);
  confere("perfil 1 de A preservado", cat43_idx(a1) >= 0);
  confere("perfil 3 de A preservado", cat43_idx(a3) >= 0);
  confere("perfil 1 de B preservado", cat43_idx(b1) >= 0);

  printf("\nT113 logout limpa todos os perfis do dono, nao de outra conta:\n");
  homeestado_esquecer_perfil(3);
  confere("perfil 3 de A apagado", cat43_idx(a3) < 0);
  homeestado_esquecer();
  confere("perfil 1 de A apagado no logout", cat43_idx(a1) < 0);
  confere("legado apagado no logout", cat43_idx(legado) < 0);
  confere("perfil 1 de B NAO e apagado pelo logout de A", cat43_idx(b1) >= 0);
  confere("estado em memoria invalidado", !homeestado_contexto_valido());

  printf("\nT113 fallback apos logout: proxima publicacao funciona:\n");
  homeestado_iniciar();
  confere("sem snapshot apos logout", !homeestado_contexto_valido());
  saveRow("a1-novo");
  confere("publicacao apos logout e valida", homeestado_contexto_valido() && cat43_idx(a1) >= 0);
  confere("snapshot de B intacto", cat43_idx(b1) >= 0);

  printf("\n%s\n", falhas ? "FALHOU" : "PASSOU");
  return falhas ? 1 : 0;
}
