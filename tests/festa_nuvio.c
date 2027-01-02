// CHECKPOINT 30 — Watch Party (partyModels/partyApi/partyScreen): codigo
// de 6 letras sem ambiguos, erros do servidor, decode do snapshot/preview,
// RPCs com dublê de nuvem (identidade, retry PGRST202 sem profile index),
// e a tela: keypad + preview, entrar, joined, visao geral com soster de
// participante, sair/encerrar com confirmacao. Sem red: o dublê responde
// as RPCs escritas em fixture, entao o protocolo fica provado e a sync
// ao vivo (realtime) segue registrada como lacuna no PARITY-PLAN.
#define _GNU_SOURCE 1
#define NV_TPK_NUVIO_HOME 1
#include "../src/festa.c"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

// ---- sessao/perfis/nuvem dublês --------------------------------------------
static int logada = 1, sairCalls;
static char tokBuf[3000];
int sessao_logada(void) { return logada; }
int sessao_token_copiar(char *dst, size_t n) {
  if (!logada) { if (dst && n) dst[0] = 0; return 0; }
  snprintf(dst, n, "jwt-test");
  return 1;
}
int sessao_identidade_local_copiar(char *u, size_t nu, char *j, size_t nj) {
  if (!u || !nu || !j || !nj) return 0;
  snprintf(u, nu, "user-uuid");
  snprintf(j, nj, "jwt-test");
  return logada;
}
static const ContaPerfil perfilTeste = { 2, "Minha TV", "#112233", "", "", 1, 0, 0 };
const ContaPerfil *perfis_item_ativo(void) { return &perfilTeste; }
int perfis_ativo(void) { return 2; }

static char rpcUltima[128], rpcUltimoCorpo[2048];
static int rpcCalls, rpcComIndice;
static const char *rpcResposta;
static int rpcStatus = 200;
char *nuvem_rpc_com(const char *funcao, const char *corpoJson, const char *bearer, int *status) {
  (void)bearer;
  rpcCalls++;
  snprintf(rpcUltima, sizeof rpcUltima, "%s", funcao);
  snprintf(rpcUltimoCorpo, sizeof rpcUltimoCorpo, "%s", corpoJson ? corpoJson : "");
  if (strstr(rpcUltimoCorpo, "p_profile_index")) rpcComIndice++;
  if (status) *status = rpcStatus;
  return rpcResposta ? strdup(rpcResposta) : NULL;
}

// ---- realtime dublês: ws nunca abre no teste (quadros vao por rtQuadro) -----
DiscordWs *dws_abrir(const char *url) { (void)url; return NULL; }
int dws_estado(DiscordWs *w) { (void)w; return DWS_CAIU; }
int dws_codigo_fechamento(DiscordWs *w) { (void)w; return 0; }
int dws_enviar(DiscordWs *w, const char *t) { (void)w; (void)t; return -1; }
char *dws_receber(DiscordWs *w) { (void)w; return NULL; }
void dws_fechar(DiscordWs *w) { (void)w; }
const char *nuvem_url(void) { return "https://api.nuvio.tv"; }
const char *nuvem_anon(void) { return "anon-test"; }

// ---- desenho/i18n ------------------------------------------------------------
/* Recorder for the confirmation-dialog geometry asserts below: the stubs
   otherwise discard every rect. */
typedef struct { float x, y, w, h, r, g, b, a; } GfxRegRec;
static GfxRegRec gfxReg[1024];
static int gfxN;
void gfx_cor(GfxRect r, float round, float red, float green, float blue, float a) {
  (void)round;
  if (gfxN < (int)(sizeof gfxReg / sizeof gfxReg[0]))
    gfxReg[gfxN++] = (GfxRegRec){ r.x, r.y, r.w, r.h, red, green, blue, a };
}
void gfx_anel(GfxRect r, float round, float width, float red, float green, float blue, float a) {
  (void)r; (void)round; (void)width; (void)red; (void)green; (void)blue; (void)a;
}
TxtLinha txt_linha(TxtEstilo s, const char *t, int r, int g, int b, int a) {
  TxtLinha x; memset(&x, 0, sizeof x);
  (void)s; (void)t; (void)r; (void)g; (void)b; (void)a;
  return x;
}
TxtLinha txt_linha_corta(TxtEstilo s, const char *t, int r, int g, int b, int a, float maxw) {
  (void)maxw;
  return txt_linha(s, t, r, g, b, a);
}
float txt_bloco_corta(TxtEstilo s, const char *t, int r, int g, int b, float x, float y, float larg, float leading, float alpha, int maxLinhas) {
  (void)s; (void)t; (void)r; (void)g; (void)b; (void)x; (void)y; (void)larg; (void)leading; (void)alpha; (void)maxLinhas;
  return 32;
}
void txt_desenhar_alpha(TxtLinha t, float x, float y, float a) { (void)t; (void)x; (void)y; (void)a; }
const char *i18n(const char *s) { return s; }

