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
#include "discordws.h"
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
  { char pb[4096];
    out->temPlayback = 0;
    if (js_bruto(party, NULL, "playback", pb, sizeof pb))
      out->temPlayback = festa_decodificar_playback(pb, &out->playback); }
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

// ------------------------------------------------------------ presenca/playback (puros)
// Espelham decodePartyPresence/decodePartyPlayback (partyModels.js) e as
// regras de PartySync.js/PartyClock.js, para o realtime e o teste compartilharem.
int festa_status_de(const char *nome) {
  if (!nome) return FESTA_ST_DESCONHECIDO;
  if (!strcmp(nome, "browsing")) return FESTA_ST_BROWSING;
  if (!strcmp(nome, "loading")) return FESTA_ST_LOADING;
  if (!strcmp(nome, "buffering")) return FESTA_ST_BUFFERING;
  if (!strcmp(nome, "ready")) return FESTA_ST_READY;
  if (!strcmp(nome, "behind")) return FESTA_ST_BEHIND;
  return FESTA_ST_DESCONHECIDO;
}
const char *festa_status_nome(int status) {
  switch (status) {
    case FESTA_ST_LOADING: return "loading";
    case FESTA_ST_BUFFERING: return "buffering";
    case FESTA_ST_READY: return "ready";
    case FESTA_ST_BEHIND: return "behind";
    default: return "browsing";
  }
}
void festa_media_key(const char *tipo, const char *metaId, int season, int episode,
                     char *dst, unsigned tam) {
  char tt[24];
  size_t i;
  if (!dst || tam == 0) return;
  snprintf(tt, sizeof tt, "%s", tipo ? tipo : "");
  for (i = 0; tt[i]; i++) tt[i] = (char)tolower((unsigned char)tt[i]);
  if (season > 0 && episode > 0)
    snprintf(dst, tam, "%s|%s|%d|%d", tt, metaId ? metaId : "", season, episode);
  else if (season > 0)
    snprintf(dst, tam, "%s|%s|%d|", tt, metaId ? metaId : "", season);
  else
    snprintf(dst, tam, "%s|%s||", tt, metaId ? metaId : "");
}
static int boolSpan2(const char *ini, const char *chave) {
  char bruto[64], *p = bruto;
  if (!js_bruto(ini, NULL, chave, bruto, sizeof bruto)) return 0;
  while (*p == ' ' || *p == '\t') p++;
  return !strncmp(p, "true", 4) && (p[4] == 0 || p[4] == ',' || p[4] == '}' ||
                                    p[4] == ' ' || p[4] == '\n');
}
static int temChave(const char *ini, const char *chave) {
  return js_tem(ini, NULL, chave);
}
int festa_decodificar_presenca(const char *json, FestaPresenca *out) {
  char st[32];
  if (!json || !out) return 0;
  memset(out, 0, sizeof *out);
  out->status = FESTA_ST_BROWSING;
  if (!textoSpan(json, "member_id", out->memberId, sizeof out->memberId) || !out->memberId[0])
    return 0;
  if (js_texto(json, NULL, "status", st, sizeof st) && st[0]) {
    int s = festa_status_de(st);
    if (s == FESTA_ST_DESCONHECIDO) return 0;
    out->status = s;
  }
  textoSpan(json, "media_key", out->mediaKey, sizeof out->mediaKey);
  if (temChave(json, "behind_ms")) {
    out->behindMs = (long)js_num(json, NULL, "behind_ms", 0.0);
    out->temBehind = 1;
  }
  return 1;
}
int festa_decodificar_playback(const char *json, FestaPlayback *out) {
  double seq, pos, at;
  if (!json || !out) return 0;
  memset(out, 0, sizeof *out);
  out->rate = 1.0;
  if (!temChave(json, "seq") || !temChave(json, "position_ms") || !temChave(json, "at"))
    return 0;
  seq = js_num(json, NULL, "seq", 0.0);
  pos = js_num(json, NULL, "position_ms", 0.0);
  at = js_num(json, NULL, "at", 0.0);
  if (!temChave(json, "paused")) return 0;
  /* js_num nao distingue "" de 0: confere digito via bruto. */
  { char b[64];
    if (!js_bruto(json, NULL, "seq", b, sizeof b) || !(isdigit((unsigned char)b[0]) || b[0] == '-')) return 0;
    if (!js_bruto(json, NULL, "position_ms", b, sizeof b) || !(isdigit((unsigned char)b[0]) || b[0] == '-')) return 0;
    if (!js_bruto(json, NULL, "at", b, sizeof b) || !(isdigit((unsigned char)b[0]) || b[0] == '-')) return 0;
  }
  out->seq = (long long)seq;
  out->positionMs = (long long)pos;
  out->at = (long long)at;
  out->paused = boolSpan2(json, "paused");
  { char b[64];
    if (js_bruto(json, NULL, "paused", b, sizeof b) &&
        strncmp(b, "true", 4) && strncmp(b, "false", 5)) return 0;
  }
  textoSpan(json, "member_id", out->memberId, sizeof out->memberId);
  textoSpan(json, "media_key", out->mediaKey, sizeof out->mediaKey);
  { double r = js_num(json, NULL, "rate", 1.0); if (r > 0) out->rate = r; }
  out->waiting = boolSpan2(json, "waiting");
  return 1;
}

