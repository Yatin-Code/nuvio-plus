// Ficha de uma PESSOA do elenco e a filmografia dela.
//
// E o `openCastDetail` do app web (metaDetailsScreen.js:6165), que abre a tela
// castDetailScreen com /person/<id>?append_to_response=combined_credits do
// TMDB. O port mostrava o elenco e parava ali: clicar num rosto nao levava a
// lugar nenhum.
#ifndef NV_PESSOA_H
#define NV_PESSOA_H

#define PES_MAX 24

// Pede a ficha de `tmdbId`. Nao bloqueia. Reuses a completed matching id.
// Com `tmdbId` 0, chame pessoa_contexto_titulo antes: resolve pelo TMDB
// (creditos deste titulo, depois /search/person pelo nome exato).
void pessoa_pedir(long tmdbId, const char *nomeConhecido, const char *foto);
void pessoa_contexto_titulo(const char *imdb, const char *tipo);

// 1 quando ja ha o que desenhar.
int  pessoa_pronta(void);
// Latest request failed; selecting the person again retries it.
int pessoa_falhou(void);
#ifdef NV_TPK_NUVIO_HOME
// 1 entre o pedido e a resposta (dados ou falha): a tela desenha o esqueleto.
int pessoa_carregando(void);
// Reaproveita o ultimo pedido falhado (o retryLoad do castDetail oficial).
void pessoa_tentar_novamente(void);
#endif
const char *pessoa_nome(void);
const char *pessoa_foto(void);
const char *pessoa_bio(void);
// "Atuacao", "Direcao"... o known_for_department do TMDB, traduzido.
const char *pessoa_area(void);
#ifdef NV_TPK_NUVIO_HOME
const char *pessoa_nascimento(void);
const char *pessoa_falecimento(void);
const char *pessoa_local_nascimento(void);
#endif

// Filmografia, ja ordenada por popularidade (a mesma ordem do web).
int  pessoa_n_creditos(void);
const char *pessoa_credito_titulo(int i);
const char *pessoa_credito_papel(int i);
const char *pessoa_credito_ano(int i);
const char *pessoa_credito_poster(int i);
#ifdef NV_TPK_NUVIO_HOME
const char *pessoa_credito_backdrop(int i);
#endif
// IMDb id do titulo, quando o TMDB informa; vazio quando nao. Sem ele nao ha
// como abrir a pagina do titulo, entao o cartao fica so como informacao.
const char *pessoa_credito_imdb(int i);
// Id do titulo no TMDB e "movie"/"tv". O credito de combined_credits NAO traz
// imdb_id; e por estes dois que se chega ao id que o Cinemeta entende.
long pessoa_credito_tmdb(int i);
const char *pessoa_credito_tipo(int i);

#endif
