// ENTIDADE DO TMDB (produtora ou rede) ABERTA A PARTIR DA PAGINA DO TITULO.
//
// O OK num logo da secao "Estudios" (detail.c, SEC_ESTUDIOS) ja abria a grade
// do vertudo, mas com UMA fonte so: um discover do tipo da obra aberta. A tela
// oficial (tmdbEntityBrowseScreen.js) monta ate SEIS fileiras — popular,
// top rated e recentes para filme e para serie (rede so tem serie) — na ordem
// que buildEntityMediaOrder escolhe a partir do tipo da obra de origem.
//
// Este modulo so CONSTROI a pasta sintetica. A grade, as abas, a paginacao e o
// Voltar continuam sendo os do vertudo: nada aqui duplica tela nem inventa
// contrato de servidor. A montagem fica separada para poder ser medida sem
// rede (tests/tmdb_entity_nuvio.c).
#ifndef NV_TMDBENT_H
#define NV_TMDBENT_H
#include "colecoes.h"

#ifdef NV_TPK_NUVIO_HOME
// Teto de fontes: filme x (popular, top, recente) + serie x (popular, top,
// recente). Rede usa so as tres de serie.
#define NV_TMDBENT_MAX 6

// Preenche `pasta` e `fontes` (NV_TMDBENT_MAX posicoes) com as fileiras do
// TMDB para a entidade `tmdbId`. `rede` != 0 = NETWORK (so serie); caso
// contrario = COMPANY. `midia` e "TV" quando o titulo de origem e serie e
// decide qual grupo vem primeiro — a mesma regra do app oficial.
//
// Devolve quantas fontes montou; 0 quando falta id valido. `logo` pode ser ""
// (o cabecalho do vertudo cai no nome). `pasta->sources` aponta para `fontes`,
// entao os dois precisam viver enquanto a grade estiver aberta (detail.c usa
// armazenamento estatico).
int tmdbent_montar(const char *nome, long tmdbId, int rede, const char *midia,
                   const char *logo, ColFolder *pasta, ColSource *fontes);
#endif

#endif
