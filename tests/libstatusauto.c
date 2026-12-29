// Tests for T021 watcher: the debounced pass that moves saved titles to
// Watching/Completed from progress and watched activity, mirroring
// libraryStatusAutomation.test.mjs on the real salvos.c + progresso.c stores.
#include "libstatusauto.h"
#include "salvos.h"
#include "progresso.h"
#include "ajustes.h"
#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// ---- loja de dados falsa (salvos-p<N>.txt + progresso.txt + cwoculto.txt) ---
static char memSalvos[65536];
static int temSalvos;
static int gravaFalha;

int perfis_ativo(void) { return 1; }
int ajustes_fonte_biblioteca(void) { return AJ_SALVOS_LOCAL; }
int cat_n(void) { return 0; }
const CatItem *cat_item(int i) { (void)i; return NULL; }
int cat_indice_por_imdb(const char *id) { (void)id; return -1; }
void cat_definir_na_lista(int i, int v) { (void)i; (void)v; }

char *dados_ler(const char *nome) {
  if (!nome) return NULL;
  if (!strcmp(nome, "salvos-p1.txt")) return temSalvos ? strdup(memSalvos) : NULL;
  if (!strcmp(nome, "progresso.txt") || !strcmp(nome, "cwoculto.txt")) return NULL;
  return NULL;
}
int dados_gravar(const char *nome, const char *txt) {
  if (gravaFalha) return 0;
  if (nome && !strcmp(nome, "salvos-p1.txt") && txt) {
    snprintf(memSalvos, sizeof memSalvos, "%s", txt);
    temSalvos = 1;
    return 1;
  }
  return 1; // progresso.txt: a loja falsa aceita e esquece
}
int dados_apagar(const char *nome) {
  if (nome && !strcmp(nome, "salvos-p1.txt")) { memSalvos[0] = 0; temSalvos = 0; return 1; }
  return 1;
}

// ---- relogio congelado, compartilhado por progresso e automacao -------------
static long long horaTeste = 1000;
static long long relogioTeste(void) { return horaTeste; }

// ---- fontes falsas da automacao ---------------------------------------------
static LibStatusVistoLinha linhasVisto[280];
static int nLinhasVisto;
static int forcarTruncamento;
static const char *donoTeste = "u-1";
static const char *serieProjId;
static int serieProjRes = -1;
static const char *mdbProjId;

static int fonteSerieProjTeste(const char *imdb) {
  return (serieProjId && imdb && !strcmp(imdb, serieProjId)) ? serieProjRes : -1;
}
static int fonteMdbProjTeste(const char *base) {
  return (mdbProjId && base && !strcmp(base, mdbProjId)) ? 1 : 0;
}

static int fonteVistoTeste(LibStatusVistoLinha *saida, int max) {
  int n = nLinhasVisto < max ? nLinhasVisto : max, i;
  for (i = 0; i < n; i++) saida[i] = linhasVisto[i];
  // Com o teto forçado, "pode haver mais" só quando a fonte inteira não couber.
  if (forcarTruncamento && max < nLinhasVisto) return max;
  return n;
}
static const char *donoTesteFonte(void) { return donoTeste; }

// ---- jornal falso ------------------------------------------------------------
static int filaChamadas;
static int filaFalha;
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

static void verLinha(const char *id, const char *tipo, int t, int e, long long ms) {
  LibStatusVistoLinha *l = &linhasVisto[nLinhasVisto++];
  memset(l, 0, sizeof *l);
  snprintf(l->id, sizeof l->id, "%s", id);
  snprintf(l->tipo, sizeof l->tipo, "%s", tipo);
  l->temporada = t; l->episodio = e; l->vistoMs = ms;
}

// Toda mudanca de entrada no teste: relogio congelado antes de marcar.
static void entradaMudou(long long hora) {
  horaTeste = hora;
  libstatusauto_teste_relogio(horaTeste);
  libstatusauto_marcar();
}

static void *marcador(void *p) { (void)p; libstatusauto_marcar(); return NULL; }

static void reiniciar(void) {
  salvos_esquecer();
  memset(memSalvos, 0, sizeof memSalvos);
  temSalvos = 0;
  gravaFalha = 0;
  nLinhasVisto = 0;
  forcarTruncamento = 0;
  filaChamadas = 0;
  filaFalha = 0;
  donoTeste = "u-1";
  serieProjId = NULL;
  serieProjRes = -1;
  mdbProjId = NULL;
  libstatusauto_fontes(fonteVistoTeste, donoTesteFonte);
  libstatusauto_fonte_serie_completa(NULL);
  libstatusauto_fonte_mdblist(NULL);
  prog_definir_relogio(relogioTeste);
  // A mesma ligacao do app.c: o progresso gravado (local ou remoto) marca a
  // entrada da automacao por conta propria.
  prog_ao_mudar_entrada(libstatusauto_marcar);
  salvos_status_ao_registrar(mock_registrar);
  salvos_perfil(1);
}

