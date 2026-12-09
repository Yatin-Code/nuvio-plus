// Ver festa.h. So existe com NV_TPK_NUVIO_HOME.
#ifdef NV_TPK_NUVIO_HOME
#include "festa.h"
#include "idioma.h"
#include "js.h"
#include "jsw.h"
#include "nuvem.h"
#include "sessao.h"
#include "perfis.h"
#include "gfx.h"
#include "text.h"
#include "layout.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <strings.h>
#include <ctype.h>
#include <pthread.h>

// ------------------------------------------------------------ codigo (puro)
static const char *ALFABETO = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";

void festa_codigo_normalizar(const char *in, char *dst, unsigned tam) {
  unsigned n = 0;
  if (!dst || tam == 0) return;
  dst[0] = 0;
  if (!in) return;
  for (; *in && n + 1 < tam; in++) {
    char c = (char)toupper((unsigned char)*in), *a;
    for (a = (char *)ALFABETO; *a; a++) if (*a == c) { dst[n++] = c; break; }
  }
  dst[n] = 0;
}
int festa_codigo_valido(const char *in) {
  char buf[FESTA_CODIGO_LEN + 32];
  festa_codigo_normalizar(in, buf, sizeof buf);
  return strlen(buf) == FESTA_CODIGO_LEN;
}
void festa_codigo_formatar(const char *in, char *dst, unsigned tam) {
  char buf[64];
  festa_codigo_normalizar(in, buf, sizeof buf);
  if (strlen(buf) == FESTA_CODIGO_LEN)
    snprintf(dst, tam, "%.3s %.3s", buf, buf + 3);
  else
    snprintf(dst, tam, "%s", buf);
}

int festa_erro_de(const char *codigoServidor) {
  if (!codigoServidor || !*codigoServidor) return FESTA_NETWORK;
  if (!strcmp(codigoServidor, "party_not_found")) return FESTA_NOTFOUND;
  if (!strcmp(codigoServidor, "party_full")) return FESTA_FULL;
  if (!strcmp(codigoServidor, "removed") || !strcmp(codigoServidor, "not_member")) return FESTA_REMOVED;
  if (!strcmp(codigoServidor, "party_ended")) return FESTA_ENDED;
  if (!strcmp(codigoServidor, "rate_limited")) return FESTA_RATELIMITED;
  if (!strcmp(codigoServidor, "unavailable")) return FESTA_UNAVAILABLE;
  return FESTA_NETWORK;
}

const char *festa_erro_texto(int erro) {
  switch (erro) {
    case FESTA_NOTFOUND: return i18n("Não encontramos nenhuma sessão com esse código.");
    case FESTA_FULL: return i18n("Esta sessão está lotada.");
    case FESTA_REMOVED: return i18n("Você não pode entrar nesta sessão.");
    case FESTA_ENDED: return i18n("Esta sessão já foi encerrada.");
    case FESTA_RATELIMITED: return i18n("Muitas tentativas. Tente novamente em alguns minutos.");
    case FESTA_SIGNIN: return i18n("Entre na sua conta do Nuvio para assistir com amigos.");
    case FESTA_UNAVAILABLE: return i18n("O recurso Assistir juntos não está disponível no momento.");
    default: return i18n("Não foi possível conectar à sessão. Verifique sua conexão.");
  }
}

// ------------------------------------------------------------ decode (puro)
static int boolSpan(const char *ini, const char *chave) {
  char bruto[64], *p = bruto;
  if (!js_bruto(ini, NULL, chave, bruto, sizeof bruto)) return 0;
  while (*p == ' ' || *p == '\t') p++;
  return !strncmp(p, "true", 4) && (p[4] == 0 || p[4] == ',' || p[4] == '}' || p[4] == ' ' || p[4] == '\n');
}
static int textoSpan(const char *ini, const char *chave, char *dst, unsigned tam) {
  char *p;
  dst[0] = 0;
  if (!js_texto(ini, NULL, chave, dst, tam)) return 0;
  p = dst;
  while (*p == ' ' || *p == '\t') p++;
  if (p != dst) memmove(dst, p, strlen(p) + 1);
  return 1;
}

static void analisarMembroSpan(const char *span, FestaMembro *m) {
  memset(m, 0, sizeof *m);
  textoSpan(span, "id", m->id, sizeof m->id);
  textoSpan(span, "display_name", m->nome, sizeof m->nome);
}

int festa_analisar_snapshot(const char *json, FestaSnapshot *out, int *erro) {
  char erroStr[128], party[8192], media[4096];
  const char *elem;
  int n = 0;
  if (erro) *erro = FESTA_OK;
  memset(out, 0, sizeof *out);
  out->maxMembers = 3;
  if (!json) { if (erro) *erro = FESTA_NETWORK; return FESTA_NETWORK; }
  if (js_texto(json, NULL, "error", erroStr, sizeof erroStr) && erroStr[0]) {
    int e = festa_erro_de(erroStr);
    if (erro) *erro = e;
    return e;
  }
  if (!js_bruto(json, NULL, "party", party, sizeof party)) {
    /* decodePartySnapshot oficial aceita party nula (ex.: apos sair); o
       snapshot vazio zera a sessao no chamador. */
    return FESTA_OK;
  }
  if (!textoSpan(party, "id", out->partyId, sizeof out->partyId) ||
      !textoSpan(party, "code", out->codigo, sizeof out->codigo)) {
    if (erro) *erro = FESTA_NETWORK;
    return FESTA_NETWORK;
  }
  textoSpan(party, "host_member_id", out->hostMemberId, sizeof out->hostMemberId);
  textoSpan(json, "member_id", out->memberId, sizeof out->memberId);
  out->hostOnly = boolSpan(party, "host_only");
  { double mm = js_num(party, NULL, "max_members", 3.0);
    if (mm >= 1) out->maxMembers = (int)mm; }
  out->serverTimeMs = js_num(json, NULL, "server_time_ms", 0.0);
  if (js_bruto(party, NULL, "media", media, sizeof media)) {
    textoSpan(media, "title", out->mediaTitulo, sizeof out->mediaTitulo);
    textoSpan(media, "meta_id", out->mediaId, sizeof out->mediaId);
    textoSpan(media, "meta_type", out->mediaTipo, sizeof out->mediaTipo);
    out->season = (int)js_num(media, NULL, "season", 0.0);
    out->episode = (int)js_num(media, NULL, "episode", 0.0);
  }
  elem = js_array(json, NULL, "members");
  while (elem && n < FESTA_MEMBROS_MAX) {
    FestaMembro m;
    analisarMembroSpan(elem, &m);
    if (m.id[0]) out->membros[n++] = m;
    elem = js_prox(js_fim(elem));   /* js_prox espera o fim do elemento */
  }
  out->nMembros = n;
  return FESTA_OK;
}

