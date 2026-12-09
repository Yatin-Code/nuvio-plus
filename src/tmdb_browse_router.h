// ROTEADOR DA TELA "TMDB ENTITY BROWSE" (checkpoint 21) — o lado de app.c da
// rota tmdbEntityBrowse: quem busca o retrato da entidade e publica na tela,
// como o TmdbMetadataService.fetchEntityBrowse faz na web
// (tmdbMetadataServiceMethods-01-fetch-enrichment.js:180-259). A tela
// (tmdb_browse.c) nao faz rede nem disco.
#ifndef NV_TMDB_BROWSE_ROUTER_H
#define NV_TMDB_BROWSE_ROUTER_H
#include <stddef.h>
#include "tmdb_browse.h"

#ifdef NV_TPK_NUVIO_HOME

// Abre a tela (tmdb_browse_abrir) e dispara o fetch do retrato num fio de
// fundo. A pagina do titulo fica viva embaixo; o roteador em app.c decide
// quando devolver o controle a ela.
void tmdb_browse_router_abrir(const TmdbBrowseParams *p);

// Informa se a rota do browse ainda esta no topo. Abrir um detalhe a partir
// de um cartaz empilha o detalhe sobre ela; Voltar ao detalhe devolve o browse.
int tmdb_browse_router_no_topo(void);

// Fecha a tela e invalida qualquer fetch em curso (o resultado tarde nao
// publica, como o loadToken oficial).
void tmdb_browse_router_fechar(void);

// Bombeia do loop de UI: publica o retrato pronto, alimenta a tela
// (tmdb_browse_atualizar) e consome os pedidos dela (sair, detalhe, pagina).
void tmdb_browse_router_atualizar(float dt, unsigned agora);

#endif /* NV_TPK_NUVIO_HOME */
#endif
