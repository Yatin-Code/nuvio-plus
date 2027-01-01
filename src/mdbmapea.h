// Servico de traducao de numeracao do MDBList (T136, S256) — porte de
// data/repository/mdbListEpisodeMappingService.js: o MDBList le e escreve
// episodios na numeracao do TMDB, o add-on (e o player) falam a sua; um anime
// que o TMDB lista como uma temporada pode ser duas ou mais para o add-on.
// O nucleo puro e o epmapa; ESTE modulo busca as duas listas (meta do add-on e
// TMDB), resolve o id do TMDB a partir do IMDb, guarda o mapa por show
// (200 entradas; resultado vazio expira em 2 min, como o web) e traduz
// coordenadas nos dois sentidos. A busca acontece sob trava: quem chega junto
// no mesmo show espera a mesma construcao (o in-flight do web).
//
// Sem mapa (listas indisponiveis, sem chave do TMDB, falha de rede) quem chama
// MANTEN a numeracao que ja tem — o web devolve null e os itens seguem como
// estao. O mapa nao depende de conta: trocar de perfil nao o invalida.
#ifndef NV_MDBMAPEA_H
#define NV_MDBMAPEA_H

#include "epmapa.h"
#include "mdbrecibo.h"

// 1 = traduziu: `fora` traz o episodio na numeracao do PROVEDOR (TMDB) e
// `*tmdbIdFora` (quando nao nulo) o id do show la. 0 = mantenha a numeracao.
// `showId` e o id do show no CATALOGO (imdb "tt..."); com NULL, a chave do
// cache sai de ids->tmdb ("tmdb:<id>"). `videoId`/`titulo` sao o que o gesto
// tem (o web manda os dois quando tem; sem titulo, o do episodio do add-on
// decide). So episodios remapeiam: filme e serie inteira voltam 0.
int mdbmapea_para_provedor(const char *showId, const MdbIds *ids, int temporada,
                           int episodio, const char *videoId, const char *titulo,
                           EmapaEp *fora, long *tmdbIdFora);

// O caminho de volta (numeracao do TMDB -> add-on): marcas de visto, retomada
// e pausado lidos do MDBList. 1 = traduziu, 0 = mantenha.
int mdbmapea_para_addon(const char *showId, const MdbIds *ids, int temporada,
                        int episodio, const char *titulo, EmapaEp *fora);

// 1 quando as coordenadas CASAM do lado do retrato: sem mapa, ou mapa com os
// MESMOS numeros de temporada. O clearProgress do web so apaga a sessao do
// retrato cujas coordenadas casam o videoId pedido — com numeracao remapeada
// elas nunca casam e o POST de limpeza nao sai.
int mdbmapea_numeros_casam(const char *showId, const MdbIds *ids);

// Higiene (o web limpa no teardown da sessao). Os mapas dependem so do add-on
// e do TMDB, nao de conta; hoje quem chama sao os testes.
void mdbmapea_limpar(void);

// Testes: fontes injetadas; NULL volta a producao (metaprov_meta e
// rede_baixar). `busca` devolve corpo mallocado (dono libera) ou NULL; `status`
// pode ser nulo. `chave` e a do TMDB (producao: desc_chave_tmdb_reserva);
// "" desliga o lado TMDB. `agora` alimenta os prazos do cache.
void mdbmapea_definir_fontes(char *(*meta)(const char *showId),
                             char *(*busca)(const char *url, int *status));
void mdbmapea_definir_chave(const char *(*chave)(void));
void mdbmapea_definir_agora(long long (*agora)(void));

#endif
