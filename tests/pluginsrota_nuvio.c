// CHECKPOINT 29 (P1-P16) — a rota oficial `plugins` sobre o backend
// plugins.c: foco comeca no Adicionar (methods-01), cartoes globais,
// cabecalho do repositorio com acoes por Left/Right (ativar tudo, atualizar,
// remover com confirmacao focando "Nao" primeiro), provedores com toggle e
// diagnostico, overlay de status com TTL oficial (3s sucesso / 5s erro,
// setStatus) e o runtime nao suportado. Backend e teclado sao dublês no
// padrao do colecoesui_nuvio.c: o que se prova e a maquina de estados da
// rota; a persistencia real vive em tests/plugins_fontes.c e afins.
#define NV_TPK_NUVIO_HOME 1
#include "../src/pluginsrota.c"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

// ---- dublê do backend plugins.c -------------------------------------------
static int disp = 1, ligado, agruparSet, addCodigo = 1, atualizarCalls;
static int nRepos;
static PlugRepo repos[3];
static PlugScraper scr[3][3];
static int scrN[3], scrLig[3];
static int addCalls, removeCalls, altRepoCalls, removerResult = 1;
static char addUrl[600];

int plugins_disponivel(void) { return disp; }
int plugins_n_repos(void) { return nRepos; }
int plugins_repo(int i, PlugRepo *s) { if (i < 0 || i >= nRepos) return 0; *s = repos[i]; return 1; }
int plugins_repo_scrapers(int i, int *ligados) {
  if (ligados) *ligados = scrLig[i];
  return scrN[i];
}
int plugins_repo_estado(int i) { (void)i; return 1; }
int plugins_alternar_repo(int i) { altRepoCalls++; repos[i].ativo = !repos[i].ativo; return repos[i].ativo; }
int plugins_scraper(int i, int j, PlugScraper *s) {
  if (j < 0 || j >= scrN[i]) return 0;
  *s = scr[i][j];
  return 1;
}
int plugins_alternar_scraper(int i, int j) {
  scr[i][j].ativo = !scr[i][j].ativo;
  scrLig[i] += scr[i][j].ativo ? 1 : -1;
  return scr[i][j].ativo;
}
int plugins_remover_repo(int i) {
  int k;
  removeCalls++;
  if (!removerResult) return 0;
  for (k = i; k + 1 < nRepos; k++) {
    repos[k] = repos[k + 1];
    scrN[k] = scrN[k + 1]; scrLig[k] = scrLig[k + 1];
    memcpy(scr[k], scr[k + 1], sizeof scr[k]);
  }
  nRepos--;
  return 1;
}
int plugins_adicionar_repo(const char *url) {
  addCalls++;
  snprintf(addUrl, sizeof addUrl, "%s", url);
  return addCodigo;
}
void plugins_atualizar(void) { atualizarCalls++; }
// Dublê do teste por provedor (29): devolve a resposta enlatada e anota o id.
static int testeCalls;
static char testeIdVisto[64];
static PlugTeste testeResp;
int plugins_testar_scraper(const char *idScraper, PlugTeste *saida) {
  testeCalls++;
  snprintf(testeIdVisto, sizeof testeIdVisto, "%s", idScraper ? idScraper : "");
  *saida = testeResp;
  return saida->estado >= 0;
}
static void esperarTeste(void) {
  int i;
  for (i = 0; i < 200 && pluginsrota_teste_rodando(); i++) {
    struct timespec ts = { 0, 10 * 1000 * 1000 };
    nanosleep(&ts, NULL);
    pluginsrota_atualizar(0.016f, 1000 + (unsigned)i * 16);
  }
}
int plugins_atualizando(void) { return 0; }
int plugins_ligado(void) { return ligado; }
void plugins_definir_ligado(int l) { ligado = l ? 1 : 0; }
int plugins_agrupar(void) { return agruparSet; }
void plugins_definir_agrupar(int a) { agruparSet = a ? 1 : 0; }

