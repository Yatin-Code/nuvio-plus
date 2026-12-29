// Offline integration of saved-status persistence and the real account journal.
#define main librarystatus_fixture_main
#include "librarystatus.c"
#undef main
#include "salvos.h"
#include "ajustes.h"
#include "contalib.h"

int ajustes_fonte_biblioteca(void) { return AJ_SALVOS_LOCAL; }
int cat_n(void) { return 0; }
const CatItem *cat_item(int i) { (void)i; return NULL; }
int cat_indice_por_imdb(const char *id) { (void)id; return -1; }
void cat_definir_na_lista(int i, int v) { (void)i; (void)v; }
const char *i18n(const char *s) { return s; }

static int pull_merge(const char *json) {
  SalvoStatusRemoto status[4];
  int n = contalib_ler_biblioteca(json);
  assert(n >= 0 && n <= 4);
  for (int i = 0; i < n; i++) {
    const ContaLibItem *row = contalib_item(i);
    status[i] = (SalvoStatusRemoto){row->id, row->status, row->statusMs,
                                   contapend_lista_pendente(row->id)};
  }
  return salvos_status_mesclar(status, n, sessao_usuario());
}

static int aoDefinirChamadas, aoDefinirUltimoSalvo;
static void on_definir(const CatItem *ci, int salvo) {
  (void)ci;
  aoDefinirChamadas++;
  aoDefinirUltimoSalvo = salvo;
}

