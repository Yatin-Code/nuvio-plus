// Ciclo do app para o tracking MDBList, offline: transporte injetado com
// roteiro, relogio de parede real e disco temporario do usuario (dados).
// Cobre o TTL de 15 min, o recuo de 60 s depois de falha, a persistencia do
// retrato por dono/perfil, a devolucao do retrato emprestado apos falha, a
// validacao de escopo antes de publicar e a troca de perfil.
#include "../src/mdblistciclo.c"
#include "idirmaos.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

// ---- vinculo falso (o ciclo pergunta ao mdblistauth) -----------------------
static int ligado;
static int escopoValido = 1;
static int perfilAtual = 1;

long mdblistauth_usuario_id(void) { return 42; }
int mdblistauth_ligado(void) { return ligado; }
int mdblistauth_perfil(void) { return perfilAtual; }
int mdblistauth_escopo(MbaEscopo *out) {
  if (out) { out->geracao = 1; out->perfil = perfilAtual; out->sessao = 7; }
  return 1;
}
int mdblistauth_escopo_atual(const MbaEscopo *s) {
  return escopoValido && s && s->geracao == 1 && s->sessao == 7;
}
// Mesmo nome do dono no vinculo falso e nas assercoes de disco.
static void nomeRetratoTeste(int p, char *dst, unsigned tam) {
  snprintf(dst, tam, "mdblist-v2-uvinculoteste-retrato-p%d.txt", p);
}
void mdblistauth_arquivo(char *dst, unsigned tam, int perfil, const char *meio) {
  (void)meio;
  nomeRetratoTeste(perfil, dst, tam);
}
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

// ---- transporte com roteiro ------------------------------------------------
static const char *respostas[8];
static int nRespostas, proxima;
static int chamadas;

static char *pedirRoteiro(void *ctx, const char *caminho, const char *query,
                           char *cursor, int cursorTam, int *status) {
  const char *corpo;
  (void)ctx; (void)query; (void)cursor; (void)cursorTam;
  chamadas++;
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

static void esperarFio(void) {
  int i;
  for (i = 0; i < 5000 && !fioPronto; i++) usleep(1000);
  assert(fioPronto);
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
  char dir[] = "/tmp/nuvio-mdblistciclo.XXXXXX";
  MdbSyncTransporte t = { .pedir = pedirRoteiro, .ctx = NULL };
  char nbuf[208], *texto;
  long long antes;
  assert(mkdtemp(dir));
  assert(setenv("NUVIO_DADOS", dir, 1) == 0);
  dados_iniciar(dir);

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
  assert(mdblistciclo_inicializado() && mdblistciclo_checado_em() > 0);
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

  // Escopo invalidado no meio (logout/reconnect): o ciclo RODA mas a
  // publicacao e descartada — nada publicado, nenhum irmao do calendario.
  escopoValido = 0;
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

  // Sem vinculo de novo: o ciclo para (e o retrato fica no disco).
  ligado = 0;
  mdblistciclo_passo(0);
  assert(chamadas == 32);

  mdblistciclo_perfil(-1);
  printf("PASS mdblistciclo: TTL, recuo, escopo, emprestimo e persistencia\n");
  return 0;
}
