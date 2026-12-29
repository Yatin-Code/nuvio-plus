// Grupos de aliases irmaos de uma serie (T135/T141).
//
// O oficial projeta, por fonte de progresso, um mapa alias -> irmaos
// (buildMdbShowIdSiblings em mdbListTrackingProjection.js,
// buildSimklSiblings em simklSyncService.js): linhas que dividem qualquer
// alias pertencem ao mesmo grupo, de forma transitiva, e o calendario
// colapsa as entradas do grupo numa so. Sem isto, a mesma serie registrada
// como "tt123" (pelo meta) e como "tmdb:45" (fallback do Simkl, p.ex.)
// aparece duas vezes, e a busca por um alias nao acha o registro feito
// pelo outro.
//
// As formas de alias sao as do oficial, por fonte:
//   MDBList (mdbAliases): o imdb entra DUAS vezes, puro ("tt123") e com o
//     prefixo ("imdb:tt123"); os demais sao "fonte:valor" ("tmdb:45").
//   Simkl (aliasesForMedia): o imdb entra so puro; os demais idem.
// Tudo em minusculas, como no oficial. Linhas de filme e linhas com um
// alias so nao criam grupo: quem chama decide pelo tipo e so adiciona
// series com 2+ aliases (a regra do tamanho fica aqui, como no oficial).
#ifndef NV_IDIRMAOS_H
#define NV_IDIRMAOS_H

#define IDIRMAOS_ALIAS_MAX 48

// Registra o grupo de uma linha. `aliases` sao as formas cruas (qualquer
// caixa); `n` < 2 nao cria grupo. Mesma `fonte` = mesmo espaco de nomes.
void idirmaos_adicionar(const char *fonte, const char *const *aliases, int n);

// Irmaos de `alias` na `fonte`, sem ele mesmo, em ordem de strcmp.
// Devolve quantos foram escritos em `out` (ate `max`).
int idirmaos_irmaos(const char *fonte, const char *alias,
                    char out[][IDIRMAOS_ALIAS_MAX], int max);

// Opt-out de calendario (isSimklDroppedForContent do oficial): serie em
// "hold"/"dropped" no Simkl nao entra no calendario nem como alvo.
void idirmaos_optout_adicionar(const char *fonte, const char *const *aliases, int n);
int  idirmaos_optout(const char *fonte, const char *alias);

// Esvazia uma fonte (ou todas, com NULL/""). Troca de perfil/sessao.
void idirmaos_limpar(const char *fonte);

#endif