int festa_analisar_preview(const char *json, FestaPreview *out, int *erro) {
  char media[4096], host[1024], erroStr[128];
  if (erro) *erro = FESTA_OK;
  memset(out, 0, sizeof *out);
  if (!json) { if (erro) *erro = FESTA_NETWORK; return FESTA_NETWORK; }
  if (js_texto(json, NULL, "error", erroStr, sizeof erroStr) && erroStr[0]) {
    int e = festa_erro_de(erroStr);
    out->erro = e;
    if (erro) *erro = e;
    return e;
  }
  if (js_bruto(json, NULL, "media", media, sizeof media))
    textoSpan(media, "title", out->mediaTitulo, sizeof out->mediaTitulo);
  if (js_bruto(json, NULL, "host", host, sizeof host))
    textoSpan(host, "display_name", out->hostNome, sizeof out->hostNome);
  out->membros = (int)js_num(json, NULL, "members", 0.0);
  out->maxMembros = (int)js_num(json, NULL, "max_members", 0.0);
  return FESTA_OK;
}

// ------------------------------------------------------------ RPC
static FestaSnapshot sessaoAtual;
static int emSessao, pedidoMedia;

static char festaJwt[3000];   // so o fio de trabalho chama identidade/RPC

static void deviceIdAtual(char *dst, unsigned tam) {
  char usuario[128] = "";
  unsigned long long h = 1469598103934665603ull;
  const char *p;
  sessao_identidade_local_copiar(usuario, sizeof usuario, festaJwt, sizeof festaJwt);
  for (p = usuario; *p; p++) { h ^= (unsigned char)*p; h *= 1099511628211ull; }
  h ^= (unsigned long long)perfis_ativo() + 0x9e37ull;
  snprintf(dst, tam, "nuvio-tv-%llx", h);
}

static void identidadeParams(Jsw *w, int comIndicePerfil) {
  char device[80];
  const ContaPerfil *perfil = perfis_item_ativo();
  deviceIdAtual(device, sizeof device);
  jsw_cs(w, "p_device_id", device);
  jsw_cs(w, "p_display_name", perfil && perfil->nome[0] ? perfil->nome : "TV");
  jsw_cs(w, "p_avatar_url", perfil && perfil->avatarUrl[0] ? perfil->avatarUrl : NULL);
  jsw_cs(w, "p_avatar_color", perfil && perfil->corHex[0] ? perfil->corHex : NULL);
  if (comIndicePerfil) jsw_ci(w, "p_profile_index", perfis_ativo());
}

static char *rpcBruta(const char *nome, const char *params, int *status, char *codServidor, unsigned tamCod) {
  static char tok[3000];
  char *corpo;
  if (codServidor && tamCod) codServidor[0] = 0;
  if (!sessao_token_copiar(tok, sizeof tok)) return NULL;
  corpo = nuvem_rpc_com(nome, params, tok, status);
  if (corpo && codServidor)
    js_texto(corpo, NULL, "code", codServidor, tamCod);
  return corpo;
}

static int chamarSnapshot(const char *nome, const char *params, FestaSnapshot *out, char *cod, unsigned tamCod) {
  int status = 0, erro = FESTA_OK;
  char *corpo = rpcBruta(nome, params, &status, cod, tamCod);
  if (!corpo) return FESTA_NETWORK;
  if (status >= 400) {
    int e = festa_erro_de(cod);
    free(corpo);
    return e;
  }
  erro = festa_analisar_snapshot(corpo, out, NULL);
  free(corpo);
  return erro;
}

static int comIdentidade(const char *nome, void (*extra)(Jsw *), FestaSnapshot *out) {
  int tenta;
  for (tenta = 0; tenta < 2; tenta++) {
    Jsw w;
    char cod[128] = "";
    int r;
    jsw_iniciar(&w);
    jsw_obj_ini(&w);
    identidadeParams(&w, tenta == 0);
    if (extra) extra(&w);
    jsw_obj_fim(&w);
    if (w.erro) { jsw_livre(&w); return FESTA_NETWORK; }
    r = chamarSnapshot(nome, jsw_texto_final(&w), out, cod, sizeof cod);
    jsw_livre(&w);
    if (r == FESTA_NETWORK && !strcmp(cod, "PGRST202") && tenta == 0) continue;
    return r;
  }
  return FESTA_NETWORK;
}