static const char *SNAP =
  "{\"party\":{\"id\":\"party-1\",\"code\":\"ABC234\",\"host_member_id\":\"m-host\","
  "\"host_only\":false,\"max_members\":4,"
  "\"media\":{\"type\":\"movie\",\"meta_id\":\"tt0111161\",\"meta_type\":\"movie\",\"title\":\"Um Sonho de Liberdade\",\"season\":null,\"episode\":null}},"
  "\"members\":[{\"id\":\"m-host\",\"display_name\":\"Ana\"},{\"id\":\"m-me\",\"display_name\":\"Minha TV\"}],"
  "\"member_id\":\"m-me\",\"server_time_ms\":12345}";
static const char *PREVIEW =
  "{\"media\":{\"type\":\"movie\",\"meta_id\":\"tt0111161\",\"meta_type\":\"movie\",\"title\":\"Um Sonho de Liberdade\"},"
  "\"host\":{\"id\":\"m-host\",\"display_name\":\"Ana\"},\"members\":2,\"max_members\":4}";

static void tecla(SDL_Keycode k) {
  SDL_Event e;
  memset(&e, 0, sizeof e);
  e.type = SDL_KEYDOWN;
  e.key.keysym.sym = k;
  festa_evento(&e);
}
static void esperarTrabalho(void) {
  int i;
  for (i = 0; i < 300 && festa_trabalho_rodando(); i++) usleep(5000);
  assert(!festa_trabalho_rodando());
}

