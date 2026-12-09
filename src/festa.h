#ifndef NV_FESTA_H
#define NV_FESTA_H
#ifdef NV_TPK_NUVIO_HOME
#include <SDL2/SDL.h>
// Watch Party (checkpoint 30): partyModels/partyApi/partyScreen oficiais.
// RPCs Supabase (watch_party_*) via nuvem_rpc_com com a sessao do usuario;
// o realtime (presence/broadcast para sincronizar playback) NAO esta
// ligado nesta fatia — a visao geral vem do snapshot das RPCs e o
// heartbeat periodico a mantem fresca. Registrado no PARITY-PLAN.
enum {
  FESTA_OK = 0, FESTA_NOTFOUND, FESTA_FULL, FESTA_REMOVED, FESTA_ENDED,
  FESTA_RATELIMITED, FESTA_SIGNIN, FESTA_UNAVAILABLE, FESTA_NETWORK
};
#define FESTA_CODIGO_LEN 6
#define FESTA_MEMBROS_MAX 8

typedef struct { char id[96], nome[128]; } FestaMembro;
typedef struct {
  char partyId[96], codigo[8], memberId[96], hostMemberId[96];
  int hostOnly, maxMembers;
  char mediaTitulo[192], mediaId[96], mediaTipo[16];
  int season, episode;
  FestaMembro membros[FESTA_MEMBROS_MAX];
  int nMembros;
  double serverTimeMs;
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
       FESTA_JOB_HOSTONLY, FESTA_JOB_REMOVE };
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
#endif
#endif