static const char *extraCodigo;
static void porCodigo(Jsw *w) { jsw_cs(w, "p_code", extraCodigo); }
static const char *extraMediaJson, *extraPlaybackJson;
static void porCriar(Jsw *w) {
  jsw_chave(w, "p_media");
  if (extraMediaJson && extraMediaJson[0]) jsw_bruto(w, extraMediaJson); else jsw_nulo(w);
  jsw_chave(w, "p_playback");
  if (extraPlaybackJson && extraPlaybackJson[0]) jsw_bruto(w, extraPlaybackJson); else jsw_nulo(w);
}
static char extraPartyId[96], extraMemberId[96];
static char extraDeviceId[96];
static void dispositivoAtual(void) {
  deviceIdAtual(extraDeviceId, sizeof extraDeviceId);
}
static void porParty(Jsw *w) {
  dispositivoAtual();
  jsw_cs(w, "p_party_id", extraPartyId);
  jsw_cs(w, "p_device_id", extraDeviceId);
}
static int extraHostOnly;
static void porHostOnly(Jsw *w) { porParty(w); jsw_cb(w, "p_host_only", extraHostOnly); }
static void porRemove(Jsw *w) { porParty(w); jsw_cs(w, "p_member_id", extraMemberId); }

int festa_rpc_habilitado(int *habilitado) {
  int status = 0;
  char *corpo = rpcBruta("watch_party_enabled", "{}", &status, NULL, 0);
  if (!corpo || status >= 400) { free(corpo); return FESTA_NETWORK; }
  *habilitado = strstr(corpo, "true") != NULL;
  free(corpo);
  return FESTA_OK;
}

int festa_rpc_preview(const char *codigo, FestaPreview *out) {
  Jsw w;
  int status = 0, erro = FESTA_OK;
  char cod[128] = "", *corpo;
  jsw_iniciar(&w);
  jsw_obj_ini(&w);
  jsw_cs(&w, "p_code", codigo);
  jsw_obj_fim(&w);
  if (w.erro) { jsw_livre(&w); return FESTA_NETWORK; }
  corpo = rpcBruta("watch_party_preview", jsw_texto_final(&w), &status, cod, sizeof cod);
  jsw_livre(&w);
  if (!corpo) return FESTA_NETWORK;
  if (status >= 400) { int e = festa_erro_de(cod); free(corpo); return e; }
  erro = festa_analisar_preview(corpo, out, NULL);
  free(corpo);
  return erro;
}

int festa_rpc_join(const char *codigo, FestaSnapshot *out) {
  extraCodigo = codigo;
  return comIdentidade("watch_party_join", porCodigo, out);
}
int festa_rpc_criar(const char *mediaJson, const char *playbackJson, FestaSnapshot *out) {
  extraMediaJson = mediaJson;
  extraPlaybackJson = playbackJson;
  return comIdentidade("watch_party_create", porCriar, out);
}
static int chamarSemIdentidade(const char *nome, void (*extra)(Jsw *), FestaSnapshot *out) {
  Jsw w;
  char cod[128] = "";
  int r;
  jsw_iniciar(&w);
  jsw_obj_ini(&w);
  if (extra) extra(&w);
  jsw_obj_fim(&w);
  if (w.erro) { jsw_livre(&w); return FESTA_NETWORK; }
  r = chamarSnapshot(nome, jsw_texto_final(&w), out, cod, sizeof cod);
  jsw_livre(&w);
  return r;
}
int festa_rpc_heartbeat(FestaSnapshot *out) {
  snprintf(extraPartyId, sizeof extraPartyId, "%s", sessaoAtual.partyId);
  return chamarSemIdentidade("watch_party_heartbeat", porParty, out);
}
int festa_rpc_leave(void) {
  FestaSnapshot tmp;
  int r;
  snprintf(extraPartyId, sizeof extraPartyId, "%s", sessaoAtual.partyId);
  r = chamarSemIdentidade("watch_party_leave", porParty, &tmp);
  return r;
}
int festa_rpc_end(void) {
  FestaSnapshot tmp;
  int r;
  snprintf(extraPartyId, sizeof extraPartyId, "%s", sessaoAtual.partyId);
  r = chamarSemIdentidade("watch_party_end", porParty, &tmp);
  return r;
}
int festa_rpc_host_only(int ligado, FestaSnapshot *out) {
  snprintf(extraPartyId, sizeof extraPartyId, "%s", sessaoAtual.partyId);
  extraHostOnly = ligado;
  return chamarSemIdentidade("watch_party_set_host_only", porHostOnly, out);
}
int festa_rpc_remover(const char *memberId, FestaSnapshot *out) {
  snprintf(extraPartyId, sizeof extraPartyId, "%s", sessaoAtual.partyId);
  snprintf(extraMemberId, sizeof extraMemberId, "%s", memberId ? memberId : "");
  return chamarSemIdentidade("watch_party_remove_member", porRemove, out);
}

// ------------------------------------------------------------ trabalho async
static pthread_t jobFio;
static int jobRodando, jobTipo, jobErro, jobHabilitado;
static FestaSnapshot jobSnap;
static FestaPreview jobPrev;
static char jobCodigo[64], jobMembro[96];
static int jobHostOnly;

static void aplicarSnapshot(const FestaSnapshot *s) {
  sessaoAtual = *s;
  emSessao = s->partyId[0] != 0;
}

