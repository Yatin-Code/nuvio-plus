// Offline reproduction and regression tests for Nuvio Plus 1.8.2 profile
// selection, PIN overlay, hold cancellation, editor isolation, and Continue
// Watching PIN isolation (src/perfilsel.c, NV_TPK_NUVIO_HOME + NV_PERFILSEL_TEST).
//
// Synthetic profiles only; no network, no SDL window, no real user data.
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "../src/perfilsel.c"

// --- Synthetic profile store & stubs ----------------------------------------
static Uint32 g_ticks = 100;
Uint32 SDL_GetTicks(void) { return g_ticks; }

static ContaPerfil g_perfis[CONTA_PERFIL_MAX];
static int g_nPerfis;
static int g_ativo = 1;
static int g_definirAtivoChamadas;
static int g_ultimoAtivoDefinido;
static int g_cwLigado = 1;
static int g_progChamadas;
static int g_progPerfilVisto[CONTA_PERFIL_MAX];
static int g_redefPinResp = 1;
static int g_remPinResp = 1;
static int g_criarResp = 1;
static int g_verifResp = 1;
static int g_verifIndice;
static int g_redefIndice;
static int g_remIndice;
static char g_verifPin[16];
static int g_tecladoAberto;
static SyncEstado g_syncEstado = SYNC_PRONTO;

const ContaPerfil *perfis_item(int i) {
  return (i >= 0 && i < g_nPerfis) ? &g_perfis[i] : NULL;
}
int perfis_n(void) { return g_nPerfis; }
int perfis_ativo(void) { return g_ativo; }
int perfis_sem_escolha(void) {
  if (g_nPerfis <= 0) return 1;
  if (g_nPerfis == 1) return !g_perfis[0].temPin;
  return 0;
}
int perfis_indice_sugerido(void) {
  for (int i = 0; i < g_nPerfis; i++)
    if (g_perfis[i].indice == g_ativo) return i;
  return 0;
}
PerfilAcao perfis_acao(int i) {
  if (i < 0 || i >= g_nPerfis) return PERFIL_ACAO_NADA;
  return g_perfis[i].temPin ? PERFIL_ACAO_PIN : PERFIL_ACAO_ENTRAR;
}
void perfis_definir_ativo(int indice) {
  g_ativo = indice;
  g_ultimoAtivoDefinido = indice;
  g_definirAtivoChamadas++;
}
uint64_t perfis_sessao_geracao(void) { return 1; }
int perfis_verificar_pin(int indice, const char *p) {
  g_verifIndice = indice;
  snprintf(g_verifPin, sizeof g_verifPin, "%s", p ? p : "");
  return g_verifResp;
}
int perfis_definir_pin(int indice, const char *p, const char *atual) {
  (void)p; (void)atual;
  g_redefIndice = indice;
  return g_redefPinResp;
}
int perfis_remover_pin(int indice, const char *atual) {
  (void)atual;
  g_remIndice = indice;
  return g_remPinResp;
}
int perfis_criar(const char *nome, uint64_t geracao) {
  (void)nome; (void)geracao;
  return g_criarResp;
}
int perfis_renomear(const char *nome, int indice, uint64_t geracao) {
  (void)nome; (void)indice; (void)geracao;
  return g_criarResp;
}

SyncEstado sync_estado(void) { return g_syncEstado; }
int ajustes_ps_continuar(void) { return g_cwLigado; }
int ajustes_ps_fundo(void) { return 0; }
int ajustes_animacoes_reduzidas(void) { return 1; }
void ajustes_acento(float *r, float *g, float *b) { *r = 1; *g = 1; *b = 1; }
unsigned cat_revisao(void) { return 1; }
int cat_n(void) { return 0; }
const CatItem *cat_item(int i) { (void)i; return NULL; }
void cachearte_limpar_referencias_grupo(int g) { (void)g; }
void tex_cache_marcar_larg(int g, const char *u, float l, int e, int d) {
  (void)g; (void)u; (void)l; (void)e; (void)d;
}
GLuint tex_obter_larg(const char *u, float l) { (void)u; (void)l; return 0; }
GLuint tex_obter_larg_qualquer(const char *u, float l) { (void)u; (void)l; return 0; }
float tex_aspecto(const char *u) { (void)u; return 1.0f; }
const char *tex_arquivo(const char *u) { (void)u; return NULL; }
void psparede_registrar(void) {}
void psestilos_iniciar(void) {}
void psestilos_atualizar(float dt, const PSCena *c, int m) { (void)dt; (void)c; (void)m; }
void perfilcont_registrar(void) {}
int perfilcont_de(const ContaPerfil *p, PerfilCont *saida) {
  if (!p || !saida) return 0;
  g_progChamadas++;
  if (p->indice > 0 && p->indice < CONTA_PERFIL_MAX) g_progPerfilVisto[p->indice]++;
  if (p->temPin) return 0;
  memset(saida, 0, sizeof *saida);
  snprintf(saida->titulo, sizeof saida->titulo, "Show-%d", p->indice);
  saida->progresso = 0.5f;
  saida->restanteMin = 20;
  return 1;
}
int teclado_aberto(void) { return g_tecladoAberto; }
void teclado_evento(const SDL_Event *e) { (void)e; }
void teclado_abrir_com(const char *t, const char *h, int m, const char *d, const char *i) {
  (void)t; (void)h; (void)m; (void)d; (void)i;
}
void teclado_atualizar(float dt, Uint32 a) { (void)dt; (void)a; }
int teclado_resultado(void) { return 0; }
const char *teclado_texto(void) { return ""; }
void teclado_esquecer(void) {}
void teclado_desenhar(Uint32 a) { (void)a; }
const char *i18n(const char *s) { return s; }

