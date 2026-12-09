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

// ---- desenho/i18n ------------------------------------------------------------
void gfx_cor(GfxRect r, float round, float red, float green, float blue, float a) {
  (void)r; (void)round; (void)red; (void)green; (void)blue; (void)a;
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

  printf("festa official: ok\n");
  (void)sairCalls;
  return 0;
}
