#ifndef NV_FESTA_H
#define NV_FESTA_H
#ifdef NV_TPK_NUVIO_HOME
#include <SDL2/SDL.h>
// Watch Party (checkpoint 30): partyModels/partyApi/partyScreen oficiais.
// RPCs Supabase (watch_party_*) via nuvem_rpc_com com a sessao do usuario;
// o realtime (realtimeClient.js oficial: Phoenix sobre websocket) esta
// ligado: presenca por membro, playback do grupo aceito/publicado e a
// correcao aplicada no player (festa_passo_player em player.c).
enum {
  FESTA_OK = 0, FESTA_NOTFOUND, FESTA_FULL, FESTA_REMOVED, FESTA_ENDED,
  FESTA_RATELIMITED, FESTA_SIGNIN, FESTA_UNAVAILABLE, FESTA_NETWORK
};
#define FESTA_CODIGO_LEN 6
#define FESTA_MEMBROS_MAX 8

typedef struct { char id[96], nome[128]; } FestaMembro;
typedef struct {
  long long seq;
  char memberId[96];
  int  paused;
  long long positionMs;
  double rate;
  long long at;             // relogio do servidor (ms) de quem publicou
  char mediaKey[128];
  int  waiting;
} FestaPlayback;
typedef struct {
  char partyId[96], codigo[8], memberId[96], hostMemberId[96];
  int hostOnly, maxMembers;
  char mediaTitulo[192], mediaId[96], mediaTipo[16];
  int season, episode;
  FestaMembro membros[FESTA_MEMBROS_MAX];
  int nMembros;
  double serverTimeMs;
  FestaPlayback playback;   // party.playback do snapshot (decodePartySnapshot)
  int temPlayback;
} FestaSnapshot;
typedef struct {
  char mediaTitulo[192], hostNome[128];
  int membros, maxMembros;
  int erro;   // FESTA_* (campo error do preview)
} FestaPreview;

// Modelo puro do codigo (partyModels.js).
void festa_codigo_normalizar(const char *in, char *dst, unsigned tam);
int  festa_codigo_valido(const char *in);
void festa_codigo_formatar(const char *in, char *dst, unsigned tam);
int  festa_erro_de(const char *codigoServidor);
const char *festa_erro_texto(int erro);
int  festa_analisar_snapshot(const char *json, FestaSnapshot *out, int *erro);
int  festa_analisar_preview(const char *json, FestaPreview *out, int *erro);

// RPCs (bloqueiam; uso so no fio de trabalho). Devolvem FESTA_*.
int festa_rpc_habilitado(int *habilitado);
int festa_rpc_preview(const char *codigo, FestaPreview *out);
int festa_rpc_join(const char *codigo, FestaSnapshot *out);
int festa_rpc_criar(const char *mediaJson, const char *playbackJson, FestaSnapshot *out);
int festa_rpc_heartbeat(FestaSnapshot *out);
int festa_rpc_leave(void);
int festa_rpc_end(void);
int festa_rpc_host_only(int ligado, FestaSnapshot *out);
int festa_rpc_remover(const char *memberId, FestaSnapshot *out);

// Trabalho assincrono da tela: um job por vez num fio proprio.
enum { FESTA_JOB_NENHUM = 0, FESTA_JOB_HABILITADO, FESTA_JOB_PREVIEW,
       FESTA_JOB_JOIN, FESTA_JOB_HEARTBEAT, FESTA_JOB_LEAVE, FESTA_JOB_END,
       FESTA_JOB_HOSTONLY, FESTA_JOB_REMOVE, FESTA_JOB_PUBLICAR };
int  festa_trabalho_rodando(void);
int  festa_trabalho_tipo(void);
int  festa_trabalho_resultado(FestaSnapshot *snap, FestaPreview *prev, int *habilitado);
void festa_job_preview(const char *codigo);
void festa_job_join(const char *codigo);
void festa_job_heartbeat(void);
void festa_job_leave(void);
void festa_job_end(void);
void festa_job_hostonly(int ligado);
void festa_job_remover(const char *memberId);
void festa_job_habilitado(void);