static void *jobFioMain(void *arg) {
  (void)arg;
  jobErro = FESTA_OK;
  memset(&jobSnap, 0, sizeof jobSnap);
  memset(&jobPrev, 0, sizeof jobPrev);
  switch (jobTipo) {
    case FESTA_JOB_HABILITADO:
      jobErro = festa_rpc_habilitado(&jobHabilitado);
      break;
    case FESTA_JOB_PREVIEW:
      jobErro = festa_rpc_preview(jobCodigo, &jobPrev);
      break;
    case FESTA_JOB_JOIN:
      jobErro = festa_rpc_join(jobCodigo, &jobSnap);
      if (jobErro == FESTA_OK) aplicarSnapshot(&jobSnap);
      break;
    case FESTA_JOB_HEARTBEAT:
      jobErro = festa_rpc_heartbeat(&jobSnap);
      if (jobErro == FESTA_OK) aplicarSnapshot(&jobSnap);
      break;
    case FESTA_JOB_LEAVE:
      jobErro = festa_rpc_leave();
      if (jobErro == FESTA_OK) { emSessao = 0; memset(&sessaoAtual, 0, sizeof sessaoAtual); }
      break;
    case FESTA_JOB_END:
      jobErro = festa_rpc_end();
      if (jobErro == FESTA_OK) { emSessao = 0; memset(&sessaoAtual, 0, sizeof sessaoAtual); }
      break;
    case FESTA_JOB_HOSTONLY:
      jobErro = festa_rpc_host_only(jobHostOnly, &jobSnap);
      if (jobErro == FESTA_OK) aplicarSnapshot(&jobSnap);
      break;
    case FESTA_JOB_REMOVE:
      jobErro = festa_rpc_remover(jobMembro, &jobSnap);
      if (jobErro == FESTA_OK) aplicarSnapshot(&jobSnap);
      break;
    default: break;
  }
  jobRodando = 0;
  return NULL;
}

static int jobIniciar(int tipo) {
  if (jobRodando) return 0;
  jobTipo = tipo;
  jobErro = FESTA_OK;
  jobRodando = 1;
  if (pthread_create(&jobFio, NULL, jobFioMain, NULL) != 0) {
    jobRodando = 0;
    jobTipo = tipo;
    jobErro = FESTA_NETWORK;
    return 0;
  }
  return 1;
}

int festa_trabalho_rodando(void) { return jobRodando; }
int festa_trabalho_tipo(void) { return jobTipo; }
int festa_trabalho_resultado(FestaSnapshot *snap, FestaPreview *prev, int *habilitado) {
  int tipo;
  if (jobRodando || jobTipo == FESTA_JOB_NENHUM) return 0;
  if (snap) *snap = jobSnap;
  if (prev) *prev = jobPrev;
  if (habilitado) *habilitado = jobHabilitado;
  tipo = jobTipo;
  jobTipo = FESTA_JOB_NENHUM;
  return tipo;
}
void festa_job_preview(const char *codigo) {
  snprintf(jobCodigo, sizeof jobCodigo, "%s", codigo ? codigo : "");
  jobIniciar(FESTA_JOB_PREVIEW);
}
void festa_job_join(const char *codigo) {
  snprintf(jobCodigo, sizeof jobCodigo, "%s", codigo ? codigo : "");
  jobIniciar(FESTA_JOB_JOIN);
}
void festa_job_heartbeat(void) { jobIniciar(FESTA_JOB_HEARTBEAT); }
void festa_job_leave(void) { jobIniciar(FESTA_JOB_LEAVE); }
void festa_job_end(void) { jobIniciar(FESTA_JOB_END); }
void festa_job_hostonly(int ligado) { jobHostOnly = ligado; jobIniciar(FESTA_JOB_HOSTONLY); }
void festa_job_remover(const char *memberId) {
  snprintf(jobMembro, sizeof jobMembro, "%s", memberId ? memberId : "");
  jobIniciar(FESTA_JOB_REMOVE);
}
void festa_job_habilitado(void) { jobIniciar(FESTA_JOB_HABILITADO); }

const FestaSnapshot *festa_atual(void) { return emSessao ? &sessaoAtual : NULL; }
int festa_em_sessao(void) { return emSessao; }
int festa_eh_host(void) {
  return emSessao && sessaoAtual.memberId[0] && sessaoAtual.hostMemberId[0] &&
         !strcmp(sessaoAtual.memberId, sessaoAtual.hostMemberId);
}
int festa_pedido_media(char *id, unsigned tamId, int *season, int *episode) {
  (void)tamId; (void)id; (void)season; (void)episode;
  if (!pedidoMedia) return 0;
  pedidoMedia = 0;
  if (id) snprintf(id, tamId, "%s", sessaoAtual.mediaId);
  if (season) *season = sessaoAtual.season;
  if (episode) *episode = sessaoAtual.episode;
  return 1;
}

// ------------------------------------------------------------ tela
enum { FE_JOIN = 0, FE_JOINED, FE_OVERVIEW };
static int feAberto, feSair, feModo, feFoco, feErro, feBloqueio;
static int feDesconectado;   // heartbeat falhou em sessao: rotulo de
                             // reconexao na visao geral (partyUi.js:229)
static char feCodigo[FESTA_CODIGO_LEN + 1];
static FestaPreview fePreview;
static int fePreviewTem;
static float feJoinedT, feHbT;
static int feConfirm;   // 0 nao, 1 sair, 2 encerrar, 3 remover (alvo em feAlvo)
static char feAlvo[96];
static int feConfirmFoco;

#ifdef NV_SHOT_HOOKS
static int shotSessaoFake;   // captura sem conta: finge o login para a tela
#endif
static int feBloqueado(void) {
#ifdef NV_SHOT_HOOKS
  if (shotSessaoFake) return feBloqueio;
#endif
  if (!sessao_logada()) return FESTA_SIGNIN;
  if (feBloqueio) return feBloqueio;
  return FESTA_OK;
}
static int feErroBloqueante(void) {
  return feErro == FESTA_NOTFOUND || feErro == FESTA_REMOVED || feErro == FESTA_RATELIMITED;
}

static void feDigitar(char c) {
  size_t n = strlen(feCodigo);
  if (n >= FESTA_CODIGO_LEN) return;
  feCodigo[n] = c;
  feCodigo[n + 1] = 0;
  feErro = FESTA_OK;
  fePreviewTem = 0;
  if (festa_codigo_valido(feCodigo) && !feBloqueado() && !festa_trabalho_rodando())
    festa_job_preview(feCodigo);
}
static void feApagar(void) {
  size_t n = strlen(feCodigo);
  if (n) feCodigo[n - 1] = 0;
  feErro = FESTA_OK;
  fePreviewTem = 0;
}

