// Cena Tracking do clone02: a linha MDBList liga ao vinculo por perfil.
// Sem rede e sem GL: o "conectado" vem de um arquivo escrito a mao, o fluxo
// de pedido (sem chave de compilacao aqui) termina em erro rapido, e o
// dialogo/overlay sao dirigidos direto, como no ajustes_experiencia.
#include "../src/ajustes.c"
#include "nvtmp.h"
#include <assert.h>
#include <unistd.h>
#include <pthread.h>
#include <time.h>

static pthread_mutex_t revogaTrava = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t revogaFim = PTHREAD_COND_INITIALIZER;
static int revogaFeita;
char *__wrap_rede_postar_st_retry(const char *url, int segundos,
                                  const char *const *cab, const char *corpo,
                                  int *status, int *retry) {
  (void)segundos; (void)cab; (void)corpo;
  assert(strstr(url, "/oauth/revoke_token/") != NULL);
  if (status) *status = 200;
  if (retry) *retry = 0;
  pthread_mutex_lock(&revogaTrava);
  revogaFeita = 1;
  pthread_cond_signal(&revogaFim);
  pthread_mutex_unlock(&revogaTrava);
  return strdup("{}");
}
static void esperarRevogaFalsa(void) {
  struct timespec limite;
  assert(clock_gettime(CLOCK_REALTIME, &limite) == 0);
  limite.tv_sec += 5;
  pthread_mutex_lock(&revogaTrava);
  while (!revogaFeita) assert(pthread_cond_timedwait(&revogaFim, &revogaTrava, &limite) == 0);
  pthread_mutex_unlock(&revogaTrava);
}

static void ok(void) { clone02TrackingEvento(SDLK_RETURN, 0, 1); }
static void voltar(void) { clone02TrackingEvento(SDLK_ESCAPE, 1, 0); }

static void esperarEstado(MbaEstado alvo) {
  int i;
  for (i = 0; i < 5000 && mdblistauth_estado() != alvo; i++) usleep(1000);
  assert(mdblistauth_estado() == alvo);
}

int main(void) {
  char dir[] = "/tmp/nuvio-mdblist-scene.XXXXXX";
  char linha[200];
  assert(mkdtemp(dir));
  assert(setenv("NUVIO_DADOS", dir, 1) == 0);
  dados_iniciar(dir);
  ajustes_iniciar();

  // Sem chave de compilacao e sem vinculo: a linha fica desabilitada e o
  // foco pula para a Trakt; o OK abre o dialogo DELE, nao o da MDBList.
  assert(mdblistauth_configurado() == 0);
  assert(!strcmp(clone02TrackingStatus(TRACK_MDBLIST), "Not connected"));
  assert(strstr(clone02TrackingSubtituloLinha(TRACK_MDBLIST), "Ratings only"));
  clone02TraktDialog = -1;
  clone02TraktFoco = TRACK_MDBLIST;
  ok();
  assert(clone02TraktDialog == TRACK_TRAKT && clone02TraktFoco == TRACK_TRAKT);
  voltar();
  assert(clone02TraktDialog < 0);

  // Vinculo pronto no arquivo do perfil 1: a linha mostra Connected e o
  // dialogo de desligamento funciona sem chave tambem (apagar e local).
  long ja = (long)time(NULL) + 3600;
  snprintf(linha, sizeof linha, "att\trtt\t%ld\t7\tBob\n", ja);
  assert(dados_gravar("mdblist-v2-anon-p1.txt", linha));
  assert(mdblistauth_carregar_perfil(1) == 1);
  assert(mdblistauth_ligado());
  assert(!strcmp(clone02TrackingStatus(TRACK_MDBLIST), "Connected"));
  assert(!strcmp(clone02TrackingSubtituloLinha(TRACK_MDBLIST), "Connected"));
  clone02TraktFoco = TRACK_MDBLIST;
  ok();                                            // conectado: dialogo abre
  assert(clone02TraktDialog == TRACK_MDBLIST);
  assert(clone02TrackingDisconnect == 1 && clone02TraktDialogFoco == 1);
  clone02TrackingEvento(SDLK_UP, 0, 0);           // Disconnect
  ok();
  assert(mdblistauth_estado() == MBA_PARADO && clone02TraktDialog < 0);
  esperarRevogaFalsa();
  { char *m = dados_ler("mdblist-v2-anon-p1.txt");
    assert(m && !strcmp(m, "!")); free(m); }
  assert(!strcmp(clone02TrackingStatus(TRACK_MDBLIST), "Not connected"));

  // Fluxo de pedido: overlay 3, status de erro, OK refaz, Voltar cancela.
  // Aqui o pacote nao tem a chave, entao o proprio fio responde o erro.
  mdblistauth_comecar();
  assert(clone02TrackingAuthOverlay() == 3);
  esperarEstado(MBA_ERRO);
  assert(!strcmp(clone02TrackingStatus(TRACK_MDBLIST), "Error"));
  assert(!strcmp(clone02TrackingSubtituloLinha(TRACK_MDBLIST), mdblistauth_erro()));
  ok();                                           // refaz o pedido
  assert(mdblistauth_estado() == MBA_PEDINDO);
  voltar();                                       // sai do overlay
  assert(mdblistauth_estado() == MBA_PARADO);
  assert(clone02TrackingAuthOverlay() == 0);
  assert(!strcmp(clone02TrackingStatus(TRACK_MDBLIST), "Not connected"));

  // Cancelar um pedido em andamento tambem fecha o overlay.
  mdblistauth_comecar();
  assert(clone02TrackingAuthOverlay() == 3);
  voltar();
  assert(mdblistauth_estado() == MBA_PARADO);

  printf("PASS mdblist_scene: linha MDBList liga vinculo, dialogo e overlay\n");
  return 0;
}
