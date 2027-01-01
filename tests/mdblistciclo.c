// Ciclo do app para o tracking MDBList, offline: transporte injetado com
// roteiro, relogio de parede real e disco temporario do usuario (dados).
// Cobre o TTL de 15 min, o recuo de 60 s depois de falha, a persistencia do
// retrato por dono/perfil, a devolucao do retrato emprestado apos falha, a
// validacao de escopo antes de publicar e a troca de perfil.
#include "../src/mdblistciclo.c"
#include "idirmaos.h"
#include "mdblistcw.h"
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

// Portoes da fileira para o leitor CW (fixos; o ajustes.c real nao entra
// neste teste offline).
int ajustes_cw_minimo(void) { return 1; }
int ajustes_cw_concluido(void) { return 90; }

// Inject only the snapshot parser allocation failure in this offline fixture.
static int falharRealloc;
void *__real_realloc(void *, size_t);
void *__wrap_realloc(void *p, size_t n) {
  if (falharRealloc > 0 && --falharRealloc == 0) return NULL;
  return __real_realloc(p, n);
}

// ---- vinculo falso (o ciclo pergunta ao mdblistauth) -----------------------
static int fonteNotas = 3, pedidosNotas;
int ajustes_ratings_fonte(void) { return fonteNotas; }
static int ligado;
static long contaTeste = 42;
static _Atomic int escopoValido = 1;
static int invalidarNoPedido, mudarContaNoPedido;
static pthread_t fioPrincipal;
static int perfilAtual = 1;
static int donoMudou, trocarNaValidacao, authOcupado, authAguardando;
static pthread_mutex_t authGate = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t authCond = PTHREAD_COND_INITIALIZER;

long mdblistauth_usuario_id(void) { return contaTeste; }
int mdblistauth_ligado(void) { return ligado; }
int mdblistauth_perfil(void) { return perfilAtual; }
int mdblistauth_escopo(MbaEscopo *out) {
  if (out) { out->geracao = 1; out->perfil = perfilAtual; out->sessao = 7; }
  return ligado;
}
long mdblistauth_usuario_id_travado(void) { return contaTeste; }
const char *mdblistauth_vinculo_travado(void) { return "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"; }
int mdblistauth_escopo_atual(const MbaEscopo *s) {
  int ok = escopoValido && s && s->geracao == 1 && s->sessao == 7;
  return ok;
}
// Mesmo nome do dono no vinculo falso e nas assercoes de disco.
static void nomeRetratoTeste(int p, char *dst, unsigned tam) {
  snprintf(dst, tam, "mdblist-v2-%s-retrato-p%d.txt", donoMudou ? "outrodono" : "uvinculoteste", p);
}
void mdblistauth_arquivo(char *dst, unsigned tam, int perfil, const char *meio) {
  (void)meio;
  nomeRetratoTeste(perfil, dst, tam);
}
int mdblistauth_escopo_travar(const MbaEscopo *s, char *nome, unsigned tam) {
  pthread_mutex_lock(&authGate);
  if (authOcupado && !pthread_equal(pthread_self(), fioPrincipal)) {
    authAguardando = 1; pthread_cond_signal(&authCond);
    while (authOcupado) pthread_cond_wait(&authCond, &authGate);
  }
  pthread_mutex_unlock(&authGate);
  if (trocarNaValidacao && !pthread_equal(pthread_self(), fioPrincipal)) { donoMudou = 1; trocarNaValidacao = 0; ligado = 0; return 0; }
  if (!mdblistauth_escopo_atual(s) || !ligado) return 0;
  nomeRetratoTeste(perfilAtual, nome, tam);
  return 1;
}
void mdblistauth_escopo_destravar(void) {}
// A rede real nunca pode ser alcancada neste teste (transporte injetado).
MdbSyncTransporte mdblistrede_transporte(MbaEscopo *escopo) {
  (void)escopo;
  fprintf(stderr, "rede real nao deve ser usada no teste\n");
  abort();
}
// O produtor de irmaos do calendario so pode rodar em publicacao valida.
static int temIrmaoTvdb(void) {
  char out[4][48];
  int n = idirmaos_irmaos("mdblist", "tmdb:20", out, 4), i;
  for (i = 0; i < n; i++) if (!strcmp(out[i], "tvdb:30")) return 1;
  return 0;
}

