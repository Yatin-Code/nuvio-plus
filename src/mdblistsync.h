// Motor de sincronizacao do tracking MDBList (mdbListTracking.js +
// mdbListTrackingCodec.js): atividades, diario, notas, drops, paginacao com
// cursor/offset, marca d'agua de 30 dias e aplicacao do diario por chave
// canonica. Os decodificadores de linhas (watched/playback/dropped) moram no
// mdbtrack; este modulo decide O QUE puxar e COMO aplicar, com o transporte
// injetado para os testes ficarem offline.
//
// Slice A (codecs + motor): o transporte real com o token do mdblistauth e a
// integracao no app vem no slice B, junto do scrobble.
#ifndef NV_MDBLISTSYNC_H
#define NV_MDBLISTSYNC_H

#include "mdbtrack.h"
#include <stddef.h>

// Vetor de linhas crescente: os decodificadores empurram nele. O chamador
// pode pre-capacitar (dados/cap) ou vir zerado; liberar e sempre do dono.
typedef struct {
  void *dados; int n, cap; size_t elem;
} MdbSyncVec;

// ---------------------------------------------------------------- atividades

// Par "chave": "valor" das atividades. Valor "" = null no web (o campo veio
// e foi apagado); par ausente = campo que nunca veio. Os dois diferem — o
// web compara undefined !== null e o diario muda por isso.
typedef struct {
  char chave[40];
  char valor[64];
} MdbSyncAtivPar;

typedef struct {
  MdbSyncAtivPar pares[12];
  int nPares;
  long long serverTimeMs;    // server_time obrigatorio e valido
} MdbSyncAtividades;

// 0 ok, -1 invalido (mdblist_invalid_response): payload sem uma das chaves
// watched_at/episode_watched_at/journal_at, server_time faltando ou
// *_at presente com valor que nao e nulo nem data valida.
int mdblistsync_decodificar_atividades(const char *json, MdbSyncAtividades *out);

// Valor da chave: NULL = campo ausente, "" = null no web, senao o texto.
const char *mdblistsync_atividade(const MdbSyncAtividades *a, const char *chave);

// changed(previous.activities, activities, padrao) do web. Um campo ausente
// e um campo null diferem; dois null sao iguais.
typedef enum {
  MDBSYNC_MUD_ASSISTIDOS = 0,   // /watched/ ou ^journal_at$
  MDBSYNC_MUD_PAUSADO,          // /paused/
  MDBSYNC_MUD_NOTAS,            // ^(rated_at|journal_at)$
  MDBSYNC_MUD_DROPPED           // /dropped/
} MdbSyncMudanca;
int mdblistsync_mudou(const MdbSyncAtividades *anterior, const MdbSyncAtividades *nova,
                      MdbSyncMudanca qual);

// ------------------------------------------------------------------- diario

typedef struct {
  MdbTrackTipo tipo;
  MdbIds ids;
  int season, episode;         // -1 onde nao se aplica
  int removido;                // status "removed"
  long long actionAtMs;
  long long updatedAtMs;       // value_at ?? action_at
  long epTmdb, epTvdb;
} MdbSyncDiario;

// Decodifica o payload de /sync/journal, empurrando linhas em `out`.
// Linhas "rated" sao puladas como no web (flatMap de []), linha watched
// malformada mata tudo. Devolve 0 ok, 1 quando o servidor pediu refetch
// inteiro (requires_full_sync === true — o null do web), -1 invalido.
int mdblistsync_decodificar_diario(const char *json, MdbSyncVec *out);

// -------------------------------------------------------------------- notas

typedef struct {
  MdbTrackTipo tipo;
  MdbIds ids;                  // ids do PAI (a obra) como no web
  int season, episode;         // -1 onde nao se aplica
  double nota;                 // rating_precise ?? rating, 0 < nota <= 10
  char ratedAt[48];
  long epTmdb, epTvdb;         // so episodio: ids do proprio episodio
} MdbSyncNota;

// Decodifica /sync/ratings, empurrando notas em `out`. Linha com nota
// invalida, sem pai, sem coordenada valida ou sem rated_at E PULADA
// (runCatching do Android), nao mata a resposta. Payload precisa ter ao
// menos uma das chaves movies/shows/seasons/episodes. 0 ok, -1 invalido.
int mdblistsync_decodificar_notas(const char *json, MdbSyncVec *out);

// ---------------------------------------------------------------- paginacao