static void feEnviarJoin(void) {
  if (feBloqueado() || !festa_codigo_valido(feCodigo) || feErroBloqueante()) return;
  if (festa_trabalho_rodando()) return;
  festa_job_join(feCodigo);
}

static int feEHospedeiro(void) { return festa_eh_host(); }

/* Paradas da visao geral: 0 assistir, [hostonly se host], membros (so os
   removiveis quando host), sair, [encerrar se host]. */
static int feParadasOverview(int *removiveis) {
  int i, n = 1;
  if (feEHospedeiro()) n++;
  if (removiveis) *removiveis = 0;
  if (feEHospedeiro()) {
    for (i = 0; i < sessaoAtual.nMembros; i++)
      if (strcmp(sessaoAtual.membros[i].id, sessaoAtual.memberId)) n++;
  }
  n++;   /* sair */
  if (feEHospedeiro()) n++;   /* encerrar */
  return n;
}
static int feParadaOverview(void) { return feFoco; }

static void feConfirmarAbrir(int tipo, const char *alvo) {
  feConfirm = tipo;
  feConfirmFoco = 0;   /* padrao: Cancelar */
  snprintf(feAlvo, sizeof feAlvo, "%s", alvo ? alvo : "");
}

static void feOk(void) {
  if (feConfirm) {
    if (feConfirmFoco == 1) {
      if (feConfirm == 1) festa_job_leave();
      else if (feConfirm == 2) festa_job_end();
      else if (feConfirm == 3) festa_job_remover(feAlvo);
    }
    feConfirm = 0;
    return;
  }
  if (feModo == FE_JOIN) {
    if (!festa_codigo_valido(feCodigo) && feFoco < 32) {
      /* tecla parcial sobre codigo incompleto: so digita */
    }
    if (feFoco < 32) feDigitar(ALFABETO[feFoco]);
    else if (feFoco == 32) feApagar();
    else feEnviarJoin();
    return;
  }
  if (feModo != FE_OVERVIEW) return;
  {
    int idx = 0, removiveis = 0, i;
    int ehHost = feEHospedeiro();
    if (feFoco == idx) { pedidoMedia = 1; return; }
    idx++;
    if (ehHost && feFoco == idx) { festa_job_hostonly(!sessaoAtual.hostOnly); return; }
    if (ehHost) idx++;
    if (ehHost) {
      for (i = 0; i < sessaoAtual.nMembros; i++) {
        if (!strcmp(sessaoAtual.membros[i].id, sessaoAtual.memberId)) continue;
        if (feFoco == idx) {
          feConfirmarAbrir(3, sessaoAtual.membros[i].id);
          return;
        }
        idx++;
      }
    }
    (void)removiveis;
    if (feFoco == idx) { feConfirmarAbrir(1, NULL); return; }
    idx++;
    if (ehHost && feFoco == idx) { feConfirmarAbrir(2, NULL); return; }
  }
}

int festa_abrir(void) {
  feAberto = 1;
  feSair = 0;
  feConfirm = 0;
  feDesconectado = 0;
  feErro = FESTA_OK;
  feBloqueio = FESTA_OK;
  fePreviewTem = 0;
  memset(&fePreview, 0, sizeof fePreview);
  feCodigo[0] = 0;
  feJoinedT = 0;
  feHbT = 0;
  feModo = emSessao ? FE_OVERVIEW : FE_JOIN;
  feFoco = 0;
  if (!festa_trabalho_rodando()) festa_job_habilitado();
  return feAberto;
}
int festa_quer_sair(void) { int v = feSair; feSair = 0; return v; }
int festa_foco(void) { return feFoco; }
int festa_modo(void) { return feModo; }
const char *festa_codigo_tela(void) { return feCodigo; }
int festa_erro_tela(void) { return feBloqueado() ? feBloqueado() : feErro; }
int festa_desconectado(void) { return feDesconectado; }

static void feResultado(void) {
  FestaSnapshot snap;
  FestaPreview prev;
  int hab = 0, tipo = festa_trabalho_resultado(&snap, &prev, &hab);
  if (!tipo) return;
  if (tipo == FESTA_JOB_HABILITADO) {
    if (!hab) feBloqueio = FESTA_UNAVAILABLE;
    return;
  }
  if (tipo == FESTA_JOB_PREVIEW) {
    if (jobErro == FESTA_OK && prev.mediaTitulo[0]) {
      fePreview = prev;
      fePreviewTem = 1;
      feErro = FESTA_OK;
    } else {
      fePreviewTem = 0;
      feErro = jobErro != FESTA_OK ? jobErro : prev.erro;
    }
    return;
  }
  if (jobErro != FESTA_OK) {
    feErro = jobErro;
    if (tipo == FESTA_JOB_HEARTBEAT && emSessao &&
        (jobErro == FESTA_NETWORK || jobErro == FESTA_UNAVAILABLE))
      feDesconectado = 1;
    if (feModo == FE_OVERVIEW && jobErro == FESTA_REMOVED) {
      emSessao = 0;
      memset(&sessaoAtual, 0, sizeof sessaoAtual);
      feModo = FE_JOIN;
      feFoco = 0;
    }
    return;
  }
  switch (tipo) {
    case FESTA_JOB_JOIN:
      feDesconectado = 0;
      feModo = FE_JOINED;
      feJoinedT = 0;
      break;
    case FESTA_JOB_LEAVE:
    case FESTA_JOB_END:
      feModo = FE_JOIN;
      feFoco = 0;
      feCodigo[0] = 0;
      fePreviewTem = 0;
      break;
    case FESTA_JOB_HEARTBEAT:
    case FESTA_JOB_HOSTONLY:
    case FESTA_JOB_REMOVE:
      feDesconectado = 0;
      break;   /* snapshot ja aplicado no fio do job */
    default: break;
  }
}