// ---- presenca e playback remoto (realtime, partyModels/partySync) --------
// Status de membro do oficial (PartyMemberStatus).
enum {
  FESTA_ST_BROWSING = 0, FESTA_ST_LOADING, FESTA_ST_BUFFERING,
  FESTA_ST_READY, FESTA_ST_BEHIND, FESTA_ST_DESCONHECIDO = -1
};
typedef struct {
  char memberId[96];
  int  status;              // FESTA_ST_*
  char mediaKey[128];       // "" = null no oficial
  long behindMs;            // valido se temBehind
  int  temBehind;
} FestaPresenca;
int  festa_status_de(const char *nome);        // "ready" -> FESTA_ST_READY...
const char *festa_status_nome(int status);
int  festa_decodificar_presenca(const char *json, FestaPresenca *out);
int  festa_decodificar_playback(const char *json, FestaPlayback *out);
void festa_media_key(const char *tipo, const char *metaId, int season, int episode,
                     char *dst, unsigned tam);
const FestaPresenca *festa_presenca_de(const char *memberId);
int  festa_conectado(void);   // canal realtime assinado (ou desconectado)

// Relogio do servidor (PartyClock): ancora serie+amostra monotona.
void festa_relogio_amostrar(long long serverMs, unsigned monoMs);
long long festa_agora_servidor(unsigned monoMs);
void festa_relogio_reset(void);

// Regras puras de sincronia (PartySync.js).
long long festa_sync_esperado(const FestaPlayback *pb, long long nowServerMs, long long durMs);
int  festa_sync_mais_novo(const FestaPlayback *cand, const FestaPlayback *atual);
enum { FESTA_SYNC_OK = 0, FESTA_SYNC_BUSCAR, FESTA_SYNC_ACELERAR };
typedef struct { int tipo; long long posMs; double fator; } FestaCorrecao;
FestaCorrecao festa_sync_correcao(long long localMs, long long esperadoMs, int pausado, int acelerando);
long festa_sync_atraso_reportado(long gapMs);   // reportedGapMs (passos de 5s)

// Estado da sessao em andamento (para a tela e para o retorno ao app).
const FestaSnapshot *festa_atual(void);
int  festa_em_sessao(void);
int  festa_eh_host(void);
int  festa_pedido_media(char *id, unsigned tamId, int *season, int *episode); // consome

// Tela (TELA_FESTA).
int  festa_abrir(void);
int  festa_quer_sair(void);
void festa_evento(const SDL_Event *e);
void festa_atualizar(float dt, Uint32 agora);
void festa_desenhar(Uint32 agora);
int  festa_foco(void);        // parada focada (testes)
int  festa_modo(void);        // 0 join, 1 joined, 2 overview
const char *festa_codigo_tela(void);
int  festa_erro_tela(void);
int  festa_desconectado(void); // heartbeat falhou apos entrar: a visao geral
                               // fica, com o rotulo "Reconectando…" (oficial)

// Realtime: chamado do quadro do player (app/player) com o estado local;
// bombeia o canal, publica mudancas (pausa/busca/espera) e devolve a
// correcao a aplicar (buscar posicao / pausar-continuar). mediaKey local
// no formato festa_media_key; "" = nada tocando desta sessao.
typedef struct {
  int  tem;            // ha correcao ou estado para aplicar/publicar
  int  pausado;        // estado desejado (play/pause do grupo)
  int  buscar;         // ir para posMs
  long long posMs;
  int  temRate;        // aplicar rate (nudge do grupo ou rate do playback)
  double rate;
} FestaAcao;
FestaAcao festa_passo_player(int pausadoLocal, long long posLocalMs, long long durMs,
                             const char *mediaKeyLocal, int esperando, double rateLocal,
                             unsigned agoraMs);

// Fonte compartilhada do host (broadcast "stream"): o host liga a
// partilha na visao geral e o player publica a URL corrente; membros
// recebem e a folha de fontes injeta como entrada do host.
typedef struct {
  char url[4096];
  char mediaKey[128];
  char hostNome[128];
} FestaStream;
int  festa_definir_partilha(int ligada);   // so host; 0 se nao for
int  festa_compartilhando(void);
int  festa_url_partilhavel(const char *url);
void festa_partilhar_stream(const char *url, const char *mediaKey);
const FestaStream *festa_stream_recebido(void);
// 1 com a URL/nome do host para esta media (id tt..., temporada/episodio).
int  festa_stream_para(const char *metaId, int season, int episode,
                       char *url, unsigned tamUrl, char *hostNome, unsigned tamNome);
// Publica um estado proprio ja montado (testes/integracao fina).
void festa_publicar_playback(int pausado, long long posMs, double rate, int esperando,
                             const char *mediaKey, unsigned agoraMs);
// Ultimo playback remoto aceito (NULL se nenhum). Para o player/testes.
const FestaPlayback *festa_playback_remoto(void);
#endif
#endif