// 1 empurrou, 0 sem memoria.
int mdblistsync_vec_empurra(MdbSyncVec *v, const void *linha);
void mdblistsync_vec_soltar(MdbSyncVec *v);

// Transporte injetado: um GET por pagina. Devolve o corpo (malloc, o
// chamador libera) quando o HTTP foi 200; NULL com *status = codigo HTTP
// (0/-1 para falha de transporte). `cursor` recebe o X-Next-Cursor quando o
// payload nao trouxer pagination.
typedef struct {
  char *(*pedir)(void *ctx, const char *caminho, const char *query,
                 char *cursor, int cursorTam, int *status);
  void *ctx;
} MdbSyncTransporte;

// Decodifica UMA pagina, empurrando linhas em `out`. 0 ok; 1 = pagina nula
// (requires_full_sync); -1 invalido.
typedef int (*MdbSyncPaginaFn)(const char *payload, MdbSyncVec *out);

// mdbTrackingPages: limit=1000, next_cursor do payload ou header, senao
// offset/limit/total; dedupe de query (loop de 1000 paginas = invalido);
// /sync/journal com 409 ou pagina nula devolve *nulo = 1; cursor nao pode
// aparecer no journal com offset, e cursor apaga o "since" da proxima pagina.
// Extras entram na query da primeira pagina e de todas as seguintes.
// Devolve 0 ok (out->n linhas), 1 nulo, -1 invalido, -2 transporte.
int mdblistsync_paginar(const MdbSyncTransporte *t, const char *caminho,
                        const char *const extras[][2], int nExtras,
                        MdbSyncPaginaFn decodificar,
                        MdbSyncVec *out, int *nulo);

// ------------------------------------------------------------------ retrato

typedef struct {
  MdbTrackLinha *assistidos; int nAssistidos;
  MdbTrackLinha *playback;   int nPlayback;
  MdbTrackDrop  *drops;      int nDrops;
  MdbSyncNota   *notas;      int nNotas;   // NULL = nunca puxadas (o null do web)
  MdbSyncAtividades ativi;   // activities do ultimo ciclo (compara o proximo)
  long long watermarkMs;     // -1 = nunca sincronizou
  long long checadoEmMs;     // checkedAt
  long long contaId;         // accountId da conta vinculada
  int inicializado, invalidado;
  int bucketAssistidos, bucketPlayback, bucketNotas;  // invalidatedBuckets
} MdbSyncRetrato;

void mdblistsync_retrato_limpar(MdbSyncRetrato *r);

// normalizeMdbSnapshot: agrupa linhas de assistidos+playback por qualquer
// alias, mescla ids (ultimo ganha por chave) e titulo, e deduplica pela
// chave canonica tipo:id:season:episode ficando com o updatedAt mais novo
// (empate: o de tras). Escreve NOVOS arrays (o chamador libera com free) e
// devolve o numero de linhas, ou -1 sem memoria.
int mdblistsync_normalizar(MdbTrackLinha *assistidos, int nA,
                           MdbTrackLinha *playback, int nP,
                           MdbTrackLinha **outA, int *nOutA,
                           MdbTrackLinha **outP, int *nOutP);

// Ramos do diario do synchronize: adiciona as linhas do diario ao playback
// para normalizar, resolve midia por alias e aplica mudancas ordenadas por
// actionAt sobre os assistidos (removido tira, senao mescla preservando o
// titulo conhecido). Devolve novos arrays; -1 sem memoria.
int mdblistsync_aplicar_diario(const MdbTrackLinha *assistidos, int nA,
                               const MdbTrackLinha *playback, int nP,
                               const MdbSyncDiario *diario, int nD,
                               MdbTrackLinha **outA, int *nOutA);

// ---------------------------------------------------------------- sincronizar

// synchronize(scope, previous, includeRatings) do mdbListTracking.js.
// incluirNotas = ratingSource === "mdblist". agoraMs vira checkedAt
// (guardado para o proximo ciclo) e contaId o accountId.
// Devolve 0 ok; -1 resposta invalida; -2 transporte falhou; -3 sem memoria.
// Falha de notas NAO e erro: o web engole e mantem as notas anteriores.
int mdblistsync_sincronizar(const MdbSyncTransporte *t,
                            const MdbSyncRetrato *anterior,
                            int incluirNotas, long long agoraMs,
                            long long contaId, MdbSyncRetrato *novo);

#endif
