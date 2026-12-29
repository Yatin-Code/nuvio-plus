// Tests for T021: libraryStatusRules, watchProgress thresholds, content-type
// matching in saved-status updates/merges, disk rollback, and listpicker groups.
#include "listpicker.h"
#include "salvos.h"
#include "ajustes.h"
#include "dados.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char memSalvos[65536];
static int temSalvos;
static int gravaFalha;
static int filaChamadas;
static int filaFalha;

int ajustes_fonte_biblioteca(void) { return AJ_SALVOS_LOCAL; }
int cat_n(void) { return 0; }
const CatItem *cat_item(int i) { (void)i; return NULL; }
int cat_indice_por_imdb(const char *id) { (void)id; return -1; }
void cat_definir_na_lista(int i, int v) { (void)i; (void)v; }

char *dados_ler(const char *nome) {
  if (!nome || strcmp(nome, "salvos-p1.txt") || !temSalvos) return NULL;
  return strdup(memSalvos);
}
int dados_gravar(const char *nome, const char *txt) {
  if (gravaFalha) return 0;
  if (nome && !strcmp(nome, "salvos-p1.txt") && txt) {
    snprintf(memSalvos, sizeof memSalvos, "%s", txt);
    temSalvos = 1;
  }
  return 1;
}
int dados_apagar(const char *nome) {
  if (nome && !strcmp(nome, "salvos-p1.txt")) { memSalvos[0] = 0; temSalvos = 0; return 1; }
  return 0;
}

static int mock_registrar(const SalvoItem *item) {
  (void)item;
  filaChamadas++;
  return filaFalha ? -1 : 0;
}

static CatItem make_item(const char *id, const char *tipo, const char *titulo) {
  CatItem ci;
  memset(&ci, 0, sizeof ci);
  snprintf(ci.imdb, sizeof ci.imdb, "%s", id);
  snprintf(ci.tipo, sizeof ci.tipo, "%s", tipo);
  snprintf(ci.titulo, sizeof ci.titulo, "%s", titulo);
  return ci;
}