static void setup_three_profiles(void) {
  memset(g_perfis, 0, sizeof g_perfis);
  g_nPerfis = 3;
  g_perfis[0].indice = 1; strcpy(g_perfis[0].nome, "Alice"); g_perfis[0].primario = 1; g_perfis[0].temPin = 0;
  strcpy(g_perfis[0].corHex, "#1E88E5");
  g_perfis[1].indice = 2; strcpy(g_perfis[1].nome, "Bob"); g_perfis[1].temPin = 1;
  strcpy(g_perfis[1].corHex, "#E53935");
  g_perfis[2].indice = 3; strcpy(g_perfis[2].nome, "Carol"); g_perfis[2].temPin = 0;
  strcpy(g_perfis[2].corHex, "#43A047");
  g_ativo = 1;
  g_definirAtivoChamadas = 0;
  g_ultimoAtivoDefinido = 0;
  g_cwLigado = 1;
  g_progChamadas = 0;
  memset(g_progPerfilVisto, 0, sizeof g_progPerfilVisto);
  g_redefPinResp = 1;
  g_remPinResp = 1;
  g_criarResp = 1;
  g_verifResp = 1;
  g_verifIndice = g_redefIndice = g_remIndice = 0;
  g_verifPin[0] = 0;
  g_syncEstado = SYNC_PRONTO;
  perfilsel_iniciar();
}

static void swap_slots_1_and_2(void) {
  ContaPerfil tmp = g_perfis[1];
  g_perfis[1] = g_perfis[2];
  g_perfis[2] = tmp;
}

static int mem_all_zero(const char *buf, size_t n) {
  for (size_t i = 0; i < n; i++)
    if (buf[i] != 0) return 0;
  return 1;
}