// ---- dublê do teclado compartilhado ---------------------------------------
static int kbAberto, kbResultado;
static char kbTexto[600];
void teclado_contexto(const char *t) { (void)t; }
void teclado_abrir_com(const char *titulo, const char *dica, int max, const char *alfabeto, const char *inicial) {
  (void)titulo; (void)dica; (void)max; (void)alfabeto;
  kbAberto = 1;
  snprintf(kbTexto, sizeof kbTexto, "%s", inicial ? inicial : "");
}
void teclado_tipo(int t) { (void)t; }
int teclado_aberto(void) { return kbAberto; }
void teclado_evento(const SDL_Event *e) { (void)e; }
int teclado_resultado(void) { int r = kbResultado; kbResultado = 0; return r; }
const char *teclado_texto(void) { return kbTexto; }
void teclado_atualizar(float dt, Uint32 agora) { (void)dt; (void)agora; }
void teclado_desenhar(Uint32 agora) { (void)agora; }
void registro_aviso_legal(void) {}

// ---- dublês de desenho -----------------------------------------------------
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
static int clipLevel;
void gfx_recorte(float x, float y, float w, float h) { (void)x; (void)y; (void)w; (void)h; clipLevel++; }
void gfx_sem_recorte(void) { clipLevel--; assert(clipLevel == 0); }
TxtLinha txt_linha(TxtEstilo s, const char *t, int r, int g, int b, int a) {
  TxtLinha x; memset(&x, 0, sizeof x);
  (void)s; (void)t; (void)r; (void)g; (void)b; (void)a;
  return x;
}
float txt_bloco(TxtEstilo s, const char *t, int r, int g, int b, float x, float y, float larg, float leading, float alpha, int maxLinhas) {
  (void)s; (void)t; (void)r; (void)g; (void)b; (void)x; (void)y; (void)larg; (void)leading; (void)alpha; (void)maxLinhas;
  return 30;
}
void txt_desenhar_alpha(TxtLinha t, float x, float y, float a) { (void)t; (void)x; (void)y; (void)a; }
const char *i18n(const char *s) { return s; }

static void tecla(SDL_Keycode k) {
  SDL_Event e;
  memset(&e, 0, sizeof e);
  e.type = SDL_KEYDOWN;
  e.key.keysym.sym = k;
  pluginsrota_evento(&e);
}
static void montar(int doisRepos) {
  disp = 1; ligado = 0; agruparSet = 0; addCodigo = 1;
  atualizarCalls = addCalls = removeCalls = altRepoCalls = 0;
  kbAberto = 0; kbResultado = 0; kbTexto[0] = 0;
  memset(repos, 0, sizeof repos); memset(scr, 0, sizeof scr);
  memset(scrN, 0, sizeof scrN); memset(scrLig, 0, sizeof scrLig);
  nRepos = doisRepos ? 2 : 1;
  snprintf(repos[0].nome, sizeof repos[0].nome, "Repo Um");
  snprintf(repos[0].url, sizeof repos[0].url, "https://example.com/manifest.json");
  snprintf(repos[0].tipo, sizeof repos[0].tipo, "NUVIO_JS");
  repos[0].ativo = 1;
  scrN[0] = 3; scrLig[0] = 1;
  snprintf(scr[0][0].id, sizeof scr[0][0].id, "a");
  snprintf(scr[0][0].nome, sizeof scr[0][0].nome, "Alpha");
  scr[0][0].filme = 1; scr[0][0].serie = 1; scr[0][0].ativo = 1;
  snprintf(scr[0][1].id, sizeof scr[0][1].id, "b");
  snprintf(scr[0][1].nome, sizeof scr[0][1].nome, "Beta");
  scr[0][1].filme = 1; scr[0][1].ativo = 0;
  snprintf(scr[0][2].id, sizeof scr[0][2].id, "c");
  snprintf(scr[0][2].nome, sizeof scr[0][2].nome, "Gamma");
  scr[0][2].serie = 1; scr[0][2].ativo = 0;
  if (doisRepos) {
    snprintf(repos[1].nome, sizeof repos[1].nome, "Repo Dois");
    snprintf(repos[1].tipo, sizeof repos[1].tipo, "CLOUDSTREAM_DEX");
    scrN[1] = 1; scrLig[1] = 1;
    snprintf(scr[1][0].id, sizeof scr[1][0].id, "x");
    snprintf(scr[1][0].nome, sizeof scr[1][0].nome, "DexOne");
    scr[1][0].filme = 1; scr[1][0].ativo = 1;
  }
}