int main(void) {
  // 1. Pure rule checks mirroring libraryStatusRules.test.mjs
  {
    long long ms = 0;
    LibStatusAtividade movieDone = { 20, 0, 0 };
    LibStatusAtividade movieProg = { 0, 30, 0 };
    LibStatusAtividade seriesProg = { 0, 30, 0 };
    LibStatusAtividade seriesDone = { 50, 0, 1 };
    LibStatusAtividade empty = { 0, 0, 0 };

    assert(libstatus_auto_mudar("movie", SALVOS_PLANEJADO, 10, &movieDone, &ms) == SALVOS_CONCLUIDO && ms == 20);
    assert(libstatus_auto_mudar("movie", SALVOS_PLANEJADO, 10, &movieProg, &ms) == 0);
    assert(libstatus_auto_mudar("series", SALVOS_PLANEJADO, 10, &seriesProg, &ms) == SALVOS_ASSISTINDO && ms == 30);
    assert(libstatus_auto_mudar("anime", SALVOS_PLANEJADO, 10, &seriesProg, &ms) == SALVOS_ASSISTINDO && ms == 30);
    assert(libstatus_auto_mudar("tvshow", SALVOS_ASSISTINDO, 50, &seriesDone, &ms) == SALVOS_CONCLUIDO && ms == 51);
    // Manual status newer than activity is never overridden.
    assert(libstatus_auto_mudar("series", SALVOS_PAUSADO, 100, &seriesProg, &ms) == 0);
    // Equal timestamp without watching->completed does not flip.
    assert(libstatus_auto_mudar("series", SALVOS_PAUSADO, 30, &seriesProg, &ms) == 0);
    // Initial status from history else plantowatch.
    assert(libstatus_status_inicial("movie", &movieDone) == SALVOS_CONCLUIDO);
    assert(libstatus_status_inicial("movie", &empty) == SALVOS_PLANEJADO);
    assert(libstatus_status_inicial("series", &seriesDone) == SALVOS_CONCLUIDO);
    assert(libstatus_status_inicial("series", &seriesProg) == SALVOS_ASSISTINDO);
    // Unknown content type produces no transition.
    assert(libstatus_auto_mudar("channel", SALVOS_PLANEJADO, 0, &movieDone, &ms) == 0);
    // Boundary: LLONG_MAX tie-break cannot overflow.
    {
      LibStatusAtividade maxAt = { LLONG_MAX, 0, 1 };
      assert(libstatus_auto_mudar("series", SALVOS_ASSISTINDO, LLONG_MAX, &maxAt, &ms) == 0);
    }
  }

  // 2. watchProgress threshold parity (90% default, 80% MDBList, provider playback never completes)
  {
    int done = 0, prog = 0;
    libstatus_prog_classificar(95, 100, 0, 0, 0, &done, &prog);
    assert(done == 1 && prog == 0);
    libstatus_prog_classificar(89, 100, 0, 0, 0, &done, &prog);
    assert(done == 0 && prog == 1);
    libstatus_prog_classificar(80, 100, 0, 0, 1, &done, &prog);
    assert(done == 1 && prog == 0);
    libstatus_prog_classificar(99, 100, 0, 1, 0, &done, &prog);
    assert(done == 0 && prog == 1);
    libstatus_prog_classificar(0, 0, 0, 0, 0, &done, &prog);
    assert(done == 0 && prog == 0);
    libstatus_prog_classificar(0, 0, 92, 0, 0, &done, &prog);
    assert(done == 1 && prog == 0);
  }

  // 3. salvos_status_aplicar_auto_conta + salvos_status_mesclar content-type matching
  {
    CatItem movie = make_item("tt100", "movie", "Film");
    CatItem series = make_item("tt200", "series", "Show");
    LibStatusAtividade watchAct = { 0, 50, 0 };
    LibStatusAtividade doneAct = { 80, 0, 1 };
    SalvoStatusRemoto rem;

    salvos_esquecer(); salvos_perfil(1);
    salvos_status_ao_registrar(mock_registrar);
    assert(salvos_status_salvar_conta(&movie, SALVOS_PLANEJADO, 10, "u-1") == 1);
    assert(salvos_status_salvar_conta(&series, SALVOS_PLANEJADO, 10, "u-1") == 1);

    // Mismatched contentType MUST NOT mutate the movie or series row.
    rem = (SalvoStatusRemoto){ "tt100", SALVOS_ASSISTINDO, 60, 0, "series" };
    assert(salvos_status_mesclar(&rem, 1, "u-1") == 0);
    assert(salvos_status("tt100") == SALVOS_PLANEJADO);
    assert(salvos_status_aplicar_auto_conta("tt100", "series", &doneAct, "u-1") == 0);
    assert(salvos_status("tt100") == SALVOS_PLANEJADO);
    // Empty tipo rejected by strict auto helper.
    assert(salvos_status_aplicar_auto_conta("tt200", "", &watchAct, "u-1") == 0);
    assert(salvos_status("tt200") == SALVOS_PLANEJADO);

    // Matching tipo transitions series to watching, then completed (tie-break 81).
    assert(salvos_status_aplicar_auto_conta("tt200", "series", &watchAct, "u-1") == 1);
    assert(salvos_status("tt200") == SALVOS_ASSISTINDO);
    assert(salvos_item(1)->statusMs == 50);

    // Disk failure rolls back auto transition cleanly.
    gravaFalha = 1;
    assert(salvos_status_aplicar_auto_conta("tt200", "series", &doneAct, "u-1") == -1);
    assert(salvos_status("tt200") == SALVOS_ASSISTINDO);
    gravaFalha = 0;

    // Matching remote series status applies; reload preserves.
    rem = (SalvoStatusRemoto){ "tt200", SALVOS_CONCLUIDO, 80, 0, "series" };
    assert(salvos_status_mesclar(&rem, 1, "u-1") == 1);
    assert(salvos_status("tt200") == SALVOS_CONCLUIDO);
    salvos_perfil(2); salvos_perfil(1);
    assert(salvos_status("tt200") == SALVOS_CONCLUIDO);

    // Journal failure keeps pending bound to u-1; another account cannot override.
    filaFalha = 1;
    assert(salvos_status_aplicar_auto_conta("tt100", "movie", &doneAct, "u-1") == -1);
    assert(salvos_status("tt100") == SALVOS_CONCLUIDO && salvos_item(0)->statusPendente == 1);
    assert(salvos_status_definir_conta("tt100", SALVOS_PAUSADO, 90, "u-2") == -1);
    filaFalha = 0;
    assert(salvos_status_reenviar("u-1") == 1);

    // Equal-timestamp tie-break: watching@100 + fully-watched@100 -> completed@101.
    {
      CatItem s2 = make_item("tt300", "series", "Tie");
      LibStatusAtividade tieDone = { 100, 0, 1 };
      assert(salvos_status_salvar_conta(&s2, SALVOS_ASSISTINDO, 100, "u-1") == 1);
      assert(salvos_status_aplicar_auto_conta("tt300", "series", &tieDone, "u-1") == 1);
      assert(salvos_status("tt300") == SALVOS_CONCLUIDO && salvos_item(2)->statusMs == 101);
    }
    salvos_status_ao_registrar(NULL);
    salvos_esquecer();
  }

  // 4. ListPicker exclusive group isolation: local status clears local siblings only.
  {
    ListPicker lp;
    LPEntry entries[3] = {
      { 0, 1, 1, 1, 1, "Watching" },
      { 0, 1, 0, 0, 2, "Completed" },
      { 2, 2, 1, 1, 3, "Simkl Watching" }
    };
    assert(lp_init(&lp, entries, 3, 0, 5) == 1);
    // Active source starts on connected provider (2). Switch to local (0) and toggle Completed.
    assert(lp_key(&lp, LP_UP) == LP_NO_ACTION);
    assert(lp_key(&lp, LP_ENTER) == LP_NO_ACTION);
    assert(lp_key(&lp, LP_DOWN) == LP_NO_ACTION);
    assert(lp_key(&lp, LP_ENTER) == LP_TOGGLED);
    assert(lp.entries[0].selected == 0);
    assert(lp.entries[1].selected == 1);
    assert(lp.entries[2].selected == 1);
  }

  puts("libstatus_auto: PASS");
  return 0;
}
