// Real ctxmenu.c List Picker (T184) integration test, headless on Linux.
// Exercises OP_GERENCIAR_LISTAS through listpicker.c, salvos.c, contapend.c,
// catalogo.c, ajustes.c, and the session-scoped async Trakt worker boundary.
//
//   bash tests/listpicker_ctx.sh
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <SDL.h>

#include "../src/ctxmenu.c"
#include "../src/dados.h"

#ifdef NV_TPK_NUVIO_HOME

static int falhas;
static void ok(int cond, const char *msg) {
  if (!cond) { printf("  FALHOU: %s\n", msg); falhas++; }
}

void tirarremoto_executar(const char *imdb, const char *chave, int ocultar) {
  (void)imdb; (void)chave; (void)ocultar;
}

// Controlled Trakt & personal-list snapshot fakes via --wrap.
static int gTraktAtivo;
static int gIdioma = IDIOMA_EN;
static unsigned long long gTraktCred = 1;
static int gSnapN;
static LstMembroRetrato gSnap[LST_MAX];

static pthread_mutex_t gWrapMu = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t gWrapCv = PTHREAD_COND_INITIALIZER;
static int gWorkerBlock;
static int gWorkerEntered;
static int gWorkerRelease;
static int gWorkerRet = 1;
static int gApplyCalls;
static int gLastNdiffs;
static LstMembro gLastDiffs[LST_MAX];
static uint64_t gLastSessao;
static unsigned long long gLastCred;

static int gSimklAtivo;
static int gSimklNaLista;
static int gSimklRet = 1;
static int gSimklCalls;
static int gSimklLastAdd = -1;
static char gSimklLastImdb[32];

int __wrap_ajustes_idioma(void) { return gIdioma; }
int __wrap_trakt_ativo(void) { return gTraktAtivo; }
unsigned long long __wrap_trakt_credencial_geracao(void) { return gTraktCred; }
int __wrap_simkl_ativo(void) { return gSimklAtivo; }
int __wrap_simkl_na_plantowatch(const char *imdb) { (void)imdb; return gSimklNaLista; }
int __wrap_simkl_lista_tipo(const char *imdb, const char *tipo, int adicionar) {
  (void)tipo;
  gSimklCalls++;
  gSimklLastAdd = adicionar;
  snprintf(gSimklLastImdb, sizeof gSimklLastImdb, "%s", imdb ? imdb : "");
  return gSimklRet;
}

int __wrap_lst_membros_copiar(const char *imdb, LstMembroRetrato *out, int max) {
  int i, n;
  (void)imdb;
  if (!out || max < 0) return -1;
  n = gSnapN < max ? gSnapN : max;
  for (i = 0; i < n; i++) out[i] = gSnap[i];
  return n;
}

int __wrap_lst_membro_aplicar_escopo(const char *imdb, const char *tipo,
                                     const LstMembro *v, int n,
                                     uint64_t sessao, unsigned long long cred) {
  int i, ret;
  (void)imdb; (void)tipo;
  pthread_mutex_lock(&gWrapMu);
  gApplyCalls++;
  gLastNdiffs = n;
  gLastSessao = sessao;
  gLastCred = cred;
  for (i = 0; i < n && i < LST_MAX; i++) gLastDiffs[i] = v[i];
  gWorkerEntered = 1;
  pthread_cond_broadcast(&gWrapCv);
  while (gWorkerBlock && !gWorkerRelease)
    pthread_cond_wait(&gWrapCv, &gWrapMu);
  ret = gWorkerRet;
  pthread_mutex_unlock(&gWrapMu);
  return ret;
}

static void press(SDL_Keycode k) {
  SDL_Event e;
  memset(&e, 0, sizeof e);
  e.type = SDL_KEYDOWN;
  e.key.keysym.sym = k;
  ctx_evento(&e);
  e.type = SDL_KEYUP;
  ctx_evento(&e);
}

static int findOp(int acao) {
  for (int i = 0; i < nOps; i++) if (ops[i].acao == acao) return i;
  return -1;
}