int main(void) {
  char buf[64];
  FestaSnapshot snap;
  FestaPreview prev;
  int erro = 0;

  // ---- codigo ---------------------------------------------------------------
  festa_codigo_normalizar("ab-c1!x9z", buf, sizeof buf);
  assert(!strcmp(buf, "ABCX9Z"));   // 1 (ambiguo) e simbolos saem; X fica
  festa_codigo_normalizar("abc234", buf, sizeof buf);
  assert(!strcmp(buf, "ABC234") && festa_codigo_valido(buf));
  assert(!festa_codigo_valido("ABC23") && !festa_codigo_valido("ABC2345"));
  festa_codigo_formatar("abc234", buf, sizeof buf);
  assert(!strcmp(buf, "ABC 234"));
  festa_codigo_formatar("ab", buf, sizeof buf);
  assert(!strcmp(buf, "AB"));

  // ---- erros ------------------------------------------------------------------
  assert(festa_erro_de("party_not_found") == FESTA_NOTFOUND);
  assert(festa_erro_de("party_full") == FESTA_FULL);
  assert(festa_erro_de("removed") == FESTA_REMOVED);
  assert(festa_erro_de("not_member") == FESTA_REMOVED);
  assert(festa_erro_de("party_ended") == FESTA_ENDED);
  assert(festa_erro_de("rate_limited") == FESTA_RATELIMITED);
  assert(festa_erro_de("unavailable") == FESTA_UNAVAILABLE);
  assert(festa_erro_de("qualquer") == FESTA_NETWORK && festa_erro_de(NULL) == FESTA_NETWORK);
  assert(strstr(festa_erro_texto(FESTA_NOTFOUND), "nenhuma sessão") != NULL);

  // ---- decode -------------------------------------------------------------------
  assert(festa_analisar_snapshot(SNAP, &snap, &erro) == FESTA_OK);
  assert(!strcmp(snap.partyId, "party-1") && !strcmp(snap.codigo, "ABC234"));
  assert(!strcmp(snap.memberId, "m-me") && !strcmp(snap.hostMemberId, "m-host"));
  assert(!strcmp(snap.mediaTitulo, "Um Sonho de Liberdade") && !strcmp(snap.mediaId, "tt0111161"));
  assert(snap.nMembros == 2 && !strcmp(snap.membros[0].nome, "Ana") && snap.maxMembers == 4);
  assert(festa_analisar_snapshot("{\"error\":\"party_not_found\"}", &snap, &erro) == FESTA_NOTFOUND);
  assert(festa_analisar_preview(PREVIEW, &prev, &erro) == FESTA_OK);
  assert(!strcmp(prev.hostNome, "Ana") && prev.membros == 2 && prev.maxMembros == 4);
  assert(!strcmp(prev.mediaTitulo, "Um Sonho de Liberdade"));

  // ---- RPC join: identidade + retry sem profile index -------------------------
  rpcResposta = "{\"code\":\"PGRST202\",\"message\":\"missing\"}";
  rpcStatus = 404;
  rpcCalls = 0; rpcComIndice = 0;
  assert(festa_rpc_join("ABC234", &snap) == FESTA_NETWORK);
  assert(rpcCalls == 2 && rpcComIndice == 1);   // 1a com indice, retry sem
  assert(strstr(rpcUltima, "watch_party_join") != NULL);
  rpcResposta = SNAP; rpcStatus = 200;
  rpcCalls = 0;
  assert(festa_rpc_join("ABC234", &snap) == FESTA_OK);
  assert(strstr(rpcUltimoCorpo, "p_display_name\":\"Minha TV\"") != NULL);
  assert(strstr(rpcUltimoCorpo, "p_avatar_color\":\"#112233\"") != NULL);
  assert(strstr(rpcUltimoCorpo, "nuvio-tv-") != NULL);

  // ---- Tela: keypad digita, preview automatico, entrar, joined, overview -----
  rpcResposta = "true"; rpcStatus = 200;
  festa_abrir();
  esperarTrabalho();
  rpcResposta = PREVIEW;
  festa_atualizar(.016f, 0);
  assert(festa_modo() == FE_JOIN && festa_erro_tela() == FESTA_OK);
  // Digita ABC234 pelo keypad: A(0) B(1) C(2) 2(esta no alfabeto 24?)...
  // alfabeto: ABCDEFGHJKLMNPQRSTUVWXYZ23456789 -> '2' = indice 24, '3'=25, '4'=26
  festa_evento(&(SDL_Event){0});   // no-op sanity (sem KEYDOWN)
  tecla(SDLK_RETURN);              // A
  assert(!strcmp(festa_codigo_tela(), "A"));
  tecla(SDLK_RIGHT); tecla(SDLK_RETURN);  // B
  tecla(SDLK_RIGHT); tecla(SDLK_RETURN);  // C
  assert(!strcmp(festa_codigo_tela(), "ABC"));
  tecla(SDLK_DOWN); tecla(SDLK_DOWN); tecla(SDLK_DOWN);   // C -> linha 4 col C(2) = indice 26? 2+24=26 -> '4'
  assert(festa_foco() == 26);
  tecla(SDLK_LEFT); tecla(SDLK_LEFT); tecla(SDLK_RETURN); // '2'
  assert(!strcmp(festa_codigo_tela(), "ABC2"));
  tecla(SDLK_RIGHT); tecla(SDLK_RETURN);  // '3'
  tecla(SDLK_RIGHT); tecla(SDLK_RETURN);  // '4' -> completo: preview dispara
  assert(!strcmp(festa_codigo_tela(), "ABC234"));
  esperarTrabalho();
  festa_atualizar(.016f, 0);
  assert(fePreviewTem && !strcmp(fePreview.hostNome, "Ana"));
  // Apagar e redigitar nao e necessario: entrar direto.
  rpcResposta = SNAP; rpcStatus = 200;
  tecla(SDLK_DOWN);   // indice 26 -> 32 (apagar)
  assert(festa_foco() == 32);
  tecla(SDLK_RIGHT);  // -> 33 entrar
  assert(festa_foco() == 33);
  tecla(SDLK_RETURN);
  esperarTrabalho();
  festa_atualizar(.016f, 0);
  assert(festa_modo() == FE_JOINED);
  festa_atualizar(1.7f, 0);
  assert(festa_modo() == FE_OVERVIEW);
  assert(festa_em_sessao() && !festa_eh_host());
  festa_desenhar(0);
  // Confirmacao oficial (partyUi showConfirmDialog): painel 43.75vw=840,
  // veu .84, botoes-pilula verticais de 80 (o focado a escala 1.1 vira
  // 88 de altura). O stub de texto zera larguras/alturas, entao so a
  // geometria derivada de constantes entra aqui.
  {
    int i, painel = -1, botoes80 = 0, botoes88 = 0, veu = 0;
    feConfirmarAbrir(2, NULL);
    assert(feConfirm == 2 && feConfirmFoco == 0);   // padrao: Cancelar
    gfxN = 0;
    festa_desenhar(0);
    feConfirm = 0;
    for (i = 0; i < gfxN; i++) {
      if (gfxReg[i].w == 1920.0f && gfxReg[i].h == 1080.0f &&
          gfxReg[i].a > .83f && gfxReg[i].a < .85f) veu = 1;
      if (painel < 0 && gfxReg[i].w == 840.0f) painel = i;
      else if (painel >= 0 && i > painel) {
        if (gfxReg[i].h == 80.0f) botoes80++;
        if (gfxReg[i].h == 88.0f) botoes88++;   // focado: 80 * 1.1
      }
    }
    assert(veu && painel >= 0);
    assert(gfxReg[painel].r > .09f && gfxReg[painel].r < .115f);
    assert(botoes80 >= 1 && botoes88 >= 1);
  }
  // Desconexao: heartbeat falho em sessao marca "Reconectando…" e o proximo
  // heartbeat bom limpa (sem realtime, o batimento e o sinal que temos).
  assert(!festa_desconectado());
  rpcResposta = NULL; rpcStatus = 200;
  festa_job_heartbeat();
  esperarTrabalho();
  festa_atualizar(.016f, 0);
  assert(festa_desconectado() && festa_em_sessao());
  festa_desenhar(0);   // desenha o rotulo de reconexao sem cair
  rpcResposta = SNAP; rpcStatus = 200;
  festa_job_heartbeat();
  esperarTrabalho();
  festa_atualizar(.016f, 0);
  assert(!festa_desconectado());

  // ---- Realtime: decode de presenca/playback (partyModels) -------------------
  { FestaPresenca pr; FestaPlayback pb;
    assert(festa_decodificar_presenca(
      "{\"member_id\":\"m-host\",\"status\":\"behind\",\"media_key\":\"movie|tt0111161||\",\"behind_ms\":65000}", &pr));
    assert(pr.status == FESTA_ST_BEHIND && pr.temBehind && pr.behindMs == 65000);
    assert(festa_decodificar_presenca("{\"member_id\":\"m-host\"}", &pr) && pr.status == FESTA_ST_BROWSING);
    assert(!festa_decodificar_presenca("{\"status\":\"ready\"}", &pr));
    assert(!festa_decodificar_presenca("{\"member_id\":\"m\",\"status\":\"voando\"}", &pr));
    assert(festa_decodificar_playback(
      "{\"seq\":9,\"member_id\":\"m-host\",\"paused\":true,\"position_ms\":120000,\"rate\":1.5,\"at\":5000,\"media_key\":\"movie|tt0111161||\",\"waiting\":false}", &pb));
    assert(pb.seq == 9 && pb.paused && pb.positionMs == 120000 && pb.rate == 1.5 && pb.at == 5000);
    assert(!festa_decodificar_playback("{\"paused\":false,\"position_ms\":1,\"at\":1}", &pb));
    assert(!festa_decodificar_playback("{\"seq\":1,\"paused\":\"sim\",\"position_ms\":1,\"at\":1}", &pb));
  }
  { char chave[128];
    festa_media_key("Movie", "tt0111161", 0, 0, chave, sizeof chave);
    assert(!strcmp(chave, "movie|tt0111161||"));
    festa_media_key("series", "tt0944947", 2, 3, chave, sizeof chave);
    assert(!strcmp(chave, "series|tt0944947|2|3"));
  }
  // Snapshot com party.playback decodifica junto.
  { FestaSnapshot s2; int e2 = 0;
    const char *SNAP_PB =
      "{\"party\":{\"id\":\"party-1\",\"code\":\"ABC234\",\"host_member_id\":\"m-host\","
      "\"host_only\":false,\"max_members\":4,"
      "\"media\":{\"type\":\"movie\",\"meta_id\":\"tt0111161\",\"meta_type\":\"movie\",\"title\":\"Um Sonho de Liberdade\",\"season\":null,\"episode\":null},"
      "\"playback\":{\"seq\":5,\"member_id\":\"m-host\",\"paused\":true,\"position_ms\":60000,\"rate\":1,\"at\":1000,\"media_key\":\"movie|tt0111161||\"}},"
      "\"members\":[{\"id\":\"m-host\",\"display_name\":\"Ana\"}],"
      "\"member_id\":\"m-me\",\"server_time_ms\":12345}";
    assert(festa_analisar_snapshot(SNAP_PB, &s2, &e2) == FESTA_OK);
    assert(s2.temPlayback && s2.playback.seq == 5 && s2.playback.positionMs == 60000);
  }
  // ---- PartySync/PartyClock puros ----------------------------------------------
  { FestaPlayback pb; FestaCorrecao c;
    memset(&pb, 0, sizeof pb);
    pb.paused = 1; pb.positionMs = 10000; pb.at = 0; pb.rate = 1.0;
    assert(festa_sync_esperado(&pb, 99999, 0) == 10000);
    pb.paused = 0; pb.at = 1000;
    assert(festa_sync_esperado(&pb, 3000, 0) == 12000);
    pb.rate = 2.0; pb.positionMs = 1000; pb.at = 0;
    assert(festa_sync_esperado(&pb, 1000, 0) == 3000);
    assert(festa_sync_esperado(&pb, 100000, 2500) == 2500);   // clamp na duracao
    c = festa_sync_correcao(10400, 10000, 1, 0);
    assert(c.tipo == FESTA_SYNC_OK);
    c = festa_sync_correcao(10600, 10000, 1, 0);
    assert(c.tipo == FESTA_SYNC_BUSCAR && c.posMs == 10000);
    c = festa_sync_correcao(10400, 10000, 0, 0);
    assert(c.tipo == FESTA_SYNC_ACELERAR && c.fator == 0.95);
    c = festa_sync_correcao(9600, 10000, 0, 0);
    assert(c.tipo == FESTA_SYNC_ACELERAR && c.fator == 1.05);
    c = festa_sync_correcao(12000, 10000, 0, 1);
    assert(c.tipo == FESTA_SYNC_BUSCAR);
    { FestaPlayback a, b;
      memset(&a, 0, sizeof a); memset(&b, 0, sizeof b);
      snprintf(a.memberId, sizeof a.memberId, "ana"); a.seq = 3;
      snprintf(b.memberId, sizeof b.memberId, "bob"); b.seq = 3;
      assert(festa_sync_mais_novo(&b, &a) && !festa_sync_mais_novo(&a, &b));
      a.seq = 4; assert(festa_sync_mais_novo(&a, &b));
    }
    assert(festa_sync_atraso_reportado(1000) == 5000);
    assert(festa_sync_atraso_reportado(7600) == 10000);
  }
  { unsigned mono = (unsigned)SDL_GetTicks();
    long long agora;
    festa_relogio_reset();
    festa_relogio_amostrar(100000, mono - 100);
    agora = festa_agora_servidor((unsigned)SDL_GetTicks());
    assert(agora >= 100000 && agora <= 100300);
  }
  // ---- Quadros Phoenix: presenca e playback entram -------------------------------
  rtQuadro("{\"topic\":\"realtime:watch-party:party-1\",\"event\":\"presence_state\",\"ref\":null,"
           "\"payload\":{\"m-host\":{\"metas\":[{\"member_id\":\"m-host\",\"status\":\"ready\",\"media_key\":\"movie|tt0111161||\",\"phx_ref\":\"1\"}]}}}");
  { const FestaPresenca *p = festa_presenca_de("m-host");
    assert(p && p->status == FESTA_ST_READY); }
  { char st[96];
    feStatusMembro(0, st, sizeof st);   // Ana: pronta, mesma media
    assert(!strcmp(st, "Assistindo"));
    rtGuardarPresenca(&(FestaPresenca){ "m-host", FESTA_ST_BEHIND, "movie|tt0111161||", 65000, 1 });
    feStatusMembro(0, st, sizeof st);
    assert(strstr(st, "01:05") != NULL);
    rtGuardarPresenca(&(FestaPresenca){ "m-host", FESTA_ST_READY, "series|tt9|1|1", 0, 0 });
    feStatusMembro(0, st, sizeof st);
    assert(!strcmp(st, "Assistindo a outro conteúdo"));
  }
  rtQuadro("{\"topic\":\"realtime:watch-party:party-1\",\"event\":\"broadcast\",\"ref\":null,"
           "\"payload\":{\"type\":\"broadcast\",\"event\":\"state\","
           "\"payload\":{\"seq\":9,\"member_id\":\"m-host\",\"paused\":true,\"position_ms\":120000,\"rate\":1,\"at\":5000,\"media_key\":\"movie|tt0111161||\"}}}");
  { const FestaPlayback *rp = festa_playback_remoto();
    FestaAcao acao;
    assert(rp && rp->seq == 9 && rp->paused);
    rpcResposta = SNAP; rpcStatus = 200;
    acao = festa_passo_player(0, 0, 7200000, "movie|tt0111161||", 0, 1.0, 6000);
    assert(acao.tem && acao.pausado && acao.buscar && acao.posMs == 120000);
    esperarTrabalho();
    festa_atualizar(.016f, 0);
    // hostOnly fecha a porta para nao-host mesmo com seq maior.
    sessaoAtual.hostOnly = 1;
    rtQuadro("{\"topic\":\"realtime:watch-party:party-1\",\"event\":\"broadcast\",\"ref\":null,"
             "\"payload\":{\"type\":\"broadcast\",\"event\":\"state\","
             "\"payload\":{\"seq\":10,\"member_id\":\"m-x\",\"paused\":false,\"position_ms\":1,\"rate\":1,\"at\":6000,\"media_key\":\"movie|tt0111161||\"}}}");
    assert(festa_playback_remoto()->seq == 9);
    sessaoAtual.hostOnly = 0;
  }
  rtQuadro("{\"topic\":\"realtime:watch-party:party-1\",\"event\":\"presence_diff\",\"ref\":null,"
           "\"payload\":{\"joins\":{},\"leaves\":{\"m-host\":{\"metas\":[{\"member_id\":\"m-host\",\"phx_ref\":\"1\"}]}}}}");
  assert(festa_presenca_de("m-host") == NULL);
  // ---- Nudge: drift pequeno vira rate 0.95x/1.05x na acao -----------------------
  { unsigned base = (unsigned)SDL_GetTicks();
    FestaAcao a2;
    festa_relogio_reset();
    festa_relogio_amostrar(1000000, base);
    rtResumiuEmMs = 0; rtEsperaDesdeMs = 0; rtCoordProxMs = 0; rtNudging = 0;
    rtQuadro("{\"topic\":\"realtime:watch-party:party-1\",\"event\":\"broadcast\",\"ref\":null,"
             "\"payload\":{\"type\":\"broadcast\",\"event\":\"state\","
             "\"payload\":{\"seq\":11,\"member_id\":\"m-host\",\"paused\":false,\"position_ms\":100000,\"rate\":1,\"at\":1000000,\"media_key\":\"movie|tt0111161||\"}}}");
    assert(festa_playback_remoto() && festa_playback_remoto()->seq == 11);
    a2 = festa_passo_player(0, 100400, 7200000, "movie|tt0111161||", 0, 1.0, base + 10);
    assert(a2.tem && a2.temRate && a2.rate > 0.94 && a2.rate < 0.96 && !a2.buscar);
    esperarTrabalho();
    festa_atualizar(.016f, 0);
  }
  // ---- Coordenador: espera quem carrega, retoma quando chega --------------------
  { unsigned base = (unsigned)SDL_GetTicks();
    FestaAcao a3;
    rtResumiuEmMs = 0; rtEsperaDesdeMs = 0; rtCoordProxMs = 0;
    rtAssinado = 1;
    snprintf(sessaoAtual.memberId, sizeof sessaoAtual.memberId, "m-host");
    festa_relogio_amostrar(2000000, base);
    rtQuadro("{\"topic\":\"realtime:watch-party:party-1\",\"event\":\"broadcast\",\"ref\":null,"
             "\"payload\":{\"type\":\"broadcast\",\"event\":\"state\","
             "\"payload\":{\"seq\":12,\"member_id\":\"m-host\",\"paused\":false,\"position_ms\":200000,\"rate\":1,\"at\":2000000,\"media_key\":\"movie|tt0111161||\"}}}");
    assert(festa_playback_remoto() && festa_playback_remoto()->seq == 12);
    rtResumiuEmMs = 0;   // accept() carimbou a retomada; aqui o teste forca a graca vencida
    rtGuardarPresenca(&(FestaPresenca){ "m-host", FESTA_ST_LOADING, "movie|tt0111161||", 0, 0 });
    assert(rtEsperando(NULL, 0, 1) == 1);
    a3 = festa_passo_player(0, 200000, 7200000, "movie|tt0111161||", 0, 1.0, base + 20);
    assert(a3.tem && a3.pausado);   // coordenador publicou pausa-espera
    esperarTrabalho();
    festa_atualizar(.016f, 0);
    // Ana chega (Ready): a presenca sai da espera e o tick retoma.
    rtGuardarPresenca(&(FestaPresenca){ "m-host", FESTA_ST_READY, "movie|tt0111161||", 0, 0 });
    assert(rtEsperando(NULL, 0, 1) == 0);
    a3 = festa_passo_player(1, 200000, 7200000, "movie|tt0111161||", 0, 1.0, base + 700);
    assert(a3.tem && !a3.pausado);
    esperarTrabalho();
    festa_atualizar(.016f, 0);
    rtAssinado = 0;
    snprintf(sessaoAtual.memberId, sizeof sessaoAtual.memberId, "m-me");
  }
  // ---- Fonte compartilhada: recebe so do host, so URL publica -------------------
  assert(festa_url_partilhavel("https://cdn.example.com/v.mp4"));
  assert(!festa_url_partilhavel("http://127.0.0.1/v.mp4"));
  assert(!festa_url_partilhavel("https://localhost/v.mp4"));
  assert(!festa_url_partilhavel("magnet:?xt=urn:btih:x"));
  assert(!festa_definir_partilha(1));   // nao sou host
  rtQuadro("{\"topic\":\"realtime:watch-party:party-1\",\"event\":\"broadcast\",\"ref\":null,"
           "\"payload\":{\"type\":\"broadcast\",\"event\":\"stream\","
           "\"payload\":{\"member_id\":\"m-host\",\"stream\":{\"media_key\":\"movie|tt0111161||\",\"url\":\"https://cdn.example.com/filme.mp4\"}}}}");
  { const FestaStream *fs = festa_stream_recebido();
    char url[4096], host[128];
    assert(fs && !strcmp(fs->url, "https://cdn.example.com/filme.mp4"));
    assert(festa_stream_para("tt0111161", 0, 0, url, sizeof url, host, sizeof host));
    assert(!strcmp(url, "https://cdn.example.com/filme.mp4") && !strcmp(host, "Ana"));
    assert(!festa_stream_para("tt0111161", 2, 3, url, sizeof url, host, sizeof host));
    assert(!festa_stream_para("tt9999999", 0, 0, url, sizeof url, host, sizeof host));
  }
  rtQuadro("{\"topic\":\"realtime:watch-party:party-1\",\"event\":\"broadcast\",\"ref\":null,"
           "\"payload\":{\"type\":\"broadcast\",\"event\":\"stream\","
           "\"payload\":{\"member_id\":\"m-x\",\"stream\":{\"media_key\":\"movie|tt0111161||\",\"url\":\"https://cdn.example.com/outro.mp4\"}}}}");
  assert(festa_stream_recebido() && strstr(festa_stream_recebido()->url, "filme.mp4"));
  rtQuadro("{\"topic\":\"realtime:watch-party:party-1\",\"event\":\"broadcast\",\"ref\":null,"
           "\"payload\":{\"type\":\"broadcast\",\"event\":\"stream\","
           "\"payload\":{\"member_id\":\"m-host\",\"stream\":null}}}");
  assert(festa_stream_recebido() == NULL);
  // Como host: partilha liga, URL publica e enviada (dedup), desligar limpa.
  snprintf(sessaoAtual.memberId, sizeof sessaoAtual.memberId, "m-host");
  assert(festa_definir_partilha(1) && festa_compartilhando());
  festa_partilhar_stream("https://cdn.example.com/filme.mp4", "movie|tt0111161||");
  assert(rtSharedEnviado && strstr(rtSharedUrlEnviada, "filme.mp4"));
  festa_partilhar_stream("https://cdn.example.com/filme.mp4", "movie|tt0111161||");
  assert(rtSharedEnviado);
  festa_partilhar_stream("http://127.0.0.1/filme.mp4", "movie|tt0111161||");
  assert(strstr(rtSharedUrlEnviada, "filme.mp4") && !strstr(rtSharedUrlEnviada, "127.0.0.1"));
  assert(festa_definir_partilha(0) && !festa_compartilhando() && !rtSharedEnviado);
  snprintf(sessaoAtual.memberId, sizeof sessaoAtual.memberId, "m-me");
  // Participante: sair com confirmacao (padrao Cancelar).
  // Paradas: assistir(0), sair(1).
  tecla(SDLK_DOWN);
  assert(festa_foco() == 1);
  tecla(SDLK_RETURN);
  assert(feConfirm == 1 && feConfirmFoco == 0);
  tecla(SDLK_RETURN);   // Cancelar
  assert(feConfirm == 0 && festa_em_sessao());
  tecla(SDLK_RETURN);
  tecla(SDLK_RIGHT);
  assert(feConfirmFoco == 1);
  rpcResposta = "{\"ok\":true}";
  tecla(SDLK_RETURN);
  esperarTrabalho();
  festa_atualizar(.016f, 0);
  assert(festa_modo() == FE_JOIN && !festa_em_sessao());
  // Back sai da tela.
  tecla(SDLK_AC_BACK);
  assert(festa_quer_sair() == 1);

  // ---- Bloqueio por login -------------------------------------------------------
  logada = 0;
  festa_abrir();
  esperarTrabalho();
  festa_atualizar(.016f, 0);
  assert(festa_erro_tela() == FESTA_SIGNIN);
  logada = 1;

  // ---- realtime: phx_error, fim da sessao NAO religa o socket (T032) ---------
  { static int marcador;                       // socket "aberto" falso
    emSessao = 1;
    feAberto = 1;                              // a tela precisa estar aberta para
                                               // festa_atualizar rodar rtPasso
    rtWs = (DiscordWs *)&marcador;
    rtAssinado = 1;
    rtQuadro("{\"topic\":\"realtime:watch-party:party-1\",\"event\":\"phx_error\","
             "\"ref\":null,\"payload\":{}}");
    assert(rtAssinado == 0);                   // o canal caiu: precisa rejoin
    festa_atualizar(.016f, 0);                 // dws dublê responde CAIU
    assert(rtWs == NULL);                      // socket fechado
    assert(rtPediuWs == 1);                    // rejoin agendado (timer)
    emSessao = 0;                              // a pessoa saiu da festa
    festa_atualizar(.016f, 0);                 // rtPasso: rtParar() e return
    assert(rtWs == NULL && rtPediuWs == 0);    // o timer do rejoin foi cancelado
    assert(rtAssinado == 0);
    for (int i = 0; i < 5; i++) festa_atualizar(.016f, 0);
    assert(rtWs == NULL && rtPediuWs == 0);    // nada religa fora de sessao
  }

  printf("festa official: ok\n");
  (void)sairCalls;
  return 0;
}