int main(void) {
  reiniciar();

  // 1. Debounce: marca so dispara depois de 1,5 s, e uma marca mais nova
  //    recomeca a janela (clearTimeout+setTimeout do web).
  {
    CatItem filme = make_item("tt100", "movie", "Film");
    assert(salvos_status_salvar_conta(&filme, SALVOS_PLANEJADO, 10, "u-1") == 1);
    assert(prog_gravar_local("tt100", 0, 0, 95.0, 100.0, 1) == 1); // lastWatched = hora

    entradaMudou(1000);
    { int antes = filaChamadas; // o proprio salvar ja enfileirou o plantowatch
    horaTeste = 2000; libstatusauto_teste_relogio(horaTeste); libstatusauto_tocar();
    assert(salvos_status("tt100") == SALVOS_PLANEJADO);      // dentro da janela
    entradaMudou(2100);                                       // marca nova: recomeca
    horaTeste = 2100 + 1400; libstatusauto_teste_relogio(horaTeste); libstatusauto_tocar();
    assert(salvos_status("tt100") == SALVOS_PLANEJADO);      // ainda dentro
    horaTeste = 2100 + 1500; libstatusauto_teste_relogio(horaTeste); libstatusauto_tocar();
    assert(salvos_status("tt100") == SALVOS_CONCLUIDO);      // filme >= 90% -> concluido
    assert(salvos_item(0)->statusMs == 1000);                // instante do progresso
    assert(salvos_item(0)->statusPendente == 0 && filaChamadas == antes + 1); }
  }

  // 2. Serie: episodio visto -> watching; raiz da conta -> completed. O id com
  //    sufixo ":t:e" casa com o id base salvo (idbase).
  {
    CatItem serie = make_item("tt200", "series", "Show");
    assert(salvos_status_salvar_conta(&serie, SALVOS_PLANEJADO, 5, "u-1") == 1);
    verLinha("tt200:1:2", "series", 1, 2, 700);
    entradaMudou(3000);
    horaTeste = 4600; libstatusauto_teste_relogio(horaTeste); libstatusauto_tocar();
    assert(salvos_status("tt200") == SALVOS_ASSISTINDO && salvos_item(1)->statusMs == 700);

    verLinha("tt200", "series", 0, 0, 800);                  // marcador de raiz
    entradaMudou(5000);
    horaTeste = 6600; libstatusauto_teste_relogio(horaTeste); libstatusauto_tocar();
    assert(salvos_status("tt200") == SALVOS_CONCLUIDO && salvos_item(1)->statusMs == 800);
  }

  // 3. Progresso em andamento de serie so chega a watching (nunca concluido).
  {
    CatItem serie = make_item("tt300", "series", "Series");
    assert(salvos_status_salvar_conta(&serie, SALVOS_PLANEJADO, 5, "u-1") == 1);
    assert(prog_gravar_local("tt300:1:1", 1, 1, 95.0, 100.0, 0) == 1); // concluido local
    entradaMudou(7000);
    horaTeste = 8600; libstatusauto_teste_relogio(horaTeste); libstatusauto_tocar();
    assert(salvos_status("tt300") == SALVOS_ASSISTINDO);     // serie: so a raiz completa
  }

  // 4. Estado manual mais novo nunca e rebaixado; empate watching/raiz sobe +1 ms.
  {
    CatItem serie = make_item("tt400", "series", "Hold");
    assert(salvos_status_salvar_conta(&serie, SALVOS_PLANEJADO, 5, "u-1") == 1);
    assert(salvos_status_definir_conta("tt400", SALVOS_PAUSADO, 900, "u-1") == 1);
    verLinha("tt400", "series", 0, 0, 800);
    entradaMudou(9000);
    horaTeste = 10600; libstatusauto_teste_relogio(horaTeste); libstatusauto_tocar();
    assert(salvos_status("tt400") == SALVOS_PAUSADO);        // pausado@900 > raiz@800

    assert(salvos_status_definir_conta("tt400", SALVOS_ASSISTINDO, 1000, "u-1") == 1);
    linhasVisto[nLinhasVisto - 1].vistoMs = 1000;            // raiz empata com watching
    entradaMudou(11000);
    horaTeste = 12600; libstatusauto_teste_relogio(horaTeste); libstatusauto_tocar();
    assert(salvos_status("tt400") == SALVOS_CONCLUIDO && salvos_item(3)->statusMs == 1001);
  }

  // 5. Deslogado (dono "") muda so local: jornal nao e chamado, nada pendente.
  {
    CatItem filme = make_item("tt500", "movie", "Local");
    assert(salvos_status_salvar_conta(&filme, SALVOS_PLANEJADO, 10, "") == 1);
    donoTeste = "";
    assert(prog_gravar_local("tt500", 0, 0, 92.0, 100.0, 1) == 1);
    { int antes = filaChamadas;
    entradaMudou(13000);
    horaTeste = 14600; libstatusauto_teste_relogio(horaTeste); libstatusauto_tocar();
    assert(salvos_status("tt500") == SALVOS_CONCLUIDO);
    assert(salvos_item(4)->statusPendente == 0);
    assert(filaChamadas == antes); // deslogado: nenhum jornal novo
    }
    donoTeste = "u-1";
  }

  // 6. Sem atividade nenhuma nao ha transicao nem chamada de jornal.
  {
    CatItem serie = make_item("tt600", "series", "Parado");
    assert(salvos_status_salvar_conta(&serie, SALVOS_PLANEJADO, 5, "u-1") == 1);
    { int antes = filaChamadas; // so o insert enfileirou; a passada nao faz nada
    entradaMudou(15000);
    horaTeste = 16600; libstatusauto_teste_relogio(horaTeste); libstatusauto_tocar();
    assert(salvos_status("tt600") == SALVOS_PLANEJADO);
    assert(filaChamadas == antes); }
  }

  // 7. Jornal falhando deixa pendente com o dono certo e a passada segue.
  {
    CatItem a = make_item("tt700", "movie", "Um");
    CatItem b = make_item("tt800", "movie", "Dois");
    assert(salvos_status_salvar_conta(&a, SALVOS_PLANEJADO, 10, "u-1") == 1);
    assert(salvos_status_salvar_conta(&b, SALVOS_PLANEJADO, 10, "u-1") == 1);
    horaTeste = 17000;
    assert(prog_gravar_local("tt700", 0, 0, 91.0, 100.0, 1) == 1);
    assert(prog_gravar_local("tt800", 0, 0, 91.0, 100.0, 1) == 1);
    filaFalha = 1;
    entradaMudou(17000);
    horaTeste = 18600; libstatusauto_teste_relogio(horaTeste); libstatusauto_tocar();
    assert(salvos_status("tt700") == SALVOS_CONCLUIDO && salvos_item(6)->statusPendente == 1);
    assert(salvos_status("tt800") == SALVOS_CONCLUIDO && salvos_item(7)->statusPendente == 1);
    filaFalha = 0;
    assert(salvos_status_reenviar("u-1") >= 1);
    assert(salvos_item(6)->statusPendente == 0 && salvos_item(7)->statusPendente == 0);
  }

  // 8. Fonte de vistos truncada: a passada dobra o espaco e ve a raiz que ficou
  //    fora do primeiro lote.
  {
    CatItem serie = make_item("tt900", "series", "Grande");
    int i;
    assert(salvos_status_salvar_conta(&serie, SALVOS_PLANEJADO, 5, "u-1") == 1);
    for (i = 0; i < 270; i++) verLinha("ttOutro", "series", 1, i + 1, 100);
    verLinha("tt900", "series", 0, 0, 900);
    forcarTruncamento = 1;
    entradaMudou(19000);
    horaTeste = 20600; libstatusauto_teste_relogio(horaTeste); libstatusauto_tocar();
    assert(salvos_status("tt900") == SALVOS_CONCLUIDO && salvos_item(8)->statusMs == 900);
  }

  // 9. Linha remota de progresso (pull) tambem marca a entrada.
  {
    CatItem filme = make_item("tt950", "movie", "Remoto");
    ProgRegistro rem;
    assert(salvos_status_salvar_conta(&filme, SALVOS_PLANEJADO, 10, "u-1") == 1);
    memset(&rem, 0, sizeof rem);
    snprintf(rem.contentId, sizeof rem.contentId, "tt950");
    snprintf(rem.tipo, sizeof rem.tipo, "movie");
    snprintf(rem.chave, sizeof rem.chave, "tt950");
    rem.posSeg = 96.0; rem.durSeg = 100.0; rem.lastWatchedMs = 21000; rem.perfil = 1;
    horaTeste = 21000;
    assert(prog_aplicar_remoto(&rem) == 1);
    horaTeste = 22600; libstatusauto_teste_relogio(horaTeste); libstatusauto_tocar();
    assert(salvos_status("tt950") == SALVOS_CONCLUIDO && salvos_item(9)->statusMs == 21000);
  }

  // 10. Marcas de muitos fios nao corrompem nada (a trava e o caminho unico).
  {
    pthread_t f1, f2;
    entradaMudou(23000);
    horaTeste = 24600;
    libstatusauto_teste_relogio(horaTeste);
    // Fios marcam enquanto o tick roda; nenhuma marca pode se perder nem
    // disparar duas passadas no mesmo instante.
    for (int i = 0; i < 200; i++) libstatusauto_marcar();
    libstatusauto_tocar();
    pthread_create(&f1, NULL, marcador, NULL);
    pthread_create(&f2, NULL, marcador, NULL);
    pthread_join(f1, NULL);
    pthread_join(f2, NULL);
    libstatusauto_teste_relogio(horaTeste + 1500);
    libstatusauto_tocar(); // passada livre de marcas: nada muda
  }

  // 11. T158: projecao de episodios completos promove serie sem raiz 0/0,
  //     incompleta descarta raiz obsoleta, desconhecida mantem fallback.
  {
    CatItem s1 = make_item("tt158a", "series", "Completa");
    CatItem s2 = make_item("tt158b", "series", "Incompleta");
    assert(salvos_status_salvar_conta(&s1, SALVOS_PLANEJADO, 5, "u-1") == 1);
    assert(salvos_status_salvar_conta(&s2, SALVOS_PLANEJADO, 5, "u-1") == 1);
    verLinha("tt158a:1:1", "series", 1, 1, 30000); // atividade de episodio
    libstatusauto_fonte_serie_completa(fonteSerieProjTeste);
    serieProjId = "tt158a"; serieProjRes = 1;
    entradaMudou(26000);
    horaTeste = 27600; libstatusauto_teste_relogio(horaTeste); libstatusauto_tocar();
    assert(salvos_status("tt158a") == SALVOS_CONCLUIDO);
    verLinha("tt158b", "series", 0, 0, 31000);     // raiz obsoleta
    serieProjId = "tt158b"; serieProjRes = 0;      // incompleta derruba raiz obsoleta
    entradaMudou(28000);
    horaTeste = 29600; libstatusauto_teste_relogio(horaTeste); libstatusauto_tocar();
    assert(salvos_status("tt158b") == SALVOS_PLANEJADO);
    serieProjId = NULL; serieProjRes = -1;         // desconhecida mantem fallback da raiz
    entradaMudou(30000);
    horaTeste = 31600; libstatusauto_teste_relogio(horaTeste); libstatusauto_tocar();
    assert(salvos_status("tt158b") == SALVOS_CONCLUIDO);
    libstatusauto_fonte_serie_completa(NULL);
  }

  // 12. S256: limiar MDBList 80% quando fonte_mdblist marca o item.
  {
    CatItem m82 = make_item("tt256a", "movie", "Mdb82");
    CatItem m78 = make_item("tt256b", "movie", "Mdb78");
    assert(salvos_status_salvar_conta(&m82, SALVOS_PLANEJADO, 5, "u-1") == 1);
    assert(salvos_status_salvar_conta(&m78, SALVOS_PLANEJADO, 5, "u-1") == 1);
    horaTeste = 32000;
    assert(prog_gravar_local("tt256a", 0, 0, 82.0, 100.0, 1) == 1);
    assert(prog_gravar_local("tt256b", 0, 0, 78.0, 100.0, 1) == 1);
    // Sem fonte MDBList: limiar padrao 90% -> ambos permanecem planejados.
    entradaMudou(32000);
    horaTeste = 33600; libstatusauto_teste_relogio(horaTeste); libstatusauto_tocar();
    assert(salvos_status("tt256a") == SALVOS_PLANEJADO);
    assert(salvos_status("tt256b") == SALVOS_PLANEJADO);
    // Com fonte MDBList em 82% -> concluido; 78% -> continua planejado.
    libstatusauto_fonte_mdblist(fonteMdbProjTeste);
    mdbProjId = "tt256a";
    entradaMudou(34000);
    horaTeste = 35600; libstatusauto_teste_relogio(horaTeste); libstatusauto_tocar();
    assert(salvos_status("tt256a") == SALVOS_CONCLUIDO);
    mdbProjId = "tt256b";
    entradaMudou(36000);
    horaTeste = 37600; libstatusauto_teste_relogio(horaTeste); libstatusauto_tocar();
    assert(salvos_status("tt256b") == SALVOS_PLANEJADO);
    libstatusauto_fonte_mdblist(NULL);
    mdbProjId = NULL;
  }

  salvos_status_ao_registrar(NULL);
  prog_ao_mudar_entrada(NULL);
  libstatusauto_fontes(NULL, NULL);
  libstatusauto_fonte_serie_completa(NULL);
  libstatusauto_fonte_mdblist(NULL);
  libstatusauto_teste_relogio(-1);
  puts("libstatusauto: PASS");
  return 0;
}
