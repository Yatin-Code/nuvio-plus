// T135/T141: grupos de aliases irmaos (buildMdbShowIdSiblings /
// buildSimklSiblings) e opt-out de calendario do Simkl
// (isSimklDroppedForContent). Espelha as assercoes dos testes JS
// data/repository/mdbListCalendarSiblings.test.mjs e
// data/repository/simklCalendarSiblings.test.mjs.
#include "../src/idirmaos.h"
#include <stdio.h>
#include <string.h>

static int falhas;
static void confereGrupo(const char *o_que, const char *fonte, const char *alias,
                         const char *const *esperado, int nEsp) {
  char out[16][IDIRMAOS_ALIAS_MAX];
  int n = idirmaos_irmaos(fonte, alias, out, 16), i, ok = (n == nEsp);
  if (ok) for (i = 0; i < nEsp; i++) if (strcmp(out[i], esperado[i])) ok = 0;
  printf("%s %s", ok ? "ok   " : "FALHA", o_que);
  if (!ok) {
    printf(" [obtido:");
    for (i = 0; i < n; i++) printf(" %s", out[i]);
    printf(" | esperado:");
    for (i = 0; i < nEsp; i++) printf(" %s", esperado[i]);
    printf("]");
  }
  printf("\n");
  if (!ok) falhas++;
}
static void confereInt(const char *o_que, int obtido, int esperado) {
  int ok = obtido == esperado;
  printf("%s %s\n", ok ? "ok   " : "FALHA", o_que);
  if (!ok) falhas++;
}

int main(void) {
  // --- T135 (MDBList): mdbAliases emite o imdb puro E com prefixo.
  const char *mdb1[] = { "tt1", "imdb:tt1", "tmdb:10", "tvdb:20" };
  const char *esp1[] = { "imdb:tt1", "tmdb:10", "tvdb:20" };
  const char *esp2[] = { "imdb:tt1", "tt1", "tvdb:20" };
  idirmaos_adicionar("mdblist", mdb1, 4);
  confereGrupo("mdb: irmaos de tt1", "mdblist", "tt1", esp1, 3);
  confereGrupo("mdb: irmaos de tmdb:10", "mdblist", "tmdb:10", esp2, 3);

  // Transitivo: a segunda linha so divide tmdb:10 e mesmo assim funde.
  idirmaos_limpar("mdblist");
  const char *mdbA[] = { "tt1", "imdb:tt1", "tmdb:10" };
  const char *mdbB[] = { "tmdb:10", "tvdb:20" };
  const char *esp3[] = { "imdb:tt1", "tmdb:10", "tt1" };
  idirmaos_adicionar("mdblist", mdbA, 3);
  idirmaos_adicionar("mdblist", mdbB, 2);
  confereGrupo("mdb: transitivo funde o grupo", "mdblist", "tvdb:20", esp3, 3);

  // Linha com um alias so nao cria grupo (filmes nem chegam aqui: quem
  // chama so adiciona series, como no oficial).
  idirmaos_limpar("mdblist");
  const char *mdbSingle[] = { "tmdb:5" };
  idirmaos_adicionar("mdblist", mdbSingle, 1);
  confereGrupo("mdb: alias unico sem irmaos", "mdblist", "tmdb:5", NULL, 0);
  confereGrupo("mdb: alias desconhecido sem irmaos", "mdblist", "tt999", NULL, 0);

  // --- T141 (Simkl): aliasesForMedia, imdb so puro.
  const char *sk1[] = { "mal:1", "kitsu:10", "simkl:100" };
  const char *sk2[] = { "mal:2", "kitsu:11", "simkl:101" };
  const char *esk1[] = { "mal:1", "simkl:100" };
  const char *esk2[] = { "kitsu:11", "simkl:101" };
  idirmaos_adicionar("simkl", sk1, 3);
  idirmaos_adicionar("simkl", sk2, 3);
  confereGrupo("simkl: irmaos de kitsu:10", "simkl", "kitsu:10", esk1, 2);
  confereGrupo("simkl: irmaos de mal:2", "simkl", "mal:2", esk2, 2);

  // Entradas fundidas dividem o grupo inteiro.
  idirmaos_limpar("simkl");
  const char *skA[] = { "mal:1", "kitsu:10" };
  const char *skB[] = { "kitsu:10", "simkl:100" };
  const char *esk3[] = { "mal:1", "simkl:100" };
  const char *esk4[] = { "kitsu:10", "mal:1" };
  idirmaos_adicionar("simkl", skA, 2);
  idirmaos_adicionar("simkl", skB, 2);
  confereGrupo("simkl: fundido, irmaos de kitsu:10", "simkl", "kitsu:10", esk3, 2);
  confereGrupo("simkl: fundido, irmaos de simkl:100", "simkl", "simkl:100", esk4, 2);

  // Opt-out: hold e dropped sao opt-outs de calendario; watching nao.
  idirmaos_limpar("simkl");
  const char *hold[] = { "mal:1", "kitsu:10" };
  const char *drop[] = { "mal:2", "kitsu:11" };
  idirmaos_optout_adicionar("simkl", hold, 2);
  idirmaos_optout_adicionar("simkl", drop, 2);
  confereInt("optout: hold kitsu:10", idirmaos_optout("simkl", "kitsu:10"), 1);
  confereInt("optout: dropped mal:2", idirmaos_optout("simkl", "mal:2"), 1);
  confereInt("optout: watching kitsu:12 nao", idirmaos_optout("simkl", "kitsu:12"), 0);
  confereInt("optout: vazio nao", idirmaos_optout("simkl", ""), 0);
  confereInt("optout: caixa nao importa", idirmaos_optout("simkl", "KITSU:10"), 1);

  // Fontes nao se misturam.
  confereGrupo("fontes separadas", "mdblist", "kitsu:10", NULL, 0);

  printf("%s\n", falhas ? "FALHAS" : "PASS");
  return falhas ? 1 : 0;
}
