#include "libstatusauto.h"
#include "idbase.h"
#include "progresso.h"
#include "salvos.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

// Estado do modulo. `pediuMs` e a marca pendente (0 = nenhuma). Escritores
// chegam de qualquer fio (player, sync, jornal), a passada corre no principal:
// toda leitura/escrita da marca toma a trava.
static pthread_mutex_t trava = PTHREAD_MUTEX_INITIALIZER;
static long long pediuMs;
static LibStatusVistoFonte fonteVistos;
static LibStatusDonoFonte fonteDono;
static LibStatusSerieCompletaFonte fonteSerieCompleta;
static LibStatusMdbListFonte fonteMdbList;
static long long testeMs;
static int testeLigado;

static long long agora_ms(void) {
  struct timespec ts;
  if (testeLigado) return testeMs;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return (long long)ts.tv_sec * 1000LL + ts.tv_nsec / 1000000LL;
}

void libstatusauto_marcar(void) {
  long long agora = agora_ms();
  pthread_mutex_lock(&trava);
  pediuMs = agora;
  pthread_mutex_unlock(&trava);
}

void libstatusauto_fontes(LibStatusVistoFonte vistos, LibStatusDonoFonte dono) {
  pthread_mutex_lock(&trava);
  fonteVistos = vistos;
  fonteDono = dono;
  pthread_mutex_unlock(&trava);
}

void libstatusauto_fonte_serie_completa(LibStatusSerieCompletaFonte f) {
  pthread_mutex_lock(&trava);
  fonteSerieCompleta = f;
  pthread_mutex_unlock(&trava);
}

void libstatusauto_fonte_mdblist(LibStatusMdbListFonte f) {
  pthread_mutex_lock(&trava);
  fonteMdbList = f;
  pthread_mutex_unlock(&trava);
}

void libstatusauto_teste_relogio(long long ms) {
  pthread_mutex_lock(&trava);
  if (ms < 0) { testeLigado = 0; testeMs = 0; }
  else { testeLigado = 1; testeMs = ms; }
  pthread_mutex_unlock(&trava);
}

// Copia ate `max` linhas da fonte, dobrando o espaco enquanto a fonte devolve
// exatamente `max` ("pode haver mais"). Devolve quantas linhas ficaram em
// *saida (heap do chamador), ou 0 sem fonte / fonte vazia / fonte falha.
static int copiarVistos(LibStatusVistoLinha **saida) {
  int cap = 256, n = 0;
  LibStatusVistoLinha *v;
  if (!fonteVistos) { *saida = NULL; return 0; }
  v = (LibStatusVistoLinha *)malloc((size_t)cap * sizeof *v);
  if (!v) { *saida = NULL; return 0; }
  for (;;) {
    n = fonteVistos(v, cap);
    if (n < 0) n = 0;                 // fonte falhou: segue so com o progresso
    if (n < cap) break;
    if (cap >= (1 << 20)) break;      // teto de seguranca: segue truncado
    {
      LibStatusVistoLinha *maior =
          (LibStatusVistoLinha *)realloc(v, (size_t)cap * 2 * sizeof *v);
      if (!maior) break;              // sem memoria: segue com o que copiou
      v = maior;
      cap *= 2;
    }
  }
  *saida = v;
  return n;
}

static void passada(void) {
  ProgRegistro *prog;
  LibStatusVistoLinha *vistos = NULL;
  char dono[80];
  int nprog, nvistos, i, j;

  prog = (ProgRegistro *)malloc(sizeof(ProgRegistro) * (size_t)PROG_MAX);
  if (!prog) return;
  nprog = prog_ler(prog, PROG_MAX);
  nvistos = copiarVistos(&vistos);
  { const char *d = fonteDono ? fonteDono() : "";
    snprintf(dono, sizeof dono, "%s", d ? d : ""); }

  for (i = 0; ; i++) {
    const SalvoItem *it = salvos_item(i);
    char base[64];
    long long ultimoConcluido = 0, ultimoJogado = 0;
    int serieTotalmenteVista = 0;
    int ehMdb = 0;
    LibStatusAtividade at;

    if (!it) break;
    idbase_copiar(it->id, base, sizeof base);
    if (!base[0]) continue;
    ehMdb = (fonteMdbList && fonteMdbList(base)) ? 1 : 0;

    for (j = 0; j < nprog; j++) {
      int concluido = 0, andamento = 0;
      if (strcmp(prog[j].contentId, base)) continue;
      libstatus_prog_classificar(prog[j].posSeg, prog[j].durSeg, 0, 0, ehMdb,
                                 &concluido, &andamento);
      if (concluido) {
        if (prog[j].lastWatchedMs > ultimoConcluido) ultimoConcluido = prog[j].lastWatchedMs;
      } else if (andamento) {
        if (prog[j].lastWatchedMs > ultimoJogado) ultimoJogado = prog[j].lastWatchedMs;
      }
    }
    int proj = (libstatus_eh_serie(it->tipo) && fonteSerieCompleta)
                   ? fonteSerieCompleta(base) : -1;
    for (j = 0; j < nvistos; j++) {
      char vbase[24];
      idbase_copiar(vistos[j].id, vbase, sizeof vbase);
      if (strcmp(vbase, base)) continue;
      if (vistos[j].temporada <= 0 && vistos[j].episodio <= 0 &&
          libstatus_eh_serie(vistos[j].tipo)) {
        if (proj == 0) continue; // T158: descarta marcador de raiz obsoleto
        serieTotalmenteVista = 1;
      }
      if (vistos[j].vistoMs > ultimoConcluido) ultimoConcluido = vistos[j].vistoMs;
    }

    if (proj == 1) serieTotalmenteVista = 1;

    if (!serieTotalmenteVista && ultimoConcluido <= 0 && ultimoJogado <= 0) continue;
    at.ultimoConcluidoMs = ultimoConcluido;
    at.ultimoJogadoMs = ultimoJogado;
    at.serieTotalmenteVista = serieTotalmenteVista;
    // So sobe estado (watching/completed), com a monotonia e o casamento de
    // tipo de dentro de salvos; sem atividade util o alvo e 0 e nao muda nada.
    salvos_status_aplicar_auto_conta(base, it->tipo, &at, dono);
  }
  free(prog);
  free(vistos);
}

void libstatusauto_tocar(void) {
  long long pediu, agora;
  pthread_mutex_lock(&trava);
  pediu = pediuMs;
  pthread_mutex_unlock(&trava);
  if (!pediu) return;
  agora = agora_ms();
  if (agora - pediu < LIBSTATUSAUTO_DEBOUNCE_MS) return;
  pthread_mutex_lock(&trava);
  // Chegou marca mais nova desde a leitura: a janela dela recomeca e este tick
  // nao serve nada (mesma semantica do clearTimeout+setTimeout do web).
  if (pediuMs != pediu) { pthread_mutex_unlock(&trava); return; }
  pediuMs = 0;
  pthread_mutex_unlock(&trava);
  passada();
}