static void openPicker(int idxItem) {
  SDL_Event up;
  ctx_abrir_cartaz_home(idxItem);
  memset(&up, 0, sizeof up);
  up.type = SDL_KEYUP;
  up.key.keysym.sym = SDLK_RETURN;
  ctx_evento(&up);
  foco = findOp(OP_GERENCIAR_LISTAS);
  aplicar();
}

static void waitWorkerDone(void) {
  for (int i = 0; i < 200; i++) {
    ctx_atualizar(0.016f, (Uint32)(i * 16));
    if (!lpSalvando) return;
    usleep(5000);
  }
}

static void seedSnap(long id, const char *titulo, int membro) {
  int i = gSnapN++;
  memset(&gSnap[i], 0, sizeof gSnap[i]);
  gSnap[i].lista.fonte = LST_TRAKT;
  gSnap[i].lista.traktId = id;
  snprintf(gSnap[i].lista.titulo, sizeof gSnap[i].lista.titulo, "%s", titulo);
  gSnap[i].membro = membro;
}

int main(void) {
  CatItem v[2];
  const char *dirDados = getenv("NUVIO_DADOS");
  if (!dirDados || !dirDados[0]) { printf("listpicker_ctx: sem NUVIO_DADOS\n"); return 2; }
  if (SDL_Init(SDL_INIT_TIMER) != 0) { printf("listpicker_ctx: SDL_Init falhou\n"); return 2; }
  dados_iniciar(dirDados);
  {
    char caminho[1024];
    FILE *f;
    snprintf(caminho, sizeof caminho, "%s/ajustes.txt", dirDados);
    f = fopen(caminho, "w");
    if (!f) { printf("listpicker_ctx: nao escreveu ajustes.txt\n"); return 2; }
    fputs("menuCartazLocal 1\n", f);
    fclose(f);
  }
  ajustes_dir(dirDados);
  ajustes_iniciar();
  salvos_iniciar();
  atividade_iniciar();

  memset(v, 0, sizeof v);
  snprintf(v[0].imdb, sizeof v[0].imdb, "tt0111161");
  snprintf(v[0].tipo, sizeof v[0].tipo, "movie");
  snprintf(v[0].titulo, sizeof v[0].titulo, "Film One");
  snprintf(v[1].imdb, sizeof v[1].imdb, "tt0903747");
  snprintf(v[1].tipo, sizeof v[1].tipo, "series");
  snprintf(v[1].titulo, sizeof v[1].titulo, "Series Two");
  cat_definir_tudo(v, 2, NULL, 0);

  // 1. Single source (local only): opens directly in list column, toggles exclusive
  //    status, persists to salvos.c and updates catalog mark on Save.
  gTraktAtivo = 0;
  ctx_abrir_cartaz_home(0);
  ok(findOp(OP_GERENCIAR_LISTAS) >= 0, "menu oferece Gerenciar listas");
  openPicker(0);
  ok(pagina == 3 && lpAtivo && lp.nsources == 1, "single source abre pagina 3");
  ok(lp.column == LP_LIST && lp.focus == 0, "single source foca primeira linha");
  press(SDLK_DOWN);   // Watching
  press(SDLK_RETURN); // select Watching
  ok(lp.entries[1].selected == 1, "Watching selecionado");
  press(SDLK_DOWN);   // On Hold
  press(SDLK_RETURN); // exclusive group switches to On Hold
  ok(lp.entries[1].selected == 0 && lp.entries[2].selected == 1, "status local exclusivo");
  press(SDLK_RIGHT);  // Save
  press(SDLK_RETURN); // submit
  ok(!ctx_aberto() && !lpAtivo, "Save local fecha o seletor");
  ok(salvos_status("tt0111161") == SALVOS_PAUSADO, "status local persistido");
  ok(cat_item(0)->naLista == 1, "catalogo marcado ao salvar status local");

  // Reopen and unselect -> removes from local library.
  openPicker(0);
  ok(lp.entries[2].initial == 1 && lp.entries[2].selected == 1, "reabre com On Hold marcado");
  press(SDLK_DOWN); press(SDLK_DOWN); press(SDLK_RETURN); // unselect On Hold
  press(SDLK_RIGHT); press(SDLK_RETURN); // Save
  ok(!ctx_aberto() && !salvos_tem("tt0111161"), "desmarcar status remove dos salvos");
  ok(cat_item(0)->naLista == 0, "catalogo desmarcado ao remover");

  // 2. Two sources (Trakt + local): Trakt highlighted first, summary, Back cancels.
  gTraktAtivo = 1;
  gTraktCred = 10;
  gSnapN = 0;
  seedSnap(101, "Horror", 1);
  seedSnap(102, "Comedy", 0);
  seedSnap(103, "LoadingList", -1);
  openPicker(0);
  ok(lp.nsources == 2 && lp.column == LP_SOURCE && lp.sources[lp.active] == LP_SRC_TRAKT,
     "duas fontes destacam Trakt primeiro");
  {
    char sum[128];
    ok(lp_summary(&lp, LP_SRC_TRAKT, sum, sizeof sum) == 1 && !strcmp(sum, "Horror"),
       "resumo Trakt mostra Horror");
  }

  // Attempting to select an incomplete Trakt list refuses save.
  press(SDLK_RIGHT);                   // enter Trakt list column (Horror)
  press(SDLK_DOWN); press(SDLK_DOWN);  // LoadingList (initial == -1)
  press(SDLK_RETURN);                  // toggle unknown list on
  press(SDLK_RIGHT); press(SDLK_RETURN); // Save
  ok(lpAtivo && lpErro && !gApplyCalls, "lista incompleta recusa gravacao");

  // Undo incomplete list, select Comedy, save with Trakt failure -> keeps picker open.
  press(SDLK_UP); press(SDLK_RETURN);  // undo LoadingList
  press(SDLK_UP); press(SDLK_RETURN);  // toggle Comedy on (diff: 102 0->1)
  press(SDLK_UP); press(SDLK_RETURN);  // toggle Horror off (diff: 101 1->0)
  pthread_mutex_lock(&gWrapMu);
  gWorkerBlock = 0; gWorkerEntered = 0; gWorkerRelease = 1; gWorkerRet = -1;
  pthread_mutex_unlock(&gWrapMu);
  press(SDLK_RIGHT); press(SDLK_RETURN); // Save
  ok(lpSalvando, "Save Trakt inicia worker assincrono");
  press(SDLK_RETURN); // duplicate Enter while saving must be ignored
  waitWorkerDone();
  ok(gApplyCalls == 1 && gLastNdiffs == 2 && gLastCred == 10, "worker recebeu 2 diffs com credencial capturada");
  ok(lpAtivo && lpErro, "falha HTTP mantem seletor aberto com erro");

  // Simulate partial remote commit (101 already removed in cache), retry sends ONLY 102.
  gSnap[0].membro = 0;
  lpAtualizarTraktIniciais();
  pthread_mutex_lock(&gWrapMu);
  gWorkerRet = 1;
  pthread_mutex_unlock(&gWrapMu);
  press(SDLK_RETURN); // retry Save (focus still on Save)
  waitWorkerDone();
  ok(gApplyCalls == 2 && gLastNdiffs == 1 && gLastDiffs[0].traktId == 102,
     "retry apos falha parcial envia apenas o diff pendente");
  ok(!ctx_aberto() && !lpAtivo, "retry confirmado fecha seletor");

  // 3. Credential changed before Save rejects BEFORE touching local status.
  gSnapN = 0;
  seedSnap(201, "SciFi", 0);
  openPicker(0);
  press(SDLK_RIGHT); press(SDLK_RETURN); // SciFi on
  press(SDLK_LEFT); press(SDLK_UP);      // switch to Local source
  press(SDLK_RIGHT); press(SDLK_RETURN); // Plan to Watch on
  gTraktCred = 99;                       // credential changed while open
  press(SDLK_RIGHT); press(SDLK_RETURN); // Save
  ok(lpAtivo && lpErro && !salvos_tem("tt0111161") && gApplyCalls == 2,
     "credencial alterada recusa antes de gravar local ou enviar Trakt");

  // 4. Mid-save session reset (ctx_abrir_sessao) discards stale worker completion.
  gTraktCred = 99;
  openPicker(0);
  press(SDLK_RIGHT); press(SDLK_RETURN); // SciFi on
  pthread_mutex_lock(&gWrapMu);
  gWorkerBlock = 1; gWorkerEntered = 0; gWorkerRelease = 0; gWorkerRet = 1;
  pthread_mutex_unlock(&gWrapMu);
  press(SDLK_RIGHT); press(SDLK_RETURN); // Save
  {
    int entered = 0;
    for (int i = 0; i < 400; i++) {
      pthread_mutex_lock(&gWrapMu);
      entered = gWorkerEntered;
      pthread_mutex_unlock(&gWrapMu);
      if (entered) break;
      usleep(5000);
    }
    ok(entered, "worker bloqueado iniciou");
  }
  ctx_abrir_sessao();
  pthread_mutex_lock(&gWrapMu);
  gWorkerRelease = 1;
  pthread_cond_broadcast(&gWrapCv);
  pthread_mutex_unlock(&gWrapMu);
  usleep(20000);
  ctx_atualizar(0.016f, 100);
  ok(!ctx_aberto() && !lpAtivo && !lpSalvando, "ctx_abrir_sessao descarta worker antigo com seguranca");

  // 5. RTL mode reverses End/Start keys.
  gIdioma = IDIOMA_AR;
  gSnapN = 0;
  seedSnap(301, "Drama", 0);
  openPicker(0);
  ok(lp.rtl == 1, "idioma arabe ativa modo RTL no seletor");
  press(SDLK_RIGHT); // ignored (start key in RTL)
  ok(lp.column == LP_SOURCE, "RTL: seta direita nao entra na lista");
  press(SDLK_LEFT);  // end key in RTL enters list column
  ok(lp.column == LP_LIST, "RTL: seta esquerda entra na lista");
  press(SDLK_RIGHT); // back to source
  ok(lp.column == LP_SOURCE, "RTL: seta direita volta para fonte");

  // 6. T184/T021: Simkl source appears, saves local status independently and
  //    passes only the Simkl watchlist toggle to simkl_lista_tipo().
  gIdioma = IDIOMA_EN;
  gTraktAtivo = 0;
  gSimklAtivo = 1;
  gSimklNaLista = 0;
  gSimklRet = 0;
  gSimklCalls = 0;
  gSimklLastAdd = -1;
  gSimklLastImdb[0] = 0;
  openPicker(1); // Series Two (tt0903747)
  ok(lp.nsources == 2 && lp.column == LP_SOURCE && lp.sources[lp.active] == LP_SRC_SIMKL,
     "Simkl conectado aparece destacado primeiro");
  ok(!strcmp(lpFonteNome(LP_SRC_SIMKL), "Simkl"), "nome da fonte Simkl");
  press(SDLK_RIGHT); press(SDLK_RETURN); // toggle Simkl Plan to Watch ON
  press(SDLK_LEFT); press(SDLK_UP);      // switch to Local source
  press(SDLK_RIGHT); press(SDLK_RETURN); // select Local Plan to Watch
  press(SDLK_RIGHT); press(SDLK_RETURN); // Save (Simkl returns 0 -> error)
  ok(lpAtivo && lpErro && gSimklCalls == 1 && gSimklLastAdd == 1 &&
     !strcmp(gSimklLastImdb, "tt0903747"),
     "falha no Simkl mantem seletor aberto e envia apenas a chave do provedor");
  ok(salvos_status("tt0903747") == SALVOS_PLANEJADO,
     "status local salvo de forma duravel mesmo quando Simkl recusa");
  gSimklRet = 1;
  press(SDLK_RETURN); // retry Save
  ok(!ctx_aberto() && !lpAtivo && gSimklCalls == 2 && gSimklLastAdd == 1,
     "retry confirmado no Simkl fecha seletor");

  printf(falhas ? "listpicker_ctx: %d falha(s)\n" : "listpicker_ctx: ok\n", falhas);
  return falhas ? 1 : 0;
}

#else
int main(void) { printf("listpicker_ctx: flag off, nada a testar\n"); return 0; }
#endif