// Relogio do servidor (PartyClock): fica com a amostra de menor ida-e-volta.
static long long rtAncoraServidor = -1;
static unsigned rtAncoraMono;
static long rtMelhorRtt = -1;
void festa_relogio_reset(void) {
  rtAncoraServidor = -1;
  rtAncoraMono = 0;
  rtMelhorRtt = -1;
}
void festa_relogio_amostrar(long long serverMs, unsigned sentMonoMs) {
  long rtt = (long)((unsigned)SDL_GetTicks() - sentMonoMs);
  unsigned agora = (unsigned)SDL_GetTicks();
  if (rtt < 0) rtt = 0;
  if (rtMelhorRtt >= 0 && rtt > rtMelhorRtt) return;
  rtMelhorRtt = rtt;
  rtAncoraServidor = serverMs + rtt / 2;
  rtAncoraMono = agora;
}
long long festa_agora_servidor(unsigned monoMs) {
  if (rtAncoraServidor < 0) return (long long)monoMs;
  return rtAncoraServidor + (long long)(monoMs - rtAncoraMono);
}
long long festa_sync_esperado(const FestaPlayback *pb, long long nowServerMs, long long durMs) {
  long long pos;
  if (!pb) return 0;
  if (pb->paused) pos = pb->positionMs;
  else {
    long long el = nowServerMs - pb->at;
    if (el < 0) el = 0;
    pos = pb->positionMs + (long long)((double)el * (pb->rate > 0 ? pb->rate : 1.0));
  }
  if (pos < 0) pos = 0;
  if (durMs > 0 && pos > durMs) pos = durMs;
  return pos;
}
int festa_sync_mais_novo(const FestaPlayback *cand, const FestaPlayback *atual) {
  if (!cand) return 0;
  if (!atual) return 1;
  if (cand->seq != atual->seq) return cand->seq > atual->seq;
  return strcmp(cand->memberId, atual->memberId) > 0;
}
FestaCorrecao festa_sync_correcao(long long localMs, long long esperadoMs, int pausado, int acelerando) {
  FestaCorrecao c;
  long long drift = localMs - esperadoMs;
  long long dist = drift < 0 ? -drift : drift;
  memset(&c, 0, sizeof c);
  c.tipo = FESTA_SYNC_OK;
  c.posMs = esperadoMs;
  if (pausado) {
    if (dist > 500) c.tipo = FESTA_SYNC_BUSCAR;
    return c;
  }
  if (dist > 1500) { c.tipo = FESTA_SYNC_BUSCAR; return c; }
  if (dist > (acelerando ? 80 : 250)) {
    c.tipo = FESTA_SYNC_ACELERAR;
    c.fator = drift > 0 ? 0.95 : 1.05;
  }
  return c;
}
long festa_sync_atraso_reportado(long gapMs) {
  long r;
  if (gapMs < 0) gapMs = 0;
  r = ((gapMs + 2500) / 5000) * 5000;
  return r < 5000 ? 5000 : r;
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
static FestaPlayback extraPlayback;
static void porPublicar(Jsw *w) {
  dispositivoAtual();
  jsw_cs(w, "p_party_id", extraPartyId);
  jsw_cs(w, "p_device_id", extraDeviceId);
  jsw_chave(w, "p_playback");
  jsw_obj_ini(w);
  jsw_ci(w, "seq", (long long)extraPlayback.seq);
  if (extraPlayback.memberId[0]) jsw_cs(w, "member_id", extraPlayback.memberId);
  jsw_cb(w, "paused", extraPlayback.paused);
  jsw_ci(w, "position_ms", (long long)extraPlayback.positionMs);
  jsw_chave(w, "rate");
  jsw_num(w, extraPlayback.rate > 0 ? extraPlayback.rate : 1.0);
  jsw_ci(w, "at", (long long)extraPlayback.at);
  if (extraPlayback.mediaKey[0]) jsw_cs(w, "media_key", extraPlayback.mediaKey);
  jsw_cb(w, "waiting", extraPlayback.waiting);
  jsw_obj_fim(w);
}
int festa_rpc_publicar(const FestaPlayback *pb, FestaSnapshot *out) {
  if (!pb) return FESTA_NETWORK;
  extraPlayback = *pb;
  snprintf(extraPartyId, sizeof extraPartyId, "%s", sessaoAtual.partyId);
  return chamarSemIdentidade("watch_party_update", porPublicar, out);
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
static FestaPlayback jobPlayback;
static unsigned jobMonoInicio;   // envio do job (amostra do relogio do servidor)
static char jobCodigo[64], jobMembro[96];
static int jobHostOnly;

static int rtAceitarPlayback(const FestaPlayback *cand);
static void aplicarSnapshot(const FestaSnapshot *s) {
  sessaoAtual = *s;
  emSessao = s->partyId[0] != 0;
  if (emSessao && s->temPlayback) rtAceitarPlayback(&s->playback);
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
    case FESTA_JOB_PUBLICAR:
      jobErro = festa_rpc_publicar(&jobPlayback, &jobSnap);
      if (jobErro == FESTA_OK) aplicarSnapshot(&jobSnap);
      break;
    default: break;
  }
  jobRodando = 0;
  return NULL;
}

static int jobIniciar(int tipo) {
  if (jobRodando) return 0;
  jobMonoInicio = (unsigned)SDL_GetTicks();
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
void festa_job_publicar(const FestaPlayback *pb) {
  if (!pb || festa_trabalho_rodando()) return;
  jobPlayback = *pb;
  jobIniciar(FESTA_JOB_PUBLICAR);
}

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

// Estado da tela (declarado aqui: o realtime mexe em modo/erro).
enum { FE_JOIN = 0, FE_JOINED, FE_OVERVIEW };
static int feAberto, feSair, feModo, feFoco, feErro, feBloqueio;
static int feDesconectado;   // heartbeat/canal caiu em sessao: rotulo de
                             // reconexao na visao geral (partyUi.js:229)
static char feCodigo[FESTA_CODIGO_LEN + 1];
static FestaPreview fePreview;

// ------------------------------------------------------------ realtime (Phoenix)
// Mesmo protocolo do realtimeClient.js oficial sobre o websocket da casa
// (discordws). So com sessao (emSessao): abre, assina o canal privado da
// festa, mantem presenca + playback por broadcast e reconecta em 3 s.
// Sem token de usuario nao assina (o join e privado): fica so no RPC.
static DiscordWs *rtWs;
static int rtAssinado, rtPediuWs;
static long rtRefN;
static char rtJoinRef[16], rtHbRef[16];
static int rtHbPend;
static unsigned rtProxHbMs, rtProxReconMs;
static char rtUltimoToken[3000];
static FestaPresenca rtPresencas[FESTA_MEMBROS_MAX];
static int rtNPresencas;
static FestaPlayback rtRemoto;
static int rtTemRemoto;
static FestaPlayback rtPropria;
static int rtTemPropria;
static long long rtSeqPropria;
static int pubTem, pubPausado, pubEsperando;
static long long pubPosMs;
static char pubMediaKey[128];
static double pubRate;
// Coordenador (coordinatorTick oficial): quem espera os outros carregarem.
static char rtIgnorados[FESTA_MEMBROS_MAX][96];
static int rtNIgnorados;
static unsigned rtResumiuEmMs, rtEsperaDesdeMs, rtCoordProxMs;
static int rtNudging;
// Fonte compartilhada do host (broadcast "stream").
static int rtSharing;
static FestaStream rtShared;
static int rtSharedTem, rtSharedEnviado;
static char rtSharedUrlEnviada[4096];
static char rtSharedKeyEnviada[128];

static void rtMediaKeySessao(char *dst, unsigned tam) {
  festa_media_key(sessaoAtual.mediaTipo, sessaoAtual.mediaId, sessaoAtual.season,
                  sessaoAtual.episode, dst, tam);
}
static int rtEhControlavel(void) {
  return !sessaoAtual.hostOnly || festa_eh_host();
}
static void rtIgnorarRemover(const char *memberId);
static void rtGuardarPresenca(const FestaPresenca *p) {
  int i;
  if (!p || !p->memberId[0]) return;
  if (p->status == FESTA_ST_READY) rtIgnorarRemover(p->memberId);
  for (i = 0; i < rtNPresencas; i++)
    if (!strcmp(rtPresencas[i].memberId, p->memberId)) { rtPresencas[i] = *p; return; }
  if (rtNPresencas < FESTA_MEMBROS_MAX) rtPresencas[rtNPresencas++] = *p;
}
static void rtRemoverPresenca(const char *memberId) {
  int i;
  for (i = 0; i < rtNPresencas; i++)
    if (!strcmp(rtPresencas[i].memberId, memberId)) {
      memmove(&rtPresencas[i], &rtPresencas[i + 1],
              (size_t)(rtNPresencas - i - 1) * sizeof(FestaPresenca));
      rtNPresencas--;
      return;
    }
}
static void rtLimparPresencas(void) { rtNPresencas = 0; rtTemRemoto = 0; }
const FestaPresenca *festa_presenca_de(const char *memberId) {
  int i;
  if (!memberId) return NULL;
  for (i = 0; i < rtNPresencas; i++)
    if (!strcmp(rtPresencas[i].memberId, memberId)) return &rtPresencas[i];
  return NULL;
}
int festa_conectado(void) { return rtAssinado; }
const FestaPlayback *festa_playback_remoto(void) { return rtTemRemoto ? &rtRemoto : NULL; }

static void rtIgnorarAdicionar(const char *memberId) {
  int i;
  if (!memberId || !memberId[0]) return;
  for (i = 0; i < rtNIgnorados; i++)
    if (!strcmp(rtIgnorados[i], memberId)) return;
  if (rtNIgnorados < FESTA_MEMBROS_MAX)
    snprintf(rtIgnorados[rtNIgnorados++], 96, "%s", memberId);
}
static void rtIgnorarRemover(const char *memberId) {
  int i;
  for (i = 0; i < rtNIgnorados; i++)
    if (!strcmp(rtIgnorados[i], memberId)) {
      memmove(&rtIgnorados[i], &rtIgnorados[i + 1],
              (size_t)(rtNIgnorados - i - 1) * sizeof rtIgnorados[0]);
      rtNIgnorados--;
      return;
    }
}
static int rtIgnorado(const char *memberId) {
  int i;
  for (i = 0; i < rtNIgnorados; i++)
    if (!strcmp(rtIgnorados[i], memberId)) return 1;
  return 0;
}
/* Membros carregando/bufferando a media da festa (waitingMemberIds). */
static int rtEsperando(char ids[][96], int maxIds, int comIgnorados) {
  char chave[128];
  int i, n = 0;
  rtMediaKeySessao(chave, sizeof chave);
  for (i = 0; i < rtNPresencas; i++) {
    const FestaPresenca *p = &rtPresencas[i];
    if (strcmp(p->mediaKey, chave)) continue;
    if (p->status != FESTA_ST_LOADING && p->status != FESTA_ST_BUFFERING) continue;
    if (comIgnorados && rtIgnorado(p->memberId)) continue;
    if (ids && n < maxIds) snprintf(ids[n], 96, "%s", p->memberId);
    n++;
  }
  return n;
}
/* Aceita o playback remoto pelas mesmas portas do oficial (media da festa,
   host-only, seq mais novo). 1 se guardou. */
static int rtAceitarPlayback(const FestaPlayback *cand) {
  char chave[128];
  if (!cand || !emSessao) return 0;
  rtMediaKeySessao(chave, sizeof chave);
  if (cand->mediaKey[0] && strcmp(cand->mediaKey, chave)) return 0;
  if (sessaoAtual.hostOnly && strcmp(cand->memberId, sessaoAtual.hostMemberId)) return 0;
  if (!festa_sync_mais_novo(cand, rtTemRemoto ? &rtRemoto : NULL)) return 0;
  if (rtTemRemoto && rtRemoto.paused && !cand->paused) {
    char ids[FESTA_MEMBROS_MAX][96];
    int i, n;
    rtResumiuEmMs = (unsigned)SDL_GetTicks();
    if (rtRemoto.waiting) {
      n = rtEsperando(ids, FESTA_MEMBROS_MAX, 0);
      for (i = 0; i < n && i < FESTA_MEMBROS_MAX; i++) rtIgnorarAdicionar(ids[i]);
    }
  }
  rtRemoto = *cand;
  rtTemRemoto = 1;
  return 1;
}
static void rtProximaRef(char *dst, unsigned tam) {
  snprintf(dst, tam, "%ld", ++rtRefN);
}
static int rtEnviar(const char *json) {
  if (!rtWs || dws_estado(rtWs) != DWS_ABERTO) return 0;
  return dws_enviar(rtWs, json) == 0;
}
static void rtPush(const char *topico, const char *evento, const char *payloadJson,
                   const char *ref, const char *joinRef);
static void rtBroadcastStream(const char *url, const char *mediaKey);
static void rtPushPayload(const char *topico, const char *evento, Jsw *payload,
                          const char *ref, const char *joinRef) {
  Jsw w;
  jsw_iniciar(&w);
  jsw_obj_ini(&w);
  jsw_cs(&w, "topic", topico);
  jsw_cs(&w, "event", evento);
  jsw_chave(&w, "payload");
  jsw_bruto(&w, jsw_texto_final(payload));
  if (ref) jsw_cs(&w, "ref", ref);
  if (joinRef) jsw_cs(&w, "join_ref", joinRef);
  jsw_obj_fim(&w);
  if (!w.erro) rtEnviar(jsw_texto_final(&w));
  jsw_livre(&w);
}
static void rtPush(const char *topico, const char *evento, const char *payloadJson,
                   const char *ref, const char *joinRef) {
  Jsw p;
  jsw_iniciar(&p);
  if (payloadJson) jsw_bruto(&p, payloadJson); else { jsw_obj_ini(&p); jsw_obj_fim(&p); }
  rtPushPayload(topico, evento, &p, ref, joinRef);
  jsw_livre(&p);
}
static void rtTopico(char *dst, unsigned tam) {
  snprintf(dst, tam, "realtime:watch-party:%s", sessaoAtual.partyId);
}
static void rtPresencaPropria(FestaPresenca *p, int status, const char *mediaKey, long behindMs, int temBehind) {
  memset(p, 0, sizeof *p);
  snprintf(p->memberId, sizeof p->memberId, "%s", sessaoAtual.memberId);
  p->status = status;
  snprintf(p->mediaKey, sizeof p->mediaKey, "%s", mediaKey ? mediaKey : "");
  p->behindMs = behindMs;
  p->temBehind = temBehind;
}
static void rtEnviarPresenca(const FestaPresenca *p) {
  char topico[192], ref[16];
  Jsw payload, inner;
  if (!rtAssinado) return;
  rtTopico(topico, sizeof topico);
  jsw_iniciar(&inner);
  jsw_obj_ini(&inner);
  jsw_cs(&inner, "member_id", p->memberId);
  jsw_cs(&inner, "status", festa_status_nome(p->status));
  if (p->mediaKey[0]) jsw_cs(&inner, "media_key", p->mediaKey);
  if (p->temBehind) jsw_ci(&inner, "behind_ms", p->behindMs);
  jsw_obj_fim(&inner);
  jsw_iniciar(&payload);
  jsw_obj_ini(&payload);
  jsw_cs(&payload, "type", "presence");
  jsw_cs(&payload, "event", "track");
  jsw_chave(&payload, "payload");
  jsw_bruto(&payload, jsw_texto_final(&inner));
  jsw_obj_fim(&payload);
  rtProximaRef(ref, sizeof ref);
  rtPushPayload(topico, "presence", &payload, ref, rtJoinRef);
  jsw_livre(&inner);
  jsw_livre(&payload);
}
static void rtEnviarBroadcast(const char *nome, Jsw *corpo) {
  char topico[192], ref[16];
  Jsw payload;
  if (!rtAssinado) return;
  rtTopico(topico, sizeof topico);
  jsw_iniciar(&payload);
  jsw_obj_ini(&payload);
  jsw_cs(&payload, "type", "broadcast");
  jsw_cs(&payload, "event", nome);
  jsw_chave(&payload, "payload");
  jsw_bruto(&payload, jsw_texto_final(corpo));
  jsw_obj_fim(&payload);
  rtProximaRef(ref, sizeof ref);
  rtPushPayload(topico, "broadcast", &payload, ref, rtJoinRef);
  jsw_livre(&payload);
}
static void rtEnviarPlayback(const FestaPlayback *pb) {
  Jsw corpo;
  if (!rtAssinado || !pb) return;
  jsw_iniciar(&corpo);
  jsw_obj_ini(&corpo);
  jsw_ci(&corpo, "seq", (long long)pb->seq);
  if (pb->memberId[0]) jsw_cs(&corpo, "member_id", pb->memberId);
  jsw_cb(&corpo, "paused", pb->paused);
  jsw_ci(&corpo, "position_ms", (long long)pb->positionMs);
  jsw_chave(&corpo, "rate");
  jsw_num(&corpo, pb->rate > 0 ? pb->rate : 1.0);
  jsw_ci(&corpo, "at", (long long)pb->at);
  if (pb->mediaKey[0]) jsw_cs(&corpo, "media_key", pb->mediaKey);
  jsw_cb(&corpo, "waiting", pb->waiting);
  jsw_obj_fim(&corpo);
  rtEnviarBroadcast("state", &corpo);
  jsw_livre(&corpo);
}
static void rtAssinar(unsigned agoraMs) {
  char topico[192], tok[3000];
  Jsw cfg, payload;
  (void)agoraMs;
  if (!rtWs || dws_estado(rtWs) != DWS_ABERTO || rtAssinado || !emSessao) return;
  rtTopico(topico, sizeof topico);
  tok[0] = 0;
  sessao_token_copiar(tok, sizeof tok);
  snprintf(rtUltimoToken, sizeof rtUltimoToken, "%s", tok);
  jsw_iniciar(&cfg);
  jsw_obj_ini(&cfg);
  jsw_chave(&cfg, "broadcast");
  jsw_obj_ini(&cfg);
  jsw_cb(&cfg, "ack", 0);
  jsw_cb(&cfg, "self", 0);
  jsw_obj_fim(&cfg);
  jsw_chave(&cfg, "presence");
  jsw_obj_ini(&cfg);
  jsw_cs(&cfg, "key", sessaoAtual.memberId);
  jsw_cb(&cfg, "enabled", 1);
  jsw_obj_fim(&cfg);
  jsw_chave(&cfg, "postgres_changes");
  jsw_arr_ini(&cfg);
  jsw_arr_fim(&cfg);
  jsw_cb(&cfg, "private", 1);
  jsw_obj_fim(&cfg);
  jsw_iniciar(&payload);
  jsw_obj_ini(&payload);
  jsw_chave(&payload, "config");
  jsw_bruto(&payload, jsw_texto_final(&cfg));
  if (tok[0]) jsw_cs(&payload, "access_token", tok);
  jsw_obj_fim(&payload);
  rtProximaRef(rtJoinRef, sizeof rtJoinRef);
  rtPushPayload(topico, "phx_join", &payload, rtJoinRef, rtJoinRef);
  jsw_livre(&cfg);
  jsw_livre(&payload);
}
static void rtAoAssinar(void) {
  FestaPresenca p;
  Jsw req;
  rtAssinado = 1;
  feDesconectado = 0;
  rtPresencaPropria(&p, FESTA_ST_BROWSING, "", 0, 0);
  if (rtTemPropria) {
    p.status = FESTA_ST_READY;
    snprintf(p.mediaKey, sizeof p.mediaKey, "%s", rtPropria.mediaKey);
  }
  rtGuardarPresenca(&p);
  rtEnviarPresenca(&p);
  if (rtTemPropria) rtEnviarPlayback(&rtPropria);
  if (rtSharing && rtSharedEnviado) rtBroadcastStream(rtSharedUrlEnviada, rtSharedKeyEnviada);
  jsw_iniciar(&req);
  jsw_obj_ini(&req);
  jsw_cs(&req, "member_id", sessaoAtual.memberId);
  jsw_obj_fim(&req);
  rtEnviarBroadcast("state_request", &req);
  jsw_livre(&req);
}
static void rtFechar(void) {
  if (rtWs) { dws_fechar(rtWs); rtWs = NULL; }
  rtAssinado = 0;
  rtPediuWs = 0;
  rtHbPend = 0;
  rtJoinRef[0] = 0;
  rtHbRef[0] = 0;
}
static void rtParar(void) {
  if (rtWs && rtAssinado) {
    char topico[192];
    rtTopico(topico, sizeof topico);
    rtPush(topico, "phx_leave", "{}", NULL, rtJoinRef);
  }
  rtFechar();
  rtLimparPresencas();
  rtTemPropria = 0;
  memset(&rtPropria, 0, sizeof rtPropria);
  rtSeqPropria = 0;
  pubTem = 0;
  rtSharing = 0;
  rtSharedTem = 0;
  memset(&rtShared, 0, sizeof rtShared);
  rtSharedEnviado = 0;
  rtSharedUrlEnviada[0] = 0;
  rtSharedKeyEnviada[0] = 0;
  rtNIgnorados = 0;
  rtResumiuEmMs = 0;
  rtEsperaDesdeMs = 0;
  rtNudging = 0;
  festa_relogio_reset();
}
static int rtAbrirWs(void) {
  char base[400], url[1200], chave[1200];
  const char *b = nuvem_url();
  size_t n;
  if (!b || !b[0]) return 0;
  snprintf(base, sizeof base, "%s", b);
  n = strlen(base);
  while (n > 0 && base[n - 1] == '/') base[--n] = 0;
  if (strncmp(base, "https://", 8)) return 0;   // dws so fala wss
  snprintf(chave, sizeof chave, "%s", nuvem_anon());
  snprintf(url, sizeof url, "wss://%s/realtime/v1/websocket?apikey=%s&vsn=1.0.0&nuvio_realtime=1",
           base + 8, chave);
  rtWs = dws_abrir(url);
  return rtWs != NULL;
}
/* Varre as entradas de um mapa JSON (chave -> valor), chamando o visitante
   com o span cru do valor. Retorna quantas entradas visitou. */
typedef void (*RtVisitaFn)(const char *chave, const char *valorSpan, void *ctx);
static int rtMapaEntradas(const char *mapaJson, RtVisitaFn visita, void *ctx) {
  const char *p;
  int n = 0;
  if (!mapaJson) return 0;
  p = mapaJson;
  while (*p && *p != '{') p++;
  if (*p != '{') return 0;
  p++;
  for (;;) {
    char chave[128];
    const char *fim;
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r' || *p == ',') p++;
    if (*p == '}') break;
    if (*p != '"') break;
    if (!js_cadeia(p, chave, sizeof chave)) break;
    p = strchr(p + 1, '"');
    if (!p) break;
    p++;
    while (*p == ' ' || *p == ':') p++;
    if (*p == '{' || *p == '[') {
      fim = js_fim(p);
      if (!fim) break;
    } else {
      fim = p;
      while (*fim && *fim != ',' && *fim != '}') fim++;
    }
    visita(chave, p, ctx);
    n++;
    p = fim;
  }
  return n;
}
static void rtPresencaDoMeta(const char *chaveMapa, const char *valorSpan, void *ctx) {
  char meta[4096];
  FestaPresenca *destino = (FestaPresenca *)ctx;
  const char *metas = js_array(valorSpan, NULL, "metas");
  memset(destino, 0, sizeof *destino);
  if (!metas) return;
  { const char *fim = js_fim(metas);
    size_t n = fim ? (size_t)(fim - metas) : strlen(metas);
    if (n >= sizeof meta) n = sizeof meta - 1;
    memcpy(meta, metas, n);
    meta[n] = 0; }
  if (!festa_decodificar_presenca(meta, destino)) {
    /* Meta sem member_id valido: a chave do mapa e o membro (o oficial
       completa assim em onPresence) e o resto vem da meta na mao. */
    char st[32];
    memset(destino, 0, sizeof *destino);
    destino->status = FESTA_ST_BROWSING;
    snprintf(destino->memberId, sizeof destino->memberId, "%s", chaveMapa);
    if (js_texto(meta, NULL, "status", st, sizeof st) && st[0]) {
      int s = festa_status_de(st);
      if (s != FESTA_ST_DESCONHECIDO) destino->status = s;
    }
    textoSpan(meta, "media_key", destino->mediaKey, sizeof destino->mediaKey);
    if (js_tem(meta, NULL, "behind_ms")) {
      destino->behindMs = (long)js_num(meta, NULL, "behind_ms", 0.0);
      destino->temBehind = 1;
    }
  }
}
typedef struct { FestaPresenca itens[FESTA_MEMBROS_MAX]; int n; int substituir; } RtColeta;
static void rtColetarEntrada(const char *chaveMapa, const char *valorSpan, void *ctx) {
  RtColeta *c = (RtColeta *)ctx;
  FestaPresenca p;
  if (c->n >= FESTA_MEMBROS_MAX) return;
  rtPresencaDoMeta(chaveMapa, valorSpan, &p);
  if (!p.memberId[0]) snprintf(p.memberId, sizeof p.memberId, "%s", chaveMapa);
  if (!p.memberId[0]) return;
  c->itens[c->n++] = p;
}
static void rtAplicarMapaPresenca(const char *mapaJson, int substituirTudo) {
  RtColeta c;
  int i;
  memset(&c, 0, sizeof c);
  rtMapaEntradas(mapaJson, rtColetarEntrada, &c);
  if (substituirTudo) rtLimparPresencas();
  for (i = 0; i < c.n; i++) rtGuardarPresenca(&c.itens[i]);
}
static void rtQuadro(const char *texto);
static void rtTratarBroadcast(const char *nome, const char *corpoSpan) {
  if (!strcmp(nome, "state")) {
    FestaPlayback pb;
    if (festa_decodificar_playback(corpoSpan, &pb)) rtAceitarPlayback(&pb);
  } else if (!strcmp(nome, "status")) {
    FestaPresenca p;
    if (festa_decodificar_presenca(corpoSpan, &p) &&
        strcmp(p.memberId, sessaoAtual.memberId)) rtGuardarPresenca(&p);
  } else if (!strcmp(nome, "control")) {
    char b[32];
    if (js_bruto(corpoSpan, NULL, "host_only", b, sizeof b) &&
        (!strncmp(b, "true", 4) || !strncmp(b, "false", 5)))
      sessaoAtual.hostOnly = !strncmp(b, "true", 4);
  } else if (!strcmp(nome, "media")) {
    char media[4096];
    if (js_bruto(corpoSpan, NULL, "media", media, sizeof media)) {
      char titulo[192], mid[96], tipo[16], chaveAntes[128], chaveDepois[128];
      double season = js_num(media, NULL, "season", 0.0), ep = js_num(media, NULL, "episode", 0.0);
      textoSpan(media, "title", titulo, sizeof titulo);
      textoSpan(media, "meta_id", mid, sizeof mid);
      textoSpan(media, "meta_type", tipo, sizeof tipo);
      if (titulo[0] || mid[0]) {
        rtMediaKeySessao(chaveAntes, sizeof chaveAntes);
        snprintf(sessaoAtual.mediaTitulo, sizeof sessaoAtual.mediaTitulo, "%s", titulo);
        snprintf(sessaoAtual.mediaId, sizeof sessaoAtual.mediaId, "%s", mid);
        snprintf(sessaoAtual.mediaTipo, sizeof sessaoAtual.mediaTipo, "%s", tipo);
        sessaoAtual.season = (int)season;
        sessaoAtual.episode = (int)ep;
        festa_media_key(tipo, mid, (int)season, (int)ep, chaveDepois, sizeof chaveDepois);
        if (strcmp(chaveAntes, chaveDepois)) {
          /* Media nova (applyMedia oficial): zera esperas e fonte antiga. */
          rtNIgnorados = 0;
          rtEsperaDesdeMs = 0;
          if (rtSharedTem && strcmp(rtShared.mediaKey, chaveDepois)) {
            rtSharedTem = 0;
            memset(&rtShared, 0, sizeof rtShared);
          }
        }
        pedidoMedia = 1;
      }
    }
    { char pb[4096];
      if (js_bruto(corpoSpan, NULL, "playback", pb, sizeof pb)) {
        FestaPlayback dec;
        if (festa_decodificar_playback(pb, &dec)) rtAceitarPlayback(&dec);
      } }
  } else if (!strcmp(nome, "member_joined")) {
    if (!festa_trabalho_rodando()) festa_job_heartbeat();
  } else if (!strcmp(nome, "member_left")) {
    char alvo[96], motivo[32], host[96];
    textoSpan(corpoSpan, "member_id", alvo, sizeof alvo);
    textoSpan(corpoSpan, "reason", motivo, sizeof motivo);
    textoSpan(corpoSpan, "host_member_id", host, sizeof host);
    if (!strcmp(alvo, sessaoAtual.memberId)) {
      emSessao = 0;
      memset(&sessaoAtual, 0, sizeof sessaoAtual);
      rtParar();
      feModo = FE_JOIN;
      feFoco = 0;
      feErro = !strcmp(motivo, "removed") ? FESTA_REMOVED : FESTA_ENDED;
      return;
    }
    rtRemoverPresenca(alvo);
    { int i, w = 0;
      for (i = 0; i < sessaoAtual.nMembros; i++)
        if (strcmp(sessaoAtual.membros[i].id, alvo)) sessaoAtual.membros[w++] = sessaoAtual.membros[i];
      sessaoAtual.nMembros = w; }
    if (host[0]) snprintf(sessaoAtual.hostMemberId, sizeof sessaoAtual.hostMemberId, "%s", host);
  } else if (!strcmp(nome, "ended")) {
    char motivo[32];
    textoSpan(corpoSpan, "reason", motivo, sizeof motivo);
    if (!strcmp(motivo, "disabled")) feBloqueio = FESTA_UNAVAILABLE;
    emSessao = 0;
    memset(&sessaoAtual, 0, sizeof sessaoAtual);
    rtParar();
    feModo = FE_JOIN;
    feFoco = 0;
  } else if (!strcmp(nome, "stream")) {
    char sender[96], span[8192];
    if (festa_eh_host()) return;
    textoSpan(corpoSpan, "member_id", sender, sizeof sender);
    if (strcmp(sender, sessaoAtual.hostMemberId)) return;
    if (!js_bruto(corpoSpan, NULL, "stream", span, sizeof span) || !strcmp(span, "null")) {
      rtSharedTem = 0;
      memset(&rtShared, 0, sizeof rtShared);
      return;
    }
    { char url[4096], chave[128];
      textoSpan(span, "url", url, sizeof url);
      textoSpan(span, "media_key", chave, sizeof chave);
      if (!chave[0] || !festa_url_partilhavel(url)) {
        rtSharedTem = 0;
        memset(&rtShared, 0, sizeof rtShared);
        return;
      }
      memset(&rtShared, 0, sizeof rtShared);
      snprintf(rtShared.url, sizeof rtShared.url, "%s", url);
      snprintf(rtShared.mediaKey, sizeof rtShared.mediaKey, "%s", chave);
      { int i;
        for (i = 0; i < sessaoAtual.nMembros; i++)
          if (!strcmp(sessaoAtual.membros[i].id, sessaoAtual.hostMemberId)) {
            snprintf(rtShared.hostNome, sizeof rtShared.hostNome, "%s", sessaoAtual.membros[i].nome);
            break;
          } }
      rtSharedTem = 1;
    }
  } else if (!strcmp(nome, "state_request")) {
    char alvo[96];
    textoSpan(corpoSpan, "member_id", alvo, sizeof alvo);
    if (alvo[0] && !strcmp(alvo, sessaoAtual.memberId)) return;
    { FestaPresenca p;
      rtPresencaPropria(&p, rtTemPropria ? FESTA_ST_READY : FESTA_ST_BROWSING,
                        rtTemPropria ? rtPropria.mediaKey : "", 0, 0);
      rtEnviarPresenca(&p); }
    if (rtTemPropria) rtEnviarPlayback(&rtPropria);
  }
}
static void rtQuadro(const char *texto) {
  char topico[192], evento[64], ref[16], payload[8192];
  if (!texto) return;
  topico[0] = 0; evento[0] = 0; ref[0] = 0; payload[0] = 0;
  js_texto(texto, NULL, "topic", topico, sizeof topico);
  js_texto(texto, NULL, "event", evento, sizeof evento);
  js_texto(texto, NULL, "ref", ref, sizeof ref);
  if (!js_bruto(texto, NULL, "payload", payload, sizeof payload)) payload[0] = 0;
  if (!strcmp(topico, "phoenix")) {
    if (ref[0] && !strcmp(ref, rtHbRef)) rtHbPend = 0;
    return;
  }
  if (!strcmp(evento, "phx_reply")) {
    char status[16];
    if (!ref[0] || strcmp(ref, rtJoinRef)) return;
    js_texto(payload, NULL, "status", status, sizeof status);
    if (!strcmp(status, "ok")) rtAoAssinar();
    return;
  }
  if (!strcmp(evento, "system")) {
    char status[16];
    js_texto(payload, NULL, "status", status, sizeof status);
    if (!strcmp(status, "ok") && !rtAssinado) rtAoAssinar();
    return;
  }
  if (!strcmp(evento, "phx_close") || !strcmp(evento, "phx_error")) {
    rtAssinado = 0;
    return;
  }
  if (!strcmp(evento, "broadcast")) {
    char nome[64], corpo[8192];
    js_texto(payload, NULL, "event", nome, sizeof nome);
    if (js_bruto(payload, NULL, "payload", corpo, sizeof corpo))
      rtTratarBroadcast(nome, corpo);
    return;
  }
  if (!strcmp(evento, "presence_state")) {
    rtAplicarMapaPresenca(payload, 1);
    return;
  }
  if (!strcmp(evento, "presence_diff")) {
    char joins[8192], leaves[8192];
    if (js_bruto(payload, NULL, "joins", joins, sizeof joins))
      rtAplicarMapaPresenca(joins, 0);
    if (js_bruto(payload, NULL, "leaves", leaves, sizeof leaves)) {
      RtColeta c;
      int i;
      memset(&c, 0, sizeof c);
      rtMapaEntradas(leaves, rtColetarEntrada, &c);
      for (i = 0; i < c.n; i++) rtRemoverPresenca(c.itens[i].memberId);
    }
    return;
  }
}
static void rtPasso(unsigned agoraMs) {
  char *texto;
  if (!emSessao) {
    if (rtWs || rtTemPropria) rtParar();
    else if (rtPediuWs || rtAssinado) rtFechar();
    /* Fora de sessao o socket nunca reabre — e o rejoin agendado de uma festa
       anterior nao pode atrasar a proxima (o oficial cancela o timer no
       disconnect; T032). */
    return;
  }
  if (!rtWs) {
    if (rtPediuWs && agoraMs < rtProxReconMs) return;
    if (!rtAbrirWs()) { rtPediuWs = 1; rtProxReconMs = agoraMs + 3000; return; }
    rtPediuWs = 1;
  }
  if (dws_estado(rtWs) == DWS_CAIU) {
    int estava = rtAssinado;
    rtFechar();
    rtPediuWs = 1;
    rtProxReconMs = agoraMs + 3000;
    if (estava) feDesconectado = 1;
    /* hostname de backend http: nao volta a insistir toda hora. */
    { const char *b = nuvem_url();
      if (!b || strncmp(b, "https://", 8)) rtProxReconMs = agoraMs + 60000; }
    return;
  }
  if (dws_estado(rtWs) != DWS_ABERTO) return;
  if (!rtAssinado) rtAssinar(agoraMs);
  while ((texto = dws_receber(rtWs)) != NULL) {
    rtQuadro(texto);
    free(texto);
    if (!emSessao) return;
  }
  if (rtAssinado && agoraMs >= rtProxHbMs) {
    char tok[3000];
    if (rtHbPend) {
      /* heartbeat sem resposta: derruba e reconecta (oficial). */
      rtFechar();
      rtPediuWs = 1;
      rtProxReconMs = agoraMs;
      feDesconectado = 1;
      return;
    }
    rtProximaRef(rtHbRef, sizeof rtHbRef);
    rtPush("phoenix", "heartbeat", "{}", rtHbRef, NULL);
    rtHbPend = 1;
    rtProxHbMs = agoraMs + 15000;
    tok[0] = 0;
    if (sessao_token_copiar(tok, sizeof tok) && tok[0] &&
        strcmp(tok, rtUltimoToken)) {
      Jsw p;
      snprintf(rtUltimoToken, sizeof rtUltimoToken, "%s", tok);
      jsw_iniciar(&p);
      jsw_obj_ini(&p);
      jsw_cs(&p, "access_token", tok);
      jsw_obj_fim(&p);
      { char topico[192];
        rtTopico(topico, sizeof topico);
        rtPushPayload(topico, "access_token", &p, NULL, rtJoinRef); }
      jsw_livre(&p);
    }
  }
}
void festa_publicar_playback(int pausado, long long posMs, double rate, int esperando,
                             const char *mediaKey, unsigned agoraMs) {
  FestaPlayback pb;
  if (!emSessao || !rtEhControlavel()) return;
  memset(&pb, 0, sizeof pb);
  pb.seq = ++rtSeqPropria;
  snprintf(pb.memberId, sizeof pb.memberId, "%s", sessaoAtual.memberId);
  pb.paused = pausado;
  pb.positionMs = posMs < 0 ? 0 : posMs;
  pb.rate = (rate >= 0.25 && rate <= 4.0) ? rate : 1.0;
  pb.at = festa_agora_servidor(agoraMs);
  snprintf(pb.mediaKey, sizeof pb.mediaKey, "%s", mediaKey ? mediaKey : "");
  pb.waiting = esperando;
  if (rtTemPropria && rtPropria.paused && !pb.paused) {
    char ids[FESTA_MEMBROS_MAX][96];
    int i, n;
    rtResumiuEmMs = agoraMs;
    if (rtPropria.waiting) {
      n = rtEsperando(ids, FESTA_MEMBROS_MAX, 0);
      for (i = 0; i < n && i < FESTA_MEMBROS_MAX; i++) rtIgnorarAdicionar(ids[i]);
    }
  }
  rtPropria = pb;
  rtTemPropria = 1;
  pubTem = 1;
  pubPausado = pausado;
  pubEsperando = esperando;
  pubPosMs = pb.positionMs;
  pubRate = pb.rate;
  snprintf(pubMediaKey, sizeof pubMediaKey, "%s", pb.mediaKey);
  rtEnviarPlayback(&pb);
  festa_job_publicar(&pb);
}
/* Coordenador do grupo (coordinatorTick oficial, a cada 500 ms): se sou
   eu e ha gente carregando a media da festa, o grupo pausa esperando;
   quem nao chega em 15 s e ignorado e o grupo segue. */
static const char *rtCoordenador(void) {
  const char *host = sessaoAtual.hostMemberId;
  int i;
  if (host[0] && (!strcmp(host, sessaoAtual.memberId) || festa_presenca_de(host)))
    return host;
  if (sessaoAtual.hostOnly && host[0]) return host;
  for (i = 0; i < sessaoAtual.nMembros; i++)
    if (festa_presenca_de(sessaoAtual.membros[i].id)) return sessaoAtual.membros[i].id;
  return sessaoAtual.memberId;
}
static int rtTickCoordenador(unsigned agoraMs, FestaPlayback *latestOut) {
  const FestaPlayback *latest;
  char chave[128];
  char ids[FESTA_MEMBROS_MAX][96];
  int n, i;
  if (!rtAssinado || !emSessao) return 0;
  if (strcmp(rtCoordenador(), sessaoAtual.memberId)) { rtEsperaDesdeMs = 0; return 0; }
  if (rtTemPropria && (!rtTemRemoto || festa_sync_mais_novo(&rtPropria, &rtRemoto)))
    latest = &rtPropria;
  else if (rtTemRemoto) latest = &rtRemoto;
  else return 0;
  *latestOut = *latest;
  rtMediaKeySessao(chave, sizeof chave);
  if (latest->mediaKey[0] && strcmp(latest->mediaKey, chave)) return 0;
  n = rtEsperando(ids, FESTA_MEMBROS_MAX, 1);
  if (!latest->paused) {
    int graceOver = !rtResumiuEmMs || (agoraMs - rtResumiuEmMs) > 3000u;
    if (n > 0 && graceOver) {
      long long pos = festa_sync_esperado(latest, festa_agora_servidor(agoraMs), 0);
      festa_publicar_playback(1, pos, latest->rate, 1, chave, agoraMs);
      rtEsperaDesdeMs = agoraMs;
      return 1;
    }
  } else if (latest->waiting) {
    if (!rtEsperaDesdeMs) rtEsperaDesdeMs = agoraMs;
    if (n == 0 || (agoraMs - rtEsperaDesdeMs) > 15000u) {
      for (i = 0; i < n && i < FESTA_MEMBROS_MAX; i++) rtIgnorarAdicionar(ids[i]);
      festa_publicar_playback(0, latest->positionMs, latest->rate, 0, chave, agoraMs);
      return 1;
    }
  }
  return 0;
}
int festa_url_partilhavel(const char *url) {
  const char *p, *fim;
  size_t n;
  if (!url) return 0;
  if (!strncmp(url, "http://", 7)) p = url + 7;
  else if (!strncmp(url, "https://", 8)) p = url + 8;
  else return 0;
  fim = p;
  while (*fim && *fim != '/' && *fim != ':' && *fim != '?' && *fim != '#') fim++;
  n = (size_t)(fim - p);
  if (n == 0) return 0;
  if ((n == 9 && !strncmp(p, "localhost", 9)) ||
      (n == 9 && !strncmp(p, "[::1]", 5)) ||
      (n >= 4 && !strncmp(p, "127.", 4)) ||
      (n >= 7 && !strncmp(p, "0.0.0.0", 7))) return 0;
  return 1;
}
static void rtBroadcastStream(const char *url, const char *mediaKey) {
  Jsw corpo, fluxo;
  if (!rtAssinado) return;
  jsw_iniciar(&fluxo);
  jsw_obj_ini(&fluxo);
  if (mediaKey) jsw_cs(&fluxo, "media_key", mediaKey);
  if (url) jsw_cs(&fluxo, "url", url);
  jsw_obj_fim(&fluxo);
  jsw_iniciar(&corpo);
  jsw_obj_ini(&corpo);
  jsw_cs(&corpo, "member_id", sessaoAtual.memberId);
  jsw_chave(&corpo, "stream");
  if (url) jsw_bruto(&corpo, jsw_texto_final(&fluxo)); else jsw_nulo(&corpo);
  jsw_obj_fim(&corpo);
  rtEnviarBroadcast("stream", &corpo);
  jsw_livre(&fluxo);
  jsw_livre(&corpo);
}
void festa_partilhar_stream(const char *url, const char *mediaKey) {
  if (!rtSharing || !emSessao || !festa_eh_host()) return;
  if (!festa_url_partilhavel(url)) return;
  if (rtSharedEnviado && !strcmp(url, rtSharedUrlEnviada) &&
      !strcmp(mediaKey ? mediaKey : "", rtSharedKeyEnviada)) return;
  snprintf(rtSharedUrlEnviada, sizeof rtSharedUrlEnviada, "%s", url);
  snprintf(rtSharedKeyEnviada, sizeof rtSharedKeyEnviada, "%s", mediaKey ? mediaKey : "");
  rtSharedEnviado = 1;
  rtBroadcastStream(url, mediaKey);
}
int festa_definir_partilha(int ligada) {
  if (!emSessao || !festa_eh_host()) return 0;
  if (rtSharing == ligada) return 1;
  rtSharing = ligada;
  if (!ligada) {
    rtSharedEnviado = 0;
    rtSharedUrlEnviada[0] = 0;
    rtSharedKeyEnviada[0] = 0;
    rtBroadcastStream(NULL, NULL);
  } else if (rtSharedEnviado) {
    rtBroadcastStream(rtSharedUrlEnviada, rtSharedKeyEnviada);
  }
  return 1;
}
int festa_compartilhando(void) { return rtSharing; }
const FestaStream *festa_stream_recebido(void) { return rtSharedTem ? &rtShared : NULL; }
int festa_stream_para(const char *metaId, int season, int episode,
                      char *url, unsigned tamUrl, char *hostNome, unsigned tamNome) {
  char tipo[24], mid[96], sTxt[16], eTxt[16];
  const char *p1, *p2, *p3;
  if (!rtSharedTem || !metaId) return 0;
  p1 = strchr(rtShared.mediaKey, '|');
  if (!p1) return 0;
  p2 = strchr(p1 + 1, '|');
  if (!p2) return 0;
  p3 = strchr(p2 + 1, '|');
  if (!p3) return 0;
  snprintf(tipo, sizeof tipo, "%.*s", (int)(p1 - rtShared.mediaKey), rtShared.mediaKey);
  snprintf(mid, sizeof mid, "%.*s", (int)(p2 - p1 - 1), p1 + 1);
  snprintf(sTxt, sizeof sTxt, "%.*s", (int)(p3 - p2 - 1), p2 + 1);
  snprintf(eTxt, sizeof eTxt, "%s", p3 + 1);
  (void)tipo;
  if (strcmp(mid, metaId)) return 0;
  if (atoi(sTxt) != season || atoi(eTxt) != episode) return 0;
  if (url) snprintf(url, tamUrl, "%s", rtShared.url);
  if (hostNome) snprintf(hostNome, tamNome, "%s", rtShared.hostNome);
  return 1;
}
FestaAcao festa_passo_player(int pausadoLocal, long long posLocalMs, long long durMs,
                             const char *mediaKeyLocal, int esperando, double rateLocal,
                             unsigned agoraMs) {
  FestaAcao acao;
  FestaPresenca minha;
  FestaPlayback latestCoord;
  char chaveSessao[128];
  int naMedia = 1, mudou = 0, coordPublicou = 0;
  memset(&acao, 0, sizeof acao);
  if (!emSessao) return acao;
  rtPasso(agoraMs);
  if (!emSessao) return acao;
  rtMediaKeySessao(chaveSessao, sizeof chaveSessao);
  naMedia = mediaKeyLocal && chaveSessao[0] && !strcmp(mediaKeyLocal, chaveSessao);
  /* Coordenador do grupo a cada 500 ms (coordinatorTick oficial). */
  if ((int)(agoraMs - rtCoordProxMs) >= 0) {
    rtCoordProxMs = agoraMs + 500;
    coordPublicou = rtTickCoordenador(agoraMs, &latestCoord);
  }
  /* Publica o proprio estado quando muda (pausa, espera, salto, velocidade).
     No quadro em que o coordenador acabou de publicar, nao republica: o
     player aplica a acao agora e o estado local converge no proximo. */
  if (naMedia && rtEhControlavel() && !coordPublicou) {
    long long salto = posLocalMs - pubPosMs;
    double difRate = rateLocal - pubRate;
    if (salto < 0) salto = -salto;
    if (difRate < 0) difRate = -difRate;
    mudou = !pubTem || pubPausado != pausadoLocal || pubEsperando != esperando ||
            salto > 2000 || difRate > 0.01;
    if (mudou)
      festa_publicar_playback(pausadoLocal, posLocalMs,
                              rateLocal >= 0.25 && rateLocal <= 4.0 ? rateLocal : 1.0,
                              esperando, mediaKeyLocal, agoraMs);
  }
  /* Presenca propria no canal. */
  if (naMedia) {
    int st = esperando == 2 ? FESTA_ST_BUFFERING
             : esperando ? FESTA_ST_LOADING : FESTA_ST_READY;
    long gap = 0;
    if (rtTemRemoto && !pausadoLocal && !rtRemoto.paused) {
      long long esp = festa_sync_esperado(&rtRemoto, festa_agora_servidor(agoraMs), durMs);
      gap = (long)(esp - posLocalMs);
      if (gap > 2000) st = FESTA_ST_BEHIND;
    }
    rtPresencaPropria(&minha, st, chaveSessao, 0, 0);
    if (st == FESTA_ST_BEHIND) {
      minha.behindMs = festa_sync_atraso_reportado(gap);
      minha.temBehind = 1;
    }
    rtGuardarPresenca(&minha);
    rtEnviarPresenca(&minha);
  } else if (mediaKeyLocal && mediaKeyLocal[0]) {
    rtPresencaPropria(&minha, FESTA_ST_READY, mediaKeyLocal, 0, 0);
    rtGuardarPresenca(&minha);
    rtEnviarPresenca(&minha);
  } else {
    rtPresencaPropria(&minha, FESTA_ST_BROWSING, "", 0, 0);
    rtGuardarPresenca(&minha);
    rtEnviarPresenca(&minha);
  }
  if (!naMedia) return acao;
  {
    /* Alvo da correcao: o que o coordenador acabou de publicar, senao o
       playback remoto aceito. */
    const FestaPlayback *alvo = NULL;
    long long esp;
    FestaCorrecao cor;
    if (coordPublicou && rtTemPropria) alvo = &rtPropria;
    else if (rtTemRemoto) alvo = &rtRemoto;
    if (!alvo) return acao;
    esp = festa_sync_esperado(alvo, festa_agora_servidor(agoraMs), durMs);
    cor = festa_sync_correcao(posLocalMs, esp, alvo->paused, rtNudging);
    acao.tem = 1;
    acao.pausado = alvo->paused;
    acao.temRate = 1;
    if (cor.tipo == FESTA_SYNC_BUSCAR) {
      acao.buscar = 1;
      acao.posMs = cor.posMs;
      acao.rate = alvo->rate > 0 ? alvo->rate : 1.0;   // buscar limpa o nudge
      rtNudging = 0;
    } else if (cor.tipo == FESTA_SYNC_ACELERAR) {
      double r = cor.fator * (alvo->rate > 0 ? alvo->rate : 1.0);
      acao.rate = r < 0.25 ? 0.25 : r > 4.0 ? 4.0 : r;
      rtNudging = 1;
    } else {
      acao.rate = alvo->rate > 0 ? alvo->rate : 1.0;   // em sincronia: limpa
      rtNudging = 0;
    }
  }
  return acao;
}

// ------------------------------------------------------------ tela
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
  if (feEHospedeiro()) n++;   /* hostOnly */
  if (feEHospedeiro()) n++;   /* partilha */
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
    if (ehHost && feFoco == idx) { festa_definir_partilha(!festa_compartilhando()); return; }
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
  if (snap.serverTimeMs > 0)
    festa_relogio_amostrar((long long)snap.serverTimeMs, jobMonoInicio);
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
  if (!feAberto) return;
  feResultado();
  rtPasso(agora ? (unsigned)agora : (unsigned)SDL_GetTicks());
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
/* Texto de estado do membro (memberStatusText do oficial, partyUi.js):
   sem presenca = Desconectado; media diferente = escolhendo/outro
   conteudo; atrasado com behind_ms = "mm:ss de atraso". */
static void feStatusMembro(int i, char *dst, unsigned tam) {
  const FestaPresenca *p = festa_presenca_de(sessaoAtual.membros[i].id);
  char chave[128];
  int eu = !strcmp(sessaoAtual.membros[i].id, sessaoAtual.memberId);
  if (!p || (feDesconectado && !eu)) { snprintf(dst, tam, "%s", i18n("Desconectado")); return; }
  rtMediaKeySessao(chave, sizeof chave);
  if (strcmp(p->mediaKey, chave)) {
    snprintf(dst, tam, "%s", i18n(p->status == FESTA_ST_BROWSING
                                        ? "Escolhendo uma fonte"
                                        : "Assistindo a outro conteúdo"));
    return;
  }
  if (p->status == FESTA_ST_BEHIND && p->temBehind) {
    long total = p->behindMs / 1000;
    long h = total / 3600, m = (total % 3600) / 60, s = total % 60;
    char fmt[24], atraso[64];
    if (h > 0) snprintf(fmt, sizeof fmt, "%ld:%02ld:%02ld", h, m, s);
    else snprintf(fmt, sizeof fmt, "%02ld:%02ld", m, s);
    snprintf(atraso, sizeof atraso, i18n("%s de atraso"), fmt);
    snprintf(dst, tam, "%s", atraso);
    return;
  }
  switch (p->status) {
    case FESTA_ST_READY: case FESTA_ST_BEHIND:
      snprintf(dst, tam, "%s", i18n("Assistindo")); break;
    case FESTA_ST_BUFFERING:
      snprintf(dst, tam, "%s", i18n("Carregando vídeo")); break;
    case FESTA_ST_LOADING:
      snprintf(dst, tam, "%s", i18n("Carregando")); break;
    default:
      snprintf(dst, tam, "%s", i18n("Escolhendo uma fonte")); break;
  }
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
    feCartao(x, y, w, 112, feFoco == idx && !feConfirm);
    feTexto(TXT_V2_ROT, i18n("Compartilhar minha fonte"), x + 32, y + 14, 255, 255, 255);
    txt_bloco_corta(TXT_V2_24, i18n("Seus amigos poderão usar seu link em vez de escolher uma fonte. Atenção: ele pode incluir sua chave de acesso Debrid."),
                    179, 179, 179, x + 32, y + 52, w - 64, 32, 1, 2);
    if (festa_compartilhando() && !rtSharedEnviado)
      feTexto(TXT_V2_24, i18n("Esta fonte não pode ser compartilhada."), x + 32, y + 52 + 64, 255, 200, 140);
    idx++;
    y += 128;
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
    { char st[96];
      feStatusMembro(i, st, sizeof st);
      strncat(rot, " · ", sizeof rot - strlen(rot) - 1);
      strncat(rot, st, sizeof rot - strlen(rot) - 1); }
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
    /* Official showConfirmDialog (partyUi.js:361-387): NuvioDialog at
       widthVw 43.75 (840px), backdrop rgba(0,0,0,.84) (components-05.css
       .nuvio-dialog-backdrop), panel #1a1a1a r32 pad48 gap32 with a 2px
       rgba(255,255,255,.06) border, title 40/500 (TXT_LOGIN_CARD), subtitle
       28/400 #b3b3b3 (TXT_V2_28, margin-top -16 so 16 below the title), and
       a vertical action column (gap 32) of full-width pill buttons: min-h
       80, pad 20/32, 28/500 (TXT_CALLOUT), #242424 unfocused, focused white
       bg / #121212 text at scale 1.1 (components-06.css). Buttons are
       [Cancel, confirm] and Cancel takes the initial focus (feConfirmFoco
       0, set in feConfirmarAbrir). Leave keeps a native confirmation the
       official screen does not ask for (partyScreen.js "leave" acts
       directly) — recorded deviation, same shell. */
    float pw = NV_TELA_W * 0.4375f, pad = 48.0f, gap = 32.0f;
    float bw = pw - 2.0f * pad, bh = 80.0f;
    float px = (NV_TELA_W - pw) * .5f;
    const char *titulo = feConfirm == 1 ? i18n("Sair da sessão")
                       : feConfirm == 2 ? i18n("Encerrar a sessão?")
                                        : i18n("Remover membro?");
    const char *msg = feConfirm == 1 ? i18n("Você sairá da sessão.")
                    : feConfirm == 2 ? i18n("Todos serão desconectados da sessão.")
                                     : i18n("Essa pessoa não poderá entrar novamente nesta sessão.");
    TxtLinha tit = txt_linha(TXT_LOGIN_CARD, titulo, 255, 255, 255, 255);
    float subH = txt_bloco_corta(TXT_V2_28, msg, 179, 179, 179, -4000, -4000,
                                 pw - 2.0f * pad, 40.0f, 0.0f, 0);
    float ph = pad + (float)tit.h + 16.0f + subH + gap + bh + gap + bh + pad;
    float py = (NV_TELA_H - ph) * .5f;
    GfxRect painel = { px, py, pw, ph };
    gfx_cor((GfxRect){ 0, 0, NV_TELA_W, NV_TELA_H }, 0, 0, 0, 0, .84f);
    gfx_cor(painel, 32.0f / ph, .102f, .102f, .102f, 1);
    gfx_anel(painel, 32.0f / ph, 2.0f, 1, 1, 1, .06f);
    txt_desenhar_alpha(tit, px + pad, py + pad, 1);
    txt_bloco_corta(TXT_V2_28, msg, 179, 179, 179, px + pad,
                    py + pad + (float)tit.h + 16.0f, pw - 2.0f * pad, 40.0f, 1, 0);
    {
      float by = py + pad + (float)tit.h + 16.0f + subH + gap;
      int j;
      const char *rot[2];
      rot[0] = i18n("Cancelar");
      rot[1] = feConfirm == 1 ? i18n("Sair da sessão") : feConfirm == 2 ? i18n("Encerrar para todos") : i18n("Remover");
      for (j = 0; j < 2; j++) {
        float foc = feConfirmFoco == j;
        float esc = foc ? 1.1f : 1.0f;
        GfxRect base = { px + pad, by, bw, bh };
        GfxRect b = { base.x - base.w * (esc - 1.0f) * .5f,
                      base.y - base.h * (esc - 1.0f) * .5f,
                      base.w * esc, base.h * esc };
        float bg = foc ? .961f : .141f;
        int fg = foc ? 18 : 255;
        gfx_cor(b, .5f, bg, bg, bg, 1);
        { TxtLinha t = txt_linha(TXT_CALLOUT, rot[j], fg, fg, fg, 255);
          txt_desenhar_alpha(t, b.x + 32.0f * esc, b.y + (b.h - (float)t.h) * .5f, 1); }
        by += bh + gap;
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
void festa_shot_presenca(const char *memberId, int status, const char *mediaKey,
                         long behindMs, int temBehind) {
  FestaPresenca p;
  memset(&p, 0, sizeof p);
  snprintf(p.memberId, sizeof p.memberId, "%s", memberId ? memberId : "");
  p.status = status;
  snprintf(p.mediaKey, sizeof p.mediaKey, "%s", mediaKey ? mediaKey : "");
  p.behindMs = behindMs;
  p.temBehind = temBehind;
  rtGuardarPresenca(&p);
}
void festa_shot_confirmar(int tipo, int foco) {
  feConfirm = tipo;
  feConfirmFoco = foco ? 1 : 0;
  feAlvo[0] = 0;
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