// Gate producer publication to check that a completed worker cannot expose
// snapshot pointers while profile changes are allowed to free them.
static pthread_mutex_t gateMutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t gateCond = PTHREAD_COND_INITIALIZER;
static int gateOn, gateEntered, gateRelease;
int __real_mdbtrack_registrar_irmaos(const MdbTrackLinha *, int, const MdbTrackLinha *, int);
int __wrap_mdbtrack_registrar_irmaos(const MdbTrackLinha *w, int nw, const MdbTrackLinha *p, int np) {
  pthread_mutex_lock(&gateMutex);
  if (gateOn) {
    gateEntered = 1;
    pthread_cond_broadcast(&gateCond);
    while (!gateRelease) pthread_cond_wait(&gateCond, &gateMutex);
  }
  pthread_mutex_unlock(&gateMutex);
  return __real_mdbtrack_registrar_irmaos(w, nw, p, np);
}

// ---- transporte com roteiro ------------------------------------------------
static pthread_mutex_t notasGate = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t notasCond = PTHREAD_COND_INITIALIZER;
static int bloquearNotas, notasEntrou, notasLiberadas;
static const char *respostas[8];
static int nRespostas, proxima;
static int chamadas;

static char *pedirRoteiro(void *ctx, const char *caminho, const char *query,
                           char *cursor, int cursorTam, int *status) {
  const char *corpo;
  (void)ctx; (void)query; (void)cursor; (void)cursorTam;
  chamadas++;
  if (!strcmp(caminho, "/sync/ratings")) {
    pedidosNotas++;
    pthread_mutex_lock(&notasGate);
    if (bloquearNotas) {
      notasEntrou = 1; pthread_cond_broadcast(&notasCond);
      while (!notasLiberadas) pthread_cond_wait(&notasCond, &notasGate);
    }
    pthread_mutex_unlock(&notasGate);
  }
  if (invalidarNoPedido) { escopoValido = 0; invalidarNoPedido = 0; }
  if (mudarContaNoPedido) { contaTeste = 43; mudarContaNoPedido = 0; }
  if (proxima >= nRespostas) { *status = 500; return NULL; }
  corpo = respostas[proxima++];
  if (!corpo) { *status = 0; return NULL; }
  *status = 200;
  if (cursor) cursor[0] = 0;
  return strdup(corpo);
}

static void roteiro(const char *const *passos, int n) {
  int i;
  for (i = 0; i < n; i++) respostas[i] = passos[i];
  respostas[n] = NULL;
  nRespostas = n;
  proxima = 0;
}

static const char ATIVI[] =
  "{\"watched_at\":\"2026-01-01T00:00:00Z\",\"journal_at\":null,"
  "\"paused_at\":null,\"rated_at\":null,\"dropped_at\":null,"
  "\"server_time\":\"2026-01-01T00:00:00Z\"}";
static const char WATCHED[] =
  "{\"movies\":[{\"movie\":{\"ids\":{\"tmdb\":10,\"imdb\":\"tt0000010\"}},"
  "\"watched_at\":\"2025-12-01T00:00:00Z\"}],"
  "\"shows\":[{\"show\":{\"ids\":{\"tmdb\":20,\"tvdb\":30}},"
  "\"watched_at\":\"2025-12-01T00:00:00Z\"}]}";
static const char PLAYBACK_OK[] =
  "[{\"type\":\"movie\",\"id\":7,\"progress\":42.5,"
  "\"paused_at\":\"2025-12-02T00:00:00Z\",\"movie\":{\"ids\":{\"tmdb\":11}}}]}";
static const char NOTAS[] = "{\"movies\":[]}";
static const char DROPS[] = "{\"shows\":[]}";
static const char DROPS_S[] = "{\"seasons\":[]}";

static void aguardarFio(void) {
  int i, pronto = 0;
  for (i = 0; i < 5000 && !pronto; i++) {
    pthread_mutex_lock(&trava);
    pronto = fioPronto;
    pthread_mutex_unlock(&trava);
    if (!pronto) usleep(1000);
  }
  assert(pronto);
}
static void esperarFio(void) {
  aguardarFio();
  mdblistciclo_passo(0);              // recolhe o fio terminado
}