void festa_evento(const SDL_Event *e) {
  SDL_Keycode k;
  int ok, voltar;
  if (!feAberto || e->type != SDL_KEYDOWN) return;
  k = e->key.keysym.sym;
  ok = (k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_SPACE) && !e->key.repeat;
  voltar = k == SDLK_AC_BACK || k == SDLK_ESCAPE || k == SDLK_BACKSPACE;
  feResultado();
  if (feConfirm) {
    if (voltar) { feConfirm = 0; return; }
    if (k == SDLK_LEFT || k == SDLK_UP) feConfirmFoco = 0;
    else if (k == SDLK_RIGHT || k == SDLK_DOWN) feConfirmFoco = 1;
    else if (ok) feOk();
    return;
  }
  if (voltar) { feSair = 1; return; }
  if (feModo == FE_JOIN) {
    if (k == SDLK_LEFT) { if (feFoco > 0 && feFoco != 32) feFoco--; }
    else if (k == SDLK_RIGHT) { if (feFoco < 33 && !(feFoco == 31)) feFoco++; if (feFoco == 32 && k == SDLK_RIGHT) {} }
    else if (k == SDLK_UP) { if (feFoco >= 8 && feFoco < 32) feFoco -= 8; }
    else if (k == SDLK_DOWN) {
      if (feFoco < 24) feFoco += 8;
      else if (feFoco < 32) feFoco = 32;
      else if (feFoco == 32) feFoco = 33;
    }
    else if (ok) feOk();
    if (feFoco > 33) feFoco = 33;
    if (feFoco == 32 && k == SDLK_RIGHT) feFoco = 33;
    return;
  }
  if (feModo == FE_OVERVIEW) {
    int n = feParadasOverview(NULL);
    if (k == SDLK_UP || k == SDLK_LEFT) { if (feFoco > 0) feFoco--; }
    else if (k == SDLK_DOWN || k == SDLK_RIGHT) { if (feFoco + 1 < n) feFoco++; }
    else if (ok) feOk();
    if (feFoco >= n) feFoco = n - 1;
    return;
  }
}

void festa_atualizar(float dt, Uint32 agora) {
  (void)agora;
  if (!feAberto) return;
  feResultado();
  if (feModo == FE_JOINED) {
    feJoinedT += dt;
    if (feJoinedT >= 1.6f) {   /* JOINED_DELAY_MS oficial */
      feModo = FE_OVERVIEW;
      feFoco = 0;
      feHbT = 0;
    }
    return;
  }
  if (feModo == FE_OVERVIEW && emSessao && !festa_trabalho_rodando()) {
    feHbT += dt;
    if (feHbT >= 15.0f) {
      feHbT = 0;
      festa_job_heartbeat();
    }
  }
}

// ---- desenho ---------------------------------------------------------------
#define FE_X 96.0f
#define FE_W (NV_TELA_W - 192.0f)
#define FE_BG .051f
#define FE_CARD .133f
#define FE_FOCO .188f

static void feFundo(void) {
  gfx_cor((GfxRect){ 0, 0, NV_TELA_W, NV_TELA_H }, 0, FE_BG, FE_BG, FE_BG, 1);
}
static void feCartao(float x, float y, float w, float h, int focado) {
  float bg = focado ? FE_FOCO : FE_CARD;
  float r = 24.0f / (h > 1 ? h : 1);
  if (r > .5f) r = .5f;
  gfx_cor((GfxRect){ x, y, w, h }, r, bg, bg, bg, 1);
  if (focado) gfx_anel((GfxRect){ x, y, w, h }, r, 2, 1, 1, 1, 1);
}
static void feTexto(TxtEstilo e, const char *t, float x, float y, int r, int g, int b) {
  TxtLinha l = txt_linha(e, t, r, g, b, 255);
  txt_desenhar_alpha(l, x, y, 1);
}