static int queue_status(const SalvoItem *item) {
  if (!sessao_logada() || strcmp(item->statusDono, sessao_usuario())) return -1;
  return contapend_lista_status_escopo(item->id, item->tipo, item->titulo, item->poster,
                               item->status, item->statusMs, item->statusDono, salvos_perfil_atual());
}
int main(void) {
  CatItem item;
  memset(&item, 0, sizeof item);
  snprintf(item.imdb, sizeof item.imdb, "tt0111161");
  snprintf(item.tipo, sizeof item.tipo, "movie");
  snprintf(item.titulo, sizeof item.titulo, "Filme");
  contapend_relogio(relogio); contapend_sem_fio(1);
  zerar(); salvos_esquecer(); salvos_perfil(1);
  salvos_status_ao_registrar(queue_status);
  salvos_ao_definir(on_definir);
  assert(salvos_definir(&item, 1) == 1);
  discoFalhaPrefixo = "conta-pend-"; discoFalha = 1;
  assert(salvos_status_definir_conta(item.imdb, SALVOS_CONCLUIDO, 200, "u-123") == -1);
  assert(salvos_item(0)->statusPendente && salvos_status(item.imdb) == SALVOS_CONCLUIDO);
  assert(pull_merge("[{\"content_id\":\"tt0111161\",\"content_type\":\"movie\",\"status\":\"hold\",\"status_updated_at\":100}]") == 0);
  assert(salvos_status(item.imdb) == SALVOS_CONCLUIDO);
  discoFalha = 0; salvos_perfil(2); salvos_perfil(1); contapend_esquecer();
  assert(salvos_item(0)->statusPendente);
  assert(contapend_lista_status_escopo(item.imdb, item.tipo, item.titulo, "", SALVOS_CONCLUIDO, 200, "other-user", 1) == -1);
  assert(contapend_lista_status_escopo(item.imdb, item.tipo, item.titulo, "", SALVOS_CONCLUIDO, 200, "u-123", 2) == -1);
  travaSessaoFalha = 1;
  assert(contapend_lista_status_escopo(item.imdb, item.tipo, item.titulo, "", SALVOS_CONCLUIDO, 200, "u-123", 1) == -1);
  travaSessaoFalha = 0;
  logada = 0;
  assert(contapend_lista_status(item.imdb, item.tipo, item.titulo, "", SALVOS_CONCLUIDO, 200) == -1);
  logada = 1;
  assert(salvos_status_reenviar("other-user") == 0 && contapend_pendentes() == 0);
  semeia(0, "{\"content_id\":\"tt0111161\",\"content_type\":\"movie\",\"status\":\"plantowatch\",\"status_updated_at\":100,\"added_at\":1}");
  assert(salvos_status_reenviar("u-123") == 1 && contapend_pendentes() == 1);
  assert(contapend_lista_pendente(item.imdb) == 1);
  assert(salvos_item(0)->statusMs == 200);
  assert(pull_merge("[{\"content_id\":\"tt0111161\",\"content_type\":\"movie\",\"status\":\"hold\",\"status_updated_at\":100}]") == 0);
  assert(contapend_enviar() == 1 && contapend_pendentes() == 0);
  conferir("tt0111161", "\"completed\"", "200");
  salvos_perfil(2); salvos_perfil(1);
  assert(salvos_status(item.imdb) == SALVOS_CONCLUIDO && !salvos_item(0)->statusPendente);
  assert(pull_merge("[{\"content_id\":\"tt0111161\",\"content_type\":\"movie\",\"status\":\"hold\",\"status_updated_at\":100}]") == 1);
  assert(salvos_status(item.imdb) == SALVOS_PAUSADO);

  // salvos_status_salvar_conta: atomic insert/remove with rollback and owner guard.
  {
    CatItem item2;
    int callsBefore;
    memset(&item2, 0, sizeof item2);
    snprintf(item2.imdb, sizeof item2.imdb, "tt0903747");
    snprintf(item2.tipo, sizeof item2.tipo, "series");
    snprintf(item2.titulo, sizeof item2.titulo, "Serie");
    // Disk failure on salvos-p during insert rolls back completely.
    discoFalhaPrefixo = "salvos-p"; discoFalha = 1;
    assert(salvos_status_salvar_conta(&item2, SALVOS_ASSISTINDO, 300, "u-123") == -1);
    assert(salvos_n() == 1 && !salvos_tem(item2.imdb));
    // Journal failure during insert persists pending on disk.
    discoFalhaPrefixo = "conta-pend-"; discoFalha = 1;
    assert(salvos_status_salvar_conta(&item2, SALVOS_ASSISTINDO, 300, "u-123") == -1);
    assert(salvos_n() == 2 && salvos_status(item2.imdb) == SALVOS_ASSISTINDO);
    assert(salvos_item(1)->statusPendente && !strcmp(salvos_item(1)->statusDono, "u-123"));
    // Another account cannot remove an item with pending status owned by u-123.
    discoFalha = 0;
    callsBefore = aoDefinirChamadas;
    assert(salvos_status_salvar_conta(&item2, 0, 400, "other-user") == -1);
    assert(salvos_tem(item2.imdb) && aoDefinirChamadas == callsBefore);
    // Retry queues pending item into journal.
    assert(salvos_status_reenviar("u-123") == 1 && !salvos_item(1)->statusPendente);
    // Disk failure during removal rolls back and does NOT call aoDefinir.
    discoFalhaPrefixo = "salvos-p"; discoFalha = 1;
    assert(salvos_status_salvar_conta(&item2, 0, 400, "u-123") == -1);
    assert(salvos_tem(item2.imdb) && aoDefinirChamadas == callsBefore);
    // Successful removal persists and calls aoDefinir(0) once.
    discoFalha = 0;
    assert(salvos_status_salvar_conta(&item2, 0, 400, "u-123") == 1);
    assert(!salvos_tem(item2.imdb) && aoDefinirChamadas == callsBefore + 1 && aoDefinirUltimoSalvo == 0);
    // Removing an already-absent item is a no-op.
    assert(salvos_status_salvar_conta(&item2, 0, 500, "u-123") == 0);
  }
  salvos_ao_definir(NULL);
  contalib_esquecer(); salvos_status_ao_registrar(NULL); salvos_esquecer(); zerar();
  puts("statuspipeline: PASS");
  return 0;
}