static long long muro(void) { return (long long)time(NULL) * 1000LL; }

// checkedAt velho e watermark com mais de 30 dias: o proximo ciclo e CHEIO
// (seis chamadas), sem depender das atividades guardadas.
static void forcarCicloCheio(void) {
  cic.retrato.checadoEmMs = muro() - 16LL * 60LL * 1000LL;
  cic.retrato.watermarkMs = muro() - 31LL * 86400000LL;
}

static const char *const CICLO_FELIZ[] = { ATIVI, WATCHED, PLAYBACK_OK, NOTAS, DROPS, DROPS_S };

int main(void) {
  fioPrincipal = pthread_self();
  char dir[] = "/tmp/nuvio-mdblistciclo.XXXXXX";
  MdbSyncTransporte t = { .pedir = pedirRoteiro, .ctx = NULL };
  char nbuf[208], *texto;
  long long antes;
  assert(mkdtemp(dir));
  assert(setenv("NUVIO_DADOS", dir, 1) == 0);
  dados_iniciar(dir);
  if (getenv("NV_TEST_PROFILE_RATINGS_RACE")) {
    const char *const semNotas[] = { ATIVI, WATCHED, PLAYBACK_OK, DROPS, DROPS_S };
    ligado = 1; fonteNotas = 3; bloquearNotas = 1;
    roteiro(CICLO_FELIZ, 6); mdblistciclo_definir_transporte(&t);
    mdblistciclo_passo(0);
    pthread_mutex_lock(&notasGate);
    while (!notasEntrou) pthread_cond_wait(&notasCond, &notasGate);
    pthread_mutex_unlock(&notasGate);
    // The old profile's request is already in flight; switch before releasing it.
    perfilAtual = 2; fonteNotas = 0;
    mdblistciclo_perfil(2); mdblistciclo_notas(0);
    pthread_mutex_lock(&notasGate); notasLiberadas = 1;
    pthread_cond_broadcast(&notasCond); pthread_mutex_unlock(&notasGate);
    aguardarFio();
    assert(!mdblistciclo_inicializado());
    nomeRetratoTeste(1, nbuf, sizeof nbuf); texto = dados_ler(nbuf); assert(!texto);
    nomeRetratoTeste(2, nbuf, sizeof nbuf); texto = dados_ler(nbuf); assert(!texto);
    roteiro(semNotas, 5); mdblistciclo_passo(0); esperarFio();
    assert(mdblistciclo_inicializado() && pedidosNotas == 1 && chamadas == 11);
    nomeRetratoTeste(2, nbuf, sizeof nbuf); texto = dados_ler(nbuf); assert(texto); free(texto);
    puts("PASS profile switch rejects in-flight old ratings snapshot");
    return 0;
  }
  if (getenv("NV_TEST_RATINGS_RACE")) {
    const char *const semNotas[] = { ATIVI, WATCHED, PLAYBACK_OK, DROPS, DROPS_S };
    ligado = 1; fonteNotas = 3; bloquearNotas = 1;
    roteiro(CICLO_FELIZ, 6); mdblistciclo_definir_transporte(&t);
    mdblistciclo_passo(0);
    pthread_mutex_lock(&notasGate);
    while (!notasEntrou) pthread_cond_wait(&notasCond, &notasGate);
    pthread_mutex_unlock(&notasGate);
    fonteNotas = 0; mdblistciclo_notas(0);
    pthread_mutex_lock(&notasGate); notasLiberadas = 1;
    pthread_cond_broadcast(&notasCond); pthread_mutex_unlock(&notasGate);
    aguardarFio();
    assert(!mdblistciclo_inicializado());
    roteiro(semNotas, 5); mdblistciclo_passo(0); esperarFio();
    assert(mdblistciclo_inicializado() && pedidosNotas == 1 && chamadas == 11);
    puts("PASS in-flight ratings change rejects stale snapshot");
    return 0;
  }
  if (getenv("NV_TEST_RATINGS_GATE")) {
    const char *const semNotas[] = { ATIVI, WATCHED, PLAYBACK_OK, DROPS, DROPS_S };
    fonteNotas = 0; ligado = 1;
    roteiro(semNotas, 5);
    mdblistciclo_definir_transporte(&t);
    mdblistciclo_passo(0); esperarFio();
    assert(pedidosNotas == 0 && chamadas == 5 && mdblistciclo_inicializado());
    // Enable MDBList while the successful snapshot is still within its TTL.
    { const char *const comNotas[] = { ATIVI, NOTAS };
      fonteNotas = 3; mdblistciclo_notas(1); roteiro(comNotas, 2);
      mdblistciclo_passo(0); esperarFio();
      assert(pedidosNotas == 1 && chamadas == 7 && mdblistciclo_inicializado());
    }
    puts("PASS ratings gate and enable refresh");
    return 0;
  }
  if (getenv("NV_TEST_BAD_REFRESH")) {
    char texto[200];
    nomeRetratoTeste(1, nbuf, sizeof nbuf);
    snprintf(texto, sizeof texto, "c\t1\t0\t%lld\t42\taaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\na\t1\tt20\n", (long long)time(NULL) * 1000LL);
    assert(dados_gravar(nbuf, texto));
    ligado = 1;
    roteiro(CICLO_FELIZ, 6);
    mdblistciclo_definir_transporte(&t);
    mdblistciclo_passo(0); esperarFio();
    assert(chamadas == 6 && mdblistciclo_inicializado());
    puts("PASS malformed cache triggers fake refresh");
    return 0;
  }
  if (getenv("NV_TEST_CACHE_BAD")) {
    MdbSyncRetrato retrato = {0};
    const char *id = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
    const char *tipos[] = {"a", "p", "d", "n"};
    for (unsigned i = 0; i < sizeof tipos / sizeof *tipos; i++) {
      char texto[180];
      snprintf(texto, sizeof texto, "c\t1\t0\t123\t42\t%s\n%s\t1\tt20\n", id, tipos[i]);
      assert(dados_gravar("bad-cache.txt", texto));
      assert(!retratoCarregar(&retrato, "bad-cache.txt", id));
      assert(!retrato.inicializado && !retrato.assistidos && !retrato.playback && !retrato.drops && !retrato.notas);
    }
    puts("PASS malformed cache rejected");
    return 0;
  }
  if (getenv("NV_TEST_CACHE_ALLOC")) {
    const char *id = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
    assert(dados_gravar("fault-cache.txt", "c\t1\t0\t123\t42\taaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\na\t1\tt20\t0\t0\t0\t0\tTitle\np\t1\tt21\t0\t0\t0\t0\tTitle\nd\t0\tt22\t1\nn\t1\tt23\t0\t0\t5\tdate\t0\t0\n"));
    for (int pos = 1; pos <= 4; pos++) {
      MdbSyncRetrato retrato = {0};
      falharRealloc = pos;
      int ok = retratoCarregar(&retrato, "fault-cache.txt", id);
      falharRealloc = 0;
      assert(!ok && !retrato.inicializado && !retrato.assistidos && !retrato.playback && !retrato.drops && !retrato.notas);
    }
    puts("PASS cache allocation failure rejects snapshot");
    return 0;
  }

  mdblistciclo_definir_transporte(&t);

  // Sem vinculo: nenhuma chamada, nada carregado.
  mdblistciclo_passo(0);
  assert(chamadas == 0 && !mdblistciclo_inicializado());

  // Ciclo feliz: roda uma vez, publica o retrato, grava no disco do dono.
  ligado = 1;
  idirmaos_limpar("mdblist");
  roteiro(CICLO_FELIZ, 6);
  mdblistciclo_passo(0); esperarFio();
  assert(chamadas == 6);
  assert(temIrmaoTvdb());
  if (getenv("NV_TEST_SIBLING_SCOPE")) {
    contaTeste = 43;
    pthread_mutex_lock(&trava); fioVivo = 1; pthread_mutex_unlock(&trava);
    mdblistciclo_passo(0);
    assert(!temIrmaoTvdb());
    return 0;
  }
  assert(mdblistciclo_inicializado() && mdblistciclo_checado_em() >= ((long long)time(NULL) - 10) * 1000LL);
  // Getters must reject the old snapshot immediately on binding change,
  // before the next app frame calls passo.
  contaTeste = 43;
  assert(!mdblistciclo_inicializado() && mdblistciclo_checado_em() == 0);
  contaTeste = 42;
  nomeRetratoTeste(1, nbuf, sizeof nbuf);
  texto = dados_ler(nbuf);
  assert(texto && strncmp(texto, "c\t1\t", 4) == 0);
  assert(strstr(texto, "tt0000010") && strstr(texto, "t20,v30") &&
         strstr(texto, "p\t0\tt11\t"));
  free(texto);

  // TTL: um novo passo NAO roda de novo (checkedAt tem menos de 15 min).
  mdblistciclo_passo(0);
  { int i; for (i = 0; i < 50; i++) { usleep(1000); mdblistciclo_passo(0); } }
  assert(chamadas == 6);

  // Persistencia: reinicio logico (perfil -1) rele o disco do dono.
  mdblistciclo_perfil(-1);
  mdblistciclo_passo(0);
  assert(mdblistciclo_inicializado() && chamadas == 6);
  assert(temIrmaoTvdb()); // aliases rebuilt from validated persisted snapshot

  // Escopo invalidado no meio (logout/reconnect): o ciclo RODA mas a
  // publicacao e descartada — nada publicado, nenhum irmao do calendario.
  invalidarNoPedido = 1;
  idirmaos_limpar("mdblist");
  forcarCicloCheio();
  roteiro(CICLO_FELIZ, 6);
  mdblistciclo_passo(0); esperarFio();
  assert(chamadas == 12);
  assert(!temIrmaoTvdb());
  assert(!mdblistciclo_inicializado() && mdblistciclo_checado_em() == 0);

  // Escopo de volta: o proximo passo roda e publica de novo.
  escopoValido = 1;
  roteiro(CICLO_FELIZ, 6);
  mdblistciclo_passo(0); esperarFio();
  assert(chamadas == 18);
  assert(temIrmaoTvdb());
  assert(mdblistciclo_inicializado() && mdblistciclo_checado_em() > 0);

  // T135/T136: o leitor da fileira CW (mdblistcw.c) le o retrato em vigor —
  // a pausa do filme tmdb:11 vira cartao a 42%; o historico (100%) nao entra.
  {
    CatItem cw[4];
    int n = mdblist_continuar(cw, 4);
    assert(n == 1);
    assert(!strcmp(cw[0].imdb, "tmdb:11") && !strcmp(cw[0].tipo, "movie"));
    assert(cw[0].progresso == 42 && cw[0].tmdb == 11 && cw[0].retomadoMs > 0);
    // Sem vinculo (logout), a copia do retrato e recusada: fileira vazia.
    ligado = 0;
    assert(mdblist_continuar(cw, 4) == 0);
    ligado = 1;
  }

  // Falha no meio: o retrato EMPRESTADO volta para a memoria (consumidores
  // nao perdem o retrato), sem publicacao e sem irmao.
  idirmaos_limpar("mdblist");
  forcarCicloCheio();
  { const char *passos[] = { ATIVI, NULL };
    roteiro(passos, 2); }
  antes = mdblistciclo_checado_em();
  mdblistciclo_passo(0); esperarFio();
  assert(chamadas == 20);
  assert(!temIrmaoTvdb());
  assert(mdblistciclo_inicializado() && mdblistciclo_checado_em() == antes);

  // Recuo de 60 s depois da falha: nada de novo enquanto durar.
  mdblistciclo_passo(0);
  { int i; for (i = 0; i < 50; i++) { usleep(1000); mdblistciclo_passo(0); } }
  assert(chamadas == 20);
  proximoOkAbs = muro() - 1;          // branco: recuo vencido
  roteiro(CICLO_FELIZ, 6);
  mdblistciclo_passo(0); esperarFio();
  assert(chamadas == 26);
  assert(temIrmaoTvdb());

  // Troca de perfil: retrato do perfil 2 e outro arquivo do mesmo dono.
  perfilAtual = 2;
  idirmaos_limpar("mdblist");
  roteiro(CICLO_FELIZ, 6);
  mdblistciclo_passo(0); esperarFio();
  assert(chamadas == 32);
  assert(temIrmaoTvdb());
  nomeRetratoTeste(2, nbuf, sizeof nbuf);
  texto = dados_ler(nbuf);
  assert(texto && strncmp(texto, "c\t1\t", 4) == 0);
  free(texto);
  nomeRetratoTeste(1, nbuf, sizeof nbuf);
  texto = dados_ler(nbuf);
  assert(texto); free(texto);         // o do perfil 1 continua la

  // While producer holds snapshot pointers, completion must not be visible
  // unless the snapshot lock is held through producer use.
  forcarCicloCheio();
  roteiro(CICLO_FELIZ, 6);
  pthread_mutex_lock(&gateMutex); gateOn = 1; pthread_mutex_unlock(&gateMutex);
  mdblistciclo_passo(0);
  pthread_mutex_lock(&gateMutex);
  while (!gateEntered) pthread_cond_wait(&gateCond, &gateMutex);
  pthread_mutex_unlock(&gateMutex);
  { int rc = pthread_mutex_trylock(&trava);
    assert(rc == EBUSY || rc == 0);
    if (rc == 0) { assert(!fioPronto); pthread_mutex_unlock(&trava); }
  }
  pthread_mutex_lock(&gateMutex); gateRelease = 1; pthread_cond_broadcast(&gateCond); pthread_mutex_unlock(&gateMutex);
  esperarFio();
  pthread_mutex_lock(&gateMutex); gateOn = 0; pthread_mutex_unlock(&gateMutex);

  // A temporarily busy auth lock must not discard the existing snapshot.
  forcarCicloCheio();
  roteiro(CICLO_FELIZ, 6);
  pthread_mutex_lock(&authGate); authOcupado = 1; authAguardando = 0; pthread_mutex_unlock(&authGate);
  mdblistciclo_passo(0);
  pthread_mutex_lock(&authGate);
  while (!authAguardando) pthread_cond_wait(&authCond, &authGate);
  authOcupado = 0; pthread_cond_signal(&authCond);
  pthread_mutex_unlock(&authGate);
  aguardarFio();
  assert(mdblistciclo_inicializado());
  mdblistciclo_passo(0);

  // Model an account switch immediately after scope validation. Old data
  // must never be persisted in the new owner's file.
  forcarCicloCheio();
  roteiro(CICLO_FELIZ, 6);
  trocarNaValidacao = 1;
  mdblistciclo_passo(0); esperarFio();
  nomeRetratoTeste(2, nbuf, sizeof nbuf);
  texto = dados_ler(nbuf);
  assert(!texto);
  free(texto);
  donoMudou = 0;

  // Account ID changes while a sync is running, without a profile change.
  ligado = 1; contaTeste = 42;
  mdblistciclo_perfil(-1);
  roteiro(CICLO_FELIZ, 6); mudarContaNoPedido = 1;
  mdblistciclo_passo(0); aguardarFio();
  assert(!mdblistciclo_inicializado());
  ligado = 0; // collect the stale worker without launching a new request
  mdblistciclo_passo(0);
  contaTeste = 42;

  // Cached snapshot must not survive a switch to another MDBList account
  // within the same app owner/profile.
  mdblistciclo_perfil(-1);
  contaTeste = 43; ligado = 1;
  pthread_mutex_lock(&trava); fioVivo = 1; pthread_mutex_unlock(&trava);
  mdblistciclo_passo(0);
  assert(!mdblistciclo_inicializado());
  pthread_mutex_lock(&trava); fioVivo = 0; pthread_mutex_unlock(&trava);
  mdblistciclo_perfil(-1);
  contaTeste = 43; ligado = 0;
  mdblistciclo_passo(0);
  assert(!mdblistciclo_inicializado());
  contaTeste = 42;

  // Sem vinculo de novo: o ciclo para (e o retrato fica no disco).
  ligado = 0;
  mdblistciclo_passo(0);
  assert(chamadas == 56);

  mdblistciclo_perfil(-1);
  printf("PASS mdblistciclo: TTL, recuo, escopo, emprestimo e persistencia\n");
  return 0;
}