static void feDesenharJoin(void) {
  float y = 56, kx, ky;
  int bloqueado = feBloqueado();
  int erroMostrado = bloqueado ? bloqueado : feErro;
  int i;
  feTexto(TXT_V2_TIT, i18n("Assistir juntos"), FE_X, y, 255, 255, 255);
  y += 76;
  feTexto(TXT_V2_24, i18n("Entre em uma sessão com o código de um amigo"), FE_X, y, 179, 179, 179);
  y += 70;
  if (fePreviewTem) {
    char linha[256];
    feTexto(TXT_V2_ROT, fePreview.mediaTitulo, FE_X, y, 255, 255, 255);
    y += 48;
    snprintf(linha, sizeof linha, "%s", i18n("Código da sessão"));
    feTexto(TXT_V2_24, linha, FE_X, y, 179, 179, 179);
    y += 40;
    if (fePreview.hostNome[0]) {
      char lh[192];
      snprintf(lh, sizeof lh, i18n("Organizada por %s"), fePreview.hostNome);
      feTexto(TXT_V2_24, lh, FE_X, y, 200, 200, 200);
      y += 40;
    }
    { char vagas[64];
      snprintf(vagas, sizeof vagas, i18n("%d de %d vagas"), fePreview.membros, fePreview.maxMembros);
      feTexto(TXT_V2_24, vagas, FE_X, y, 179, 179, 179);
      y += 56; }
  } else {
    feTexto(TXT_V2_ROT, i18n("Entrar em uma sessão"), FE_X, y, 255, 255, 255);
    y += 48;
    txt_bloco_corta(TXT_V2_24, i18n("Digite o código de 6 caracteres enviado por um amigo."),
                    179, 179, 179, FE_X, y, 760, 34, 1, 2);
    y += 96;
  }
  /* Slots do codigo. */
  for (i = 0; i < FESTA_CODIGO_LEN; i++) {
    float bx = FE_X + i * 104.0f;
    char slot[2] = { feCodigo[i] ? feCodigo[i] : '_', 0 };
    feCartao(bx, y, 88, 104, (int)strlen(feCodigo) == i && !bloqueado);
    { TxtLinha t = txt_linha(TXT_V2_TIT, slot, 255, 255, 255, 255);
      txt_desenhar_alpha(t, bx + (88 - t.w) * .5f, y + 28, 1); }
  }
  y += 124;
  if (erroMostrado == FESTA_OK && festa_trabalho_rodando() && festa_trabalho_tipo() == FESTA_JOB_PREVIEW)
    feTexto(TXT_V2_24, i18n("Carregando"), FE_X, y, 179, 179, 179);
  else if (erroMostrado != FESTA_OK)
    feTexto(TXT_V2_24, festa_erro_texto(erroMostrado), FE_X, y, 235, 120, 110);
  else
    feTexto(TXT_V2_24, i18n("O recurso Assistir juntos ainda está em testes e pode apresentar falhas."), FE_X, y, 150, 150, 150);
  y += 48;
  if (!fePreviewTem)
    feTexto(TXT_V2_24, i18n("Para criar uma sessão, use a opção no player."), FE_X, y, 150, 150, 150);
  /* Keypad: 8 colunas x 4 linhas + apagar/entrar. */
  kx = NV_TELA_W - FE_X - 8 * 104.0f + 104.0f;
  ky = 240;
  for (i = 0; i < 32; i++) {
    float bx = kx + (i % 8) * 104.0f, by = ky + (i / 8) * 104.0f;
    char slot[2] = { ALFABETO[i], 0 };
    feCartao(bx, by, 92, 92, feFoco == i && !bloqueado);
    { TxtLinha t = txt_linha(TXT_V2_ROT, slot, bloqueado ? 120 : 255, bloqueado ? 120 : 255, bloqueado ? 120 : 255, 255);
      txt_desenhar_alpha(t, bx + (92 - t.w) * .5f, by + 28, 1); }
  }
  ky += 4 * 104.0f + 16;
  {
    int podeEntrar = !bloqueado && festa_codigo_valido(feCodigo) && !feErroBloqueante() && !festa_trabalho_rodando();
    feCartao(kx, ky, 92, 92, feFoco == 32 && !bloqueado);
    feTexto(TXT_V2_ROT, "⌫", kx + 30, ky + 28, 255, 255, 255);
    feCartao(kx + 104, ky, 7 * 104.0f - 12, 92, feFoco == 33 && podeEntrar);
    { const char *rot = festa_trabalho_rodando() && festa_trabalho_tipo() == FESTA_JOB_JOIN ? i18n("Carregando") : i18n("Entrar na sessão");
      TxtLinha t = txt_linha(TXT_V2_ROT, rot, podeEntrar ? 255 : 150, podeEntrar ? 255 : 150, podeEntrar ? 255 : 150, 255);
      txt_desenhar_alpha(t, kx + 104 + (7 * 104.0f - 12 - t.w) * .5f, ky + 28, 1); }
  }
}

static void feDesenharJoined(void) {
  float y = NV_TELA_H * .38f;
  TxtLinha t = txt_linha(TXT_V2_TIT, i18n("Você entrou na sessão"), 255, 255, 255, 255);
  txt_desenhar_alpha(t, (NV_TELA_W - t.w) * .5f, y, 1);
  y += 80;
  { TxtLinha m = txt_linha(TXT_V2_ROT, sessaoAtual.mediaTitulo, 200, 200, 200, 255);
    txt_desenhar_alpha(m, (NV_TELA_W - m.w) * .5f, y, 1); }
}

static const char *feNomeMembro(int i) {
  return sessaoAtual.membros[i].nome[0] ? sessaoAtual.membros[i].nome : sessaoAtual.membros[i].id;
}