int main(void) {
  int paradas0;
  // Runtime: disponivel = pronto (sem cartao); indisponivel = unsupported (2).
  montar(0);
  assert(pluginsrota_runtime() == 0);
  assert(pluginsrota_abrir());
  assert(pluginsrota_foco() == 0);          // foco inicial no Adicionar
  assert(atualizarCalls == 1);              // manifestos conferidos ao abrir
  paradas0 = pluginsrota_paradas();
  assert(paradas0 == 4);                    // add + global + agrupar + repo

  // Adicionar: OK abre o teclado; PRONTO chama o backend e mostra sucesso.
  tecla(SDLK_RETURN);
  assert(kbAberto);
  kbAberto = 0;
  snprintf(kbTexto, sizeof kbTexto, "https://example.com/novo.json");
  kbResultado = TECLADO_PRONTO;
  pluginsrota_atualizar(.016f, 0);
  assert(addCalls == 1 && !strcmp(addUrl, "https://example.com/novo.json"));
  assert(pluginsrota_status_classe() == 1);
  assert(!strcmp(pluginsrota_status(), "Repositório adicionado"));
  pluginsrota_atualizar(3.1f, 0);           // TTL de sucesso: 3 s (setStatus)
  assert(pluginsrota_status()[0] == 0);

  // URL invalida: overlay de erro some em 5 s.
  addCodigo = 0;
  tecla(SDLK_RETURN);
  assert(kbAberto);
  kbAberto = 0;
  kbResultado = TECLADO_PRONTO;
  pluginsrota_atualizar(.016f, 0);
  assert(pluginsrota_status_classe() == 2);
  assert(!strcmp(pluginsrota_status(), "Por favor, insira uma URL válida"));
  pluginsrota_atualizar(5.1f, 0);
  assert(pluginsrota_status()[0] == 0);

  // Cartao global e agrupar: OK alterna os dois ajustes do backend.
  tecla(SDLK_DOWN);
  assert(pluginsrota_foco() == 1);
  tecla(SDLK_RETURN);
  assert(ligado == 1);
  tecla(SDLK_DOWN);
  assert(pluginsrota_foco() == 2);
  tecla(SDLK_RETURN);
  assert(agruparSet == 1);
  tecla(SDLK_RETURN);
  assert(agruparSet == 0);

  // Cabecalho do repo: Right ate "Ativar tudo", OK liga os provedores parados.
  tecla(SDLK_DOWN);
  assert(pluginsrota_foco() == 3);
  tecla(SDLK_RIGHT);
  assert(pluginsrota_acao() == 1);
  tecla(SDLK_RETURN);
  assert(scr[0][0].ativo && scr[0][1].ativo && scr[0][2].ativo);
  assert(pluginsrota_acao() == 0);          // acao volta a padrao apos executar
  // De novo com tudo ligado: "Desativar tudo".
  tecla(SDLK_RIGHT);
  tecla(SDLK_RETURN);
  assert(!scr[0][0].ativo && !scr[0][1].ativo && !scr[0][2].ativo);
  scr[0][0].ativo = 1; scrLig[0] = 1;

  // Expandir mostra os provedores como paradas; OK alterna o provedor.
  tecla(SDLK_RETURN);
  assert(pluginsrota_expandido() == 0);
  assert(pluginsrota_paradas() == paradas0 + 3);
  tecla(SDLK_DOWN);                          // Alpha
  tecla(SDLK_DOWN);                          // Beta
  assert(pluginsrota_foco() == 5);
  tecla(SDLK_RETURN);
  assert(scr[0][1].ativo == 1);
  // Diagnostico: Right ate a acao, OK abre; de novo fecha.
  tecla(SDLK_RIGHT);
  tecla(SDLK_RETURN);
  assert(pluginsrota_diag_foco() == 1);
  tecla(SDLK_RIGHT);
  tecla(SDLK_RETURN);
  assert(pluginsrota_diag_foco() == 0);
  pluginsrota_desenhar(0);
  assert(clipLevel == 0);

  // Teste por provedor (29): Right ate a acao Test (toggle -> diagnostico ->
  // teste), OK lanca no fio proprio e bloqueia as acoes enquanto roda; a
  // resposta abre o painel no provedor e o diagnostico dele alterna.
  memset(&testeResp, 0, sizeof testeResp);
  testeResp.estado = 1; testeResp.n = 2;
  snprintf(testeResp.linhas[0], sizeof testeResp.linhas[0], "Fonte A · 1080p");
  snprintf(testeResp.linhas[1], sizeof testeResp.linhas[1], "Fonte B · 720p");
  testeResp.nPassos = 4;
  snprintf(testeResp.passos[0], sizeof testeResp.passos[0], "Scraper: Beta (type=NUVIO_JS)");
  snprintf(testeResp.passos[1], sizeof testeResp.passos[1], "Test: TMDB 603 (movie)");
  snprintf(testeResp.passos[2], sizeof testeResp.passos[2], "Executing JS scraper...");
  snprintf(testeResp.passos[3], sizeof testeResp.passos[3], "Result: 2 streams");
  testeCalls = 0; testeIdVisto[0] = 0;
  tecla(SDLK_RIGHT);   // diagnostico
  tecla(SDLK_RIGHT);   // teste
  assert(acaoProv == PR_P_ACAO_TESTE);
  tecla(SDLK_RETURN);
  assert(pluginsrota_teste_rodando() == 1);
  tecla(SDLK_RETURN);                     // busy: nao relanca nem alterna
  esperarTeste();
  assert(pluginsrota_teste_rodando() == 0);
  assert(testeCalls == 1 && !strcmp(testeIdVisto, "b"));
  assert(pluginsrota_teste_estado() == 1);
  assert(pluginsrota_status_classe() == 1);
  assert(strstr(pluginsrota_status(), "2"));
  // O diagnostico do teste so entra no ciclo com o resultado em cena ($3).
  tecla(SDLK_RIGHT); tecla(SDLK_RIGHT); tecla(SDLK_RIGHT);
  assert(pluginsrota_teste_diag_foco() == 0);
  tecla(SDLK_RETURN);
  assert(pluginsrota_teste_diag_foco() == 1);
  pluginsrota_desenhar(0);
  assert(clipLevel == 0);
  // Recusa (estado -1): status de erro, nenhum painel fica em cena.
  memset(&testeResp, 0, sizeof testeResp);
  testeResp.estado = -1; testeResp.nPassos = 1;
  snprintf(testeResp.passos[0], sizeof testeResp.passos[0],
           "JS scraper is unavailable on this TV runtime");
  tecla(SDLK_RIGHT); tecla(SDLK_RIGHT);
  assert(acaoProv == PR_P_ACAO_TESTE);
  tecla(SDLK_RETURN);
  esperarTeste();
  assert(pluginsrota_teste_estado() == -99);
  assert(pluginsrota_status_classe() == 2);
  assert(strstr(pluginsrota_status(), "Test failed"));

  // Remover: a confirmacao foca Nao; OK nao remove. Sim remove e avisa.
  for (int i = 0; i < 5; i++) tecla(SDLK_UP);
  assert(pluginsrota_foco() == 0);
  tecla(SDLK_DOWN); tecla(SDLK_DOWN); tecla(SDLK_DOWN);
  assert(pluginsrota_foco() == 3);
  tecla(SDLK_RIGHT); tecla(SDLK_RIGHT); tecla(SDLK_RIGHT);
  assert(pluginsrota_acao() == 3);
  tecla(SDLK_RETURN);
  assert(pluginsrota_confirmando());
  assert(pluginsrota_confirmar_foco() == 0);   // padrao oficial: Nao
  // Dialogo oficial (.plugins-confirm-*): painel de 720, botoes de 88
  // encostados a direita (padding 30). O stub de texto zera as larguras,
  // entao os botoes medem 48 aqui; a borda direita e a invariante.
  {
    int i, painel = -1, botoes = 0;
    float bordaDir = 0;
    gfxN = 0;
    pluginsrota_desenhar(0);
    for (i = 0; i < gfxN; i++) {
      if (painel < 0 && gfxReg[i].w == 720.0f) painel = i;
      else if (painel >= 0 && i > painel && gfxReg[i].h == 88.0f) {
        botoes++;
        bordaDir = gfxReg[i].x + gfxReg[i].w;
      }
    }
    assert(painel >= 0 && botoes >= 2);
    assert(bordaDir > gfxReg[painel].x + 720.0f - 30.5f &&
           bordaDir < gfxReg[painel].x + 720.0f - 29.5f);
  }
  tecla(SDLK_RETURN);
  assert(!pluginsrota_confirmando() && removeCalls == 0 && nRepos == 1);
  tecla(SDLK_RIGHT); tecla(SDLK_RIGHT); tecla(SDLK_RIGHT);
  tecla(SDLK_RETURN);
  assert(pluginsrota_confirmando());
  tecla(SDLK_AC_BACK);                        // Back fecha o dialog, nao a rota
  assert(!pluginsrota_confirmando() && !pluginsrota_quer_sair());
  tecla(SDLK_RIGHT); tecla(SDLK_RIGHT); tecla(SDLK_RIGHT);
  tecla(SDLK_RETURN);
  tecla(SDLK_RIGHT);                          // Sim
  assert(pluginsrota_confirmar_foco() == 1);
  tecla(SDLK_RETURN);
  assert(removeCalls == 1 && nRepos == 0);
  assert(pluginsrota_status_classe() == 1);
  assert(!strcmp(pluginsrota_status(), "Repositório removido"));
  assert(pluginsrota_paradas() == 3);

  // Back na rota sai (Router.back oficial).
  tecla(SDLK_AC_BACK);
  assert(pluginsrota_quer_sair() == 1);
  assert(pluginsrota_quer_sair() == 0);

  // Rotulos de tipo do repositorio (plugin_type_*).
  assert(!strcmp(pluginsrota_tipo_repo("NUVIO_JS"), "Nuvio JS · executável"));
  assert(!strcmp(pluginsrota_tipo_repo("CLOUDSTREAM_DEX"), "CloudStream DEX · apenas metadados"));
  assert(!strcmp(pluginsrota_tipo_repo("LEGACY_URL"), "Modelo de URL legado · apenas preservado"));
  assert(!strcmp(pluginsrota_tipo_repo("???"), "Tipo desconhecido · desativado"));

  // Runtime nao suportado: cartao de aviso, uma parada inerte, Back sai.
  montar(1);
  disp = 0;
  assert(pluginsrota_runtime() == 2);
  assert(pluginsrota_abrir());
  assert(pluginsrota_paradas() == 1);
  tecla(SDLK_RETURN);
  assert(addCalls == 0);
  pluginsrota_desenhar(0);
  assert(clipLevel == 0);
  tecla(SDLK_AC_BACK);
  assert(pluginsrota_quer_sair() == 1);

  printf("pluginsrota official: ok\n");
  return 0;
}