int main(void) {
  int fails = 0;
#define CHECK(cond, msg) do { \
  if (!(cond)) { printf("FAIL: %s\n", msg); fails++; } \
  else { printf("PASS: %s\n", msg); } \
} while (0)

  // 1. Options dialog Edit/Change PIN/Remove PIN after profile list reorder.
  setup_three_profiles();
  cloneOpcoesAbrir(1); // Bob (indice=2, locked)
  swap_slots_1_and_2(); // slot 1 is now Carol (indice=3, unlocked), Bob is slot 2
  cloneOpcoesEditar();
  CHECK(cloneEditorAberto && cloneEditorIndice == 2 && cloneEditorSlot == 2,
        "options Edit targets Bob (id=2) after list reorder");

  setup_three_profiles();
  cloneOpcoesAbrir(1); // Bob (indice=2, locked)
  swap_slots_1_and_2(); // slot 1 is now Carol (indice=3, unlocked), Bob is slot 2
  cloneOpcoesDefinir();
  CHECK(pinDe == 2 && pinMudar == 1 && pinSetEtapa == 0,
        "options Change PIN targets Bob (id=2, verify-change) after reorder");

  setup_three_profiles();
  cloneOpcoesAbrir(1); // Bob (indice=2, locked)
  swap_slots_1_and_2(); // slot 1 is now Carol (indice=3, unlocked), Bob is slot 2
  cloneOpcoesRemover();
  CHECK(pinDe == 2 && pinRemover == 1,
        "options Remove PIN targets Bob (id=2) after reorder");

  // Options dialog when target profile vanished during open: must NOT act on Carol.
  setup_three_profiles();
  cloneOpcoesAbrir(1); // Bob (indice=2)
  g_perfis[1] = g_perfis[2]; g_nPerfis = 2; // slot 1 is now Carol (id=3), Bob gone
  cloneOpcoesDefinir();
  CHECK(pinDe == -1, "options Change PIN does not target wrong profile if target vanished");

  setup_three_profiles();
  cloneOpcoesAbrir(1);
  g_perfis[1] = g_perfis[2]; g_nPerfis = 2;
  cloneOpcoesRemover();
  CHECK(pinDe == -1, "options Remove PIN does not target wrong profile if target vanished");

  // A refresh can also land after the dialog opens but before submission.
  setup_three_profiles();
  escolher(1);
  swap_slots_1_and_2();
  strcpy(pin, "1234");
  pinVerificar();
  for (int j = 0; j < 500 && !atomic_load(&resultadoPin); j++) usleep(1000);
  CHECK(atomic_load(&resultadoPin) == 1 && g_verifIndice == 2,
        "verification targets the open profile after reorder");

  setup_three_profiles();
  cloneOpcoesAbrir(2);
  cloneOpcoesDefinir();
  swap_slots_1_and_2();
  strcpy(pin, "1234");
  pinGravar();
  for (int j = 0; j < 500 && !atomic_load(&resultadoPin); j++) usleep(1000);
  CHECK(atomic_load(&resultadoPin) == 1 && g_redefIndice == 3,
        "save targets the open profile after reorder");

  setup_three_profiles();
  cloneOpcoesAbrir(1);
  cloneOpcoesRemover();
  g_perfis[1] = g_perfis[2]; g_nPerfis = 2;
  strcpy(pin, "1234");
  pinTirar();
  CHECK(pinRede && !pinGravando, "no removal starts if the open profile vanished");

  // 2. Unlock verification completion after profile list reorder.
  setup_three_profiles();
  escolher(1); // Bob (slot 1, indice=2, locked)
  assert(pinDe == 1);
  swap_slots_1_and_2(); // slot 1 is now Carol (indice=3)!
  verificando = 1;
  atomic_store(&resultadoPin, 1); // Bob's PIN succeeded
  perfilsel_atualizar(1.0f / 60.0f, 1000);
  CHECK(g_definirAtivoChamadas == 1 && g_ultimoAtivoDefinido == 2,
        "PIN unlock activates Bob (id=2), never Carol (id=3), after reorder");

  // Unlock verification when target profile vanished in flight: must NOT unlock anyone.
  setup_three_profiles();
  escolher(1); // Bob (id=2)
  g_perfis[1] = g_perfis[2]; g_nPerfis = 2; // Bob gone, slot 1 is Carol (id=3)
  verificando = 1;
  atomic_store(&resultadoPin, 1);
  perfilsel_atualizar(1.0f / 60.0f, 1016);
  CHECK(g_definirAtivoChamadas == 0 && !concluido,
        "PIN unlock refuses to activate another profile when target vanished");

  // 3. Cancelled Set/Remove PIN late toast uses profile_index, not stale slot.
  setup_three_profiles();
  cloneOpcoesAbrir(1); // Bob (id=2)
  cloneOpcoesRemover();
  strcpy(pin, "1234");
  pinGravando = 1;
  {
    unsigned g = atomic_load(&pinGeracao);
    PinTarefa *t = malloc(sizeof *t);
    assert(t);
    t->geracao = g; t->slot = pinDe; t->indice = 2;
    snprintf(t->valor, sizeof t->valor, "1234");
    t->pinAtual[0] = 0;
    eventoPin(SDLK_ESCAPE); // Back cancels while RPC runs
    swap_slots_1_and_2();   // slot 1 is now Carol, Bob is slot 2
    g_remPinResp = 1;
    fioRemover(t);
    perfilsel_atualizar(1.0f / 60.0f, 2000);
    CHECK(strstr(pinAvisoOk, "Bob") != NULL && strstr(pinAvisoOk, "Carol") == NULL,
          "late remove toast names Bob (not Carol) after reorder");
  }

  // 4. Long-press hold cancellation on navigation / overlay (T070 parity).
  setup_three_profiles();
  foco = 0;
  {
    SDL_Event ev;
    memset(&ev, 0, sizeof ev);
    ev.type = SDL_KEYDOWN; ev.key.keysym.sym = SDLK_RETURN; ev.key.repeat = 0;
    perfilsel_evento(&ev); // arms hold on Alice (slot 0)
    ev.key.keysym.sym = SDLK_RIGHT;
    perfilsel_evento(&ev); // moves focus to Bob (slot 1)
    CHECK(foco == 1 && psOkDesde == 0,
          "moving focus Right cancels pending long-Enter hold");
    ev.type = SDL_KEYUP; ev.key.keysym.sym = SDLK_RETURN;
    perfilsel_evento(&ev);
    CHECK(pinDe == -1 && !cloneOpcoesAberto && !concluido,
          "releasing Enter after moving focus does not activate Bob");
  }

  // 5. Editor error isolation between Create and Edit sessions.
  setup_three_profiles();
  cloneEditorCriarAbrir();
  snprintf(cloneEditorErro, sizeof cloneEditorErro, "Could not create the profile. Try again.");
  cloneEditorFechar();
  cloneEditorAbrir(0);
  CHECK(cloneEditorErro[0] == 0,
        "opening Edit clears stale error from previous Create session");
  cloneEditorFechar();
  cloneEditorCriarAbrir();
  CHECK(cloneEditorErro[0] == 0,
        "reopening Create clears stale error from previous Create session");

  // 6. Continue Watching card isolation when a profile becomes PIN-locked (same count).
  setup_three_profiles();
  g_perfis[1].temPin = 0; // Alice, Bob, Carol all unlocked (n=3)
  contN = -1;
  contAtualizar();
  CHECK(contCard[1].tem == 1 && strstr(contCard[1].c.titulo, "Show-2") != NULL,
        "unlocked Bob gets Continue Watching card");
  g_perfis[1].temPin = 1; // Bob becomes PIN-locked, n is STILL 3!
  contAtualizar();
  CHECK(contCard[1].tem == 0,
        "Continue Watching card hidden immediately when Bob becomes PIN-locked");

  // 7. On-screen Delete clears error flags; PIN buffers fully wiped on close.
  setup_three_profiles();
  escolher(1);
  strcpy(pin, "12");
  pinErrado = 1; pinRede = 1;
  pinFoco = PS_PIN_APAGAR;
  eventoPin(SDLK_RETURN);
  CHECK(strcmp(pin, "1") == 0 && pinErrado == 0 && pinRede == 0,
        "on-screen delete key clears pinErrado and pinRede");

  strcpy(pin, "4321");
  strcpy(pinRascunho, "4321");
  strcpy(pinAtualTela, "9876");
  eventoPin(SDLK_ESCAPE);
  CHECK(mem_all_zero(pin, sizeof pin) &&
        mem_all_zero(pinRascunho, sizeof pinRascunho) &&
        mem_all_zero(pinAtualTela, sizeof pinAtualTela),
        "closing PIN overlay zeroes pin, pinRascunho, and pinAtualTela completely");

  // 8. T067 copy-source D-pad focus helper parity.
  {
    Clone01EditorLayout withCopy = { 1, 0, 0, 1, 0, 0, 4, 3, 0, -1 };
    Clone01EditorLayout noCopy   = { 0, 0, 0, 1, 0, 0, 4, 3, 0, -1 };
    Clone01EditorFocus f, out;
    f = clone01EditorFocus(CLONE01_EDITOR_NAME, 0);
    CHECK(clone01EditorMove(withCopy, f, SDLK_DOWN, &out) &&
          out.kind == CLONE01_EDITOR_COPY,
          "T067: NAME Down -> COPY when hasCopy=1");
    f = out;
    CHECK(clone01EditorMove(withCopy, f, SDLK_DOWN, &out) &&
          out.kind == CLONE01_EDITOR_CANCEL,
          "T067: COPY Down -> CANCEL");
    CHECK(clone01EditorMove(withCopy, out, SDLK_UP, &f) &&
          f.kind == CLONE01_EDITOR_COPY,
          "T067: CANCEL Up -> COPY");
    CHECK(clone01EditorMove(withCopy, f, SDLK_UP, &out) &&
          out.kind == CLONE01_EDITOR_NAME,
          "T067: COPY Up -> NAME");
    CHECK(clone01EditorMove(withCopy, f, SDLK_LEFT, &out) &&
          out.kind == CLONE01_EDITOR_NAME,
          "T067: COPY Left -> NAME");
    CHECK(clone01EditorMove(withCopy, f, SDLK_RIGHT, &out) &&
          out.kind == CLONE01_EDITOR_CATEGORY && out.index == 0,
          "T067: COPY Right -> CATEGORY:0");
    f = clone01EditorFocus(CLONE01_EDITOR_NAME, 0);
    CHECK(clone01EditorMove(noCopy, f, SDLK_DOWN, &out) &&
          out.kind == CLONE01_EDITOR_CANCEL,
          "T067: NAME Down -> CANCEL when hasCopy=0");
    CHECK(clone01EditorMove(noCopy, out, SDLK_UP, &f) &&
          f.kind == CLONE01_EDITOR_NAME,
          "T067: CANCEL Up -> NAME when hasCopy=0");
  }

  printf("profile182_test: %d failure(s)\n", fails);
  return fails ? 1 : 0;
}