static void feDesenharOverview(void) {
  float y = 56, x = FE_X, w = 760;
  int ehHost = feEHospedeiro();
  int idx = 0, i;
  char codFmt[16], vagas[64];
  feTexto(TXT_V2_TIT, i18n("Assistir juntos"), x, y, 255, 255, 255);
  y += 76;
  feTexto(TXT_V2_24, sessaoAtual.mediaTitulo, x, y, 200, 200, 200);
  y += 64;
  festa_codigo_formatar(sessaoAtual.codigo, codFmt, sizeof codFmt);
  if (feDesconectado) {
    // Desconectado (oficial): o rotulo vira "Reconectando…" com o ponto
    // pulsante; o codigo continua embaixo.
    float pulso = ((SDL_GetTicks() / 700) % 2) ? 1.0f : 0.45f;
    gfx_cor((GfxRect){ x, y + 6, 16, 16 }, 0.5f, 1, 1, 1, pulso);
    feTexto(TXT_V2_24, i18n("Reconectando…"), x + 32, y, 245, 245, 245);
  } else {
    feTexto(TXT_V2_24, i18n("Código da sessão"), x, y, 179, 179, 179);
  }
  y += 40;
  feTexto(TXT_V2_TIT, codFmt, x, y, 255, 255, 255);
  y += 84;
  snprintf(vagas, sizeof vagas, i18n("%d de %d vagas"), sessaoAtual.nMembros, sessaoAtual.maxMembers);
  feTexto(TXT_V2_24, vagas, x, y, 179, 179, 179);

  x = NV_TELA_W - FE_X - w;
  y = 180;
  feCartao(x, y, w, 96, feFoco == idx && !feConfirm);
  feTexto(TXT_V2_ROT, i18n("Assistir com o grupo"), x + 32, y + 30, 255, 255, 255);
  idx++;
  y += 112;
  if (ehHost) {
    feCartao(x, y, w, 96, feFoco == idx && !feConfirm);
    feTexto(TXT_V2_ROT, i18n("Só eu controlo a reprodução"), x + 32, y + 16, 255, 255, 255);
    feTexto(TXT_V2_24, i18n("Os outros participantes ainda podem pausar ou voltar o vídeo para si mesmos."), x + 32, y + 56, 179, 179, 179);
    idx++;
    y += 112;
  }
  for (i = 0; i < sessaoAtual.nMembros; i++) {
    int eu = !strcmp(sessaoAtual.membros[i].id, sessaoAtual.memberId);
    int host = !strcmp(sessaoAtual.membros[i].id, sessaoAtual.hostMemberId);
    int focado = 0;
    char rot[220];
    if (ehHost && !eu) {
      focado = feFoco == idx && !feConfirm;
      idx++;
    }
    snprintf(rot, sizeof rot, "%s%s%s%s", feNomeMembro(i),
             host ? " · " : "", host ? i18n("Organizador") : "", eu ? (host ? " · " : " · ") : "");
    if (eu) strncat(rot, i18n("Você"), sizeof rot - strlen(rot) - 1);
    if (feDesconectado && !eu) strncat(rot, i18n(" · offline"), sizeof rot - strlen(rot) - 1);
    feCartao(x, y, w, 80, focado);
    feTexto(TXT_V2_ROT, rot, x + 32, y + 24, focado ? 255 : 220, focado ? 255 : 220, focado ? 255 : 220);
    y += 92;
  }
  if (!ehHost && sessaoAtual.hostOnly) {
    feTexto(TXT_V2_24, i18n("Só o organizador pode controlar a reprodução"), x, y, 255, 200, 140);
    y += 44;
  }
  feCartao(x, y, w, 96, feFoco == idx && !feConfirm);
  feTexto(TXT_V2_ROT, i18n("Sair da sessão"), x + 32, y + 30, 255, 255, 255);
  idx++;
  y += 112;
  if (ehHost) {
    feCartao(x, y, w, 96, feFoco == idx && !feConfirm);
    feTexto(TXT_V2_ROT, i18n("Encerrar para todos"), x + 32, y + 30, 255, 160, 140);
  }
  if (feConfirm) {
    float pw = 760, ph = 300, px = (NV_TELA_W - pw) * .5f, py = (NV_TELA_H - ph) * .5f;
    const char *titulo = feConfirm == 1 ? i18n("Sair da sessão")
                       : feConfirm == 2 ? i18n("Encerrar a sessão?")
                                        : i18n("Remover membro?");
    const char *msg = feConfirm == 1 ? i18n("Você sairá da sessão.")
                    : feConfirm == 2 ? i18n("Todos serão desconectados da sessão.")
                                     : i18n("Essa pessoa não poderá entrar novamente nesta sessão.");
    gfx_cor((GfxRect){ 0, 0, NV_TELA_W, NV_TELA_H }, 0, 0, 0, 0, .72f);
    gfx_cor((GfxRect){ px, py, pw, ph }, .08f, .12f, .12f, .14f, 1);
    feTexto(TXT_V2_TIT, titulo, px + 40, py + 32, 255, 255, 255);
    txt_bloco_corta(TXT_V2_24, msg, 179, 179, 179, px + 40, py + 104, pw - 80, 32, 1, 0);
    {
      float bw = 260, by = py + ph - 104;
      int j;
      const char *rot[2];
      rot[0] = i18n("Cancelar");
      rot[1] = feConfirm == 1 ? i18n("Sair da sessão") : feConfirm == 2 ? i18n("Encerrar para todos") : i18n("Remover");
      for (j = 0; j < 2; j++) {
        float bx = px + 40 + j * (bw + 24), foc = feConfirmFoco == j;
        float bg = foc ? .30f : .16f;
        gfx_cor((GfxRect){ bx, by, bw, 64 }, 24.0f / 64, bg, bg, bg, 1);
        if (foc) gfx_anel((GfxRect){ bx, by, bw, 64 }, 24.0f / 64, 2, 1, 1, 1, 1);
        { TxtLinha t = txt_linha(TXT_V2_ROT, rot[j], 255, 255, 255, 255);
          txt_desenhar_alpha(t, bx + (bw - t.w) * .5f, by + 16, 1); }
      }
    }
  }
}

#ifdef NV_SHOT_HOOKS
// Capturas (tests/login_shot.c): semeia sessao/preview/codigo/erro sem RPC.
void festa_shot_sessao(const FestaSnapshot *snap) {
  shotSessaoFake = 1;
  if (snap) aplicarSnapshot(snap);
  feDesconectado = 0;
}
void festa_shot_preview(const FestaPreview *prev) {
  if (!prev) { fePreviewTem = 0; return; }
  fePreview = *prev;
  fePreviewTem = 1;
}
void festa_shot_tela(int modo, const char *codigo, int erro, int desconectado) {
  feModo = modo;
  feBloqueio = FESTA_OK;
  feFoco = 0;
  snprintf(feCodigo, sizeof feCodigo, "%s", codigo ? codigo : "");
  feErro = erro;
  feDesconectado = desconectado;
}
#endif

void festa_desenhar(Uint32 agora) {
  (void)agora;
  if (!feAberto) return;
  feResultado();
  feFundo();
  if (feModo == FE_JOINED) feDesenharJoined();
  else if (feModo == FE_OVERVIEW && emSessao) feDesenharOverview();
  else feDesenharJoin();
}
#endif
