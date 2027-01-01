#include "visto.h"
#include "perfisessao.h"
#include "trakt.h"
#include "simkl.h"
#include "contapend.h"
#include "sessao.h"
#include "ajustes.h"
#include "mdblistauth.h"
#include "mdblistacoes.h"
#include "mdbmapea.h"
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Optional imports belong to consumers: public declarations keep producers strong.
extern int trakt_destino_capturar(TraktDestino *) NV_PERFIL_OPCIONAL;
extern int trakt_episodios_marcar_destino(const TraktDestino *, const char *, const VistoPar *, int, int) NV_PERFIL_OPCIONAL;
extern int simkl_destino_capturar(SimklDestino *) NV_PERFIL_OPCIONAL;
extern int simkl_episodios_marcar_destino(const SimklDestino *, const char *, const VistoPar *, int, int) NV_PERFIL_OPCIONAL;
extern int simkl_titulo_marcar_destino(const SimklDestino *, const char *, const char *, const int *, int, int) NV_PERFIL_OPCIONAL;

// Teto do lote: o mesmo do Simkl, que e o menor dos tres (Trakt aceita 256
// desde este mesmo conserto; a conta nao tem teto no cliente).
#define VT_LOTE SMK_LOTE_MAX
#define VT_TEMPS 64

int visto_destinos(void) {
  MbaEscopo mdb;
  return (trakt_ativo() ? VISTO_TRAKT : 0) |
         (simkl_ativo() ? VISTO_SIMKL : 0) |
         (mdblistauth_escopo(&mdb) ? VISTO_MDBLIST : 0) |
         // "Enviar histórico para a conta Nuvio" (por perfil): desligado, o visto
         // deste perfil so vai para o Trakt e o Simkl que ele tiver vinculados.
         (sessao_logada() && ajustes_hist_conta() ? VISTO_CONTA : 0);
}

// ---- MDBList (writeHistory de watchedItemsRepository.js) ---------------------
//
// O gesto vai para a conta sempre que ela esta vinculada (mdbScope), e a falha
// so derruba o gesto quando o MDBList e a FONTE do "Continuar assistindo"
// (autoral) ou numa remocao — igual ao web. Sem jornal proprio: o balde de
// assistidos que a acao invalida faz o proximo ciclo reconciliar (o web
// tambem nao re-tem writeHistory; ele re-sincroniza).
#define CW_FONTE_MDBLIST 4   // V_CW_FONTE: Todas, Conta Nuvio, Trakt, Simkl, MDBList

// Titulo inteiro: o web manda UMA linha {contentId, season:null, episode:null}
// (mdbMutationTarget com allowWholeSeries) — filme em movies, serie em shows.
static int alvoTitulo(MdbAlvo *a, const char *imdb, const char *tipo) {
  memset(a, 0, sizeof *a);
  a->serie = !tipo || strcmp(tipo, "movie") != 0;
  a->season = a->episode = -1;
  snprintf(a->ids.imdb, sizeof a->ids.imdb, "%s", imdb ? imdb : "");
  return a->ids.imdb[0] ? 1 : 0;
}

static int alvosEpisodios(MdbAlvo *alvos, int max, const char *imdb,
                          const VistoPar *pares, int n) {
  int i, m = 0;
  for (i = 0; i < n && m < max; i++) {
    memset(&alvos[m], 0, sizeof alvos[m]);
    alvos[m].episodio = 1;
    alvos[m].season = pares[i].temporada;
    alvos[m].episode = pares[i].episodio;
    snprintf(alvos[m].ids.imdb, sizeof alvos[m].ids.imdb, "%s", imdb ? imdb : "");
    if (!alvos[m].ids.imdb[0]) return m;
    m++;
  }
  return m;
}

// O gesto fala a numeracao do add-on; o MDBList guarda a do TMDB
// (mdbListEpisodeMappingService.remapItemsToMdbList no writeHistory). Linhas de
// filme e de serie inteira nao tem episodio: seguem como estao. O id do TMDB
// do show entra na linha quando falta — o remapItemsToMdbList do web preenche
// o tmdbId, e o recibo casa por qualquer id em comum.
static void mapearAlvos(MdbAlvo *alvos, int nAlvos) {
  int i;
  for (i = 0; i < nAlvos; i++) {
    EmapaEp fora;
    long tmdbId = 0;
    if (!alvos[i].episodio || alvos[i].serie) continue;
    if (!mdbmapea_para_provedor(alvos[i].ids.imdb, &alvos[i].ids, alvos[i].season,
                                alvos[i].episode, NULL, NULL, &fora, &tmdbId))
      continue;
    alvos[i].season = fora.temporada;
    alvos[i].episode = fora.episodio;
    if (alvos[i].ids.tmdb <= 0 && tmdbId > 0) alvos[i].ids.tmdb = tmdbId;
  }
}

// 1 quando o POST saiu (0 e -2 contam: linhas confirmadas, balde invalidado),
// 0 quando nao (-1: rede, recibo ou corpo).
static int mdbEnviarHistorico(const MbaEscopo *escopo, const char *imdb,
                              const char *tipo, const VistoPar *pares, int n,
                              int visto, int titulo, long long ms) {
  MdbAlvo alvos[VT_LOTE + 1];
  int nAlvos = titulo ? alvoTitulo(alvos, imdb, tipo)
                      : alvosEpisodios(alvos, VT_LOTE + 1, imdb, pares, n);
  if (nAlvos < 1) return 0;
  if (!titulo) mapearAlvos(alvos, nAlvos);
  return mdblistacoes_historico(escopo, alvos, nAlvos, !visto, ms) != -1;
}

// Retry uses the same synchronous service writers as the first attempt.
int visto_reenviar(const char *imdb, const char *tipo, const VistoPar *pares, int n,
                   int visto, int destinos, const int *temps, int nt) {
  int ok = 0;
  if (destinos & VISTO_TRAKT) {
    TraktDestino d;
    if (trakt_destino_capturar && trakt_destino_capturar(&d) &&
        (n ? trakt_episodios_marcar_destino(&d, imdb, pares, n, visto)
           : trakt_titulo_marcar_destino(&d, imdb, tipo, visto))) ok |= VISTO_TRAKT;
  }
  if (destinos & VISTO_SIMKL) {
    SimklDestino d;
    if (simkl_destino_capturar && simkl_destino_capturar(&d) &&
        (n ? simkl_episodios_marcar_destino(&d, imdb, pares, n, visto)
           : simkl_titulo_marcar_destino(&d, imdb, tipo, temps, nt, visto))) ok |= VISTO_SIMKL;
  }
  if (destinos & VISTO_MDBLIST) {
    MbaEscopo esc;
    if (mdblistauth_escopo(&esc) &&
        mdbEnviarHistorico(&esc, imdb, tipo, pares, n, visto, n ? 0 : 1, 0))
      ok |= VISTO_MDBLIST;
  }
  return ok;
}

void visto_iniciar(void) { contapend_reenviar_com(visto_reenviar); }

int visto_episodios_ja(const char *imdb, const char *tipo, const VistoPar *pares,
                       int n, int visto, int destinos) {
  int ok = 1;
  if (!imdb || !imdb[0] || !pares || n < 1) return 0;
  if (n > VT_LOTE) n = VT_LOTE;
  NvPerfilSessao sessao = nv_perfil_sessao_ler();
  if (!nv_perfil_sessao_travar(sessao)) return 0;
  long long ms = contapend_gesto(imdb, tipo, pares, n, visto, destinos, NULL, 0);
  // Ordem: Trakt, Simkl, conta. Nenhum depende do outro; a falha de um nao
  // impede os seguintes (cada um diz no log o que aconteceu).
  int trackers = destinos & (VISTO_TRAKT | VISTO_SIMKL);
  int enviados = visto_reenviar(imdb, tipo, pares, n, visto, trackers, NULL, 0);
  contapend_confirmar_gesto(imdb, pares, n, ms, enviados);
  ok &= enviados == trackers;
  if (destinos & VISTO_MDBLIST) {
    MbaEscopo esc;
    if (!(mdblistauth_escopo(&esc) &&
          mdbEnviarHistorico(&esc, imdb, tipo, pares, n, visto, 0, ms)) &&
        (!visto || ajustes_cw_fonte() == CW_FONTE_MDBLIST))
      ok = 0;
  }
  nv_perfil_sessao_destravar();
  // A CONTA PASSA PELO JORNAL (contapend.c): o gesto fica em disco antes da
  // rede e so sai de la com 2xx. Era uma RPC solta — sem rede, a marca se
  // perdia. Quem ja registrou (visto_episodios) manda VISTO_CONTA_JORNAL.
  if (destinos & VISTO_CONTA) {
    ok &= contapend_enviar() >= 0 ? 1 : 0;
  }
  return ok;
}

int visto_titulo_ja(const char *imdb, const char *tipo, const int *temporadas,
                    int nt, int visto, int destinos) {
  int ok = 1;
  if (!imdb || !imdb[0]) return 0;
  NvPerfilSessao sessao = nv_perfil_sessao_ler();
  if (!nv_perfil_sessao_travar(sessao)) return 0;
  long long ms = contapend_gesto(imdb, tipo, NULL, 0, visto, destinos, temporadas, nt);
  int trackers = destinos & (VISTO_TRAKT | VISTO_SIMKL);
  int enviados = visto_reenviar(imdb, tipo, NULL, 0, visto, trackers, temporadas, nt);
  contapend_confirmar_gesto(imdb, NULL, 0, ms, enviados);
  if (enviados) ok &= contapend_reenviar_overrides(imdb, ms) >= 0;
  ok &= enviados == trackers;
  if (destinos & VISTO_MDBLIST) {
    MbaEscopo esc;
    if (!(mdblistauth_escopo(&esc) &&
          mdbEnviarHistorico(&esc, imdb, tipo, NULL, 0, visto, 1, ms)) &&
        (!visto || ajustes_cw_fonte() == CW_FONTE_MDBLIST))
      ok = 0;
  }
  nv_perfil_sessao_destravar();
  if (destinos & VISTO_CONTA) {
    ok &= contapend_enviar() >= 0 ? 1 : 0;
  }
  return ok;
}

// A COPIA E DO FIO: quem chamou pode ter o CatItem trocado de bloco pela
// descoberta antes de o fio ler (mesma razao do Envio de episodios.c).
typedef struct {
  char imdb[24], tipo[12];
  VistoPar pares[VT_LOTE];
  int temps[VT_TEMPS];
  int n, nt, visto, destinos, titulo;
  long long ms;
  int perfil;
  NvPerfilSessao sessao; TraktDestino trakt; SimklDestino simkl;
  // MDBList: escopo e alvos congelados na fila (a autenticao do gesto);
  // a acao invalida o balde quando falha e o ciclo reintegra.
  MbaEscopo mdb;
  MdbAlvo alvos[VT_LOTE + 1];
  int nAlvos;
} Envio;

static void *fio(void *u) {
  Envio *e = (Envio *)u;
  // The UI/journal already received the gesture before this worker started.
  // Serialize tracker writes with retries through confirmation.
  // ponytail: profile-wide gate; use per-item gates if write throughput matters.
  if (!nv_perfil_sessao_travar(e->sessao)) { free(e); return NULL; }
  // Keep only journal entries still owned by this queued gesture.
  int n = 0;
  for (int i = 0; i < e->n; i++)
    if (contapend_gesto_atual(e->imdb, e->pares[i].temporada, e->pares[i].episodio, e->ms))
      e->pares[n++] = e->pares[i];
  e->n = n;
  if (e->titulo ? !contapend_gesto_atual(e->imdb, 0, 0, e->ms) : !n) {
    nv_perfil_sessao_destravar(); free(e); return NULL;
  }
  int enviados = 0;
  if (e->destinos & VISTO_TRAKT) {
    int ok = e->titulo ? trakt_titulo_marcar_destino(&e->trakt, e->imdb, e->tipo, e->visto)
           : trakt_episodios_marcar_destino ? trakt_episodios_marcar_destino(&e->trakt, e->imdb, e->pares, e->n, e->visto)
           : trakt_episodios_marcar(e->imdb, e->pares, e->n, e->visto);
    if (ok) enviados |= VISTO_TRAKT;
  }
  if (e->destinos & VISTO_SIMKL) {
    int ok;
    if (e->titulo)
      ok = simkl_titulo_marcar_destino ? simkl_titulo_marcar_destino(&e->simkl, e->imdb, e->tipo, e->temps, e->nt, e->visto)
           : simkl_titulo_marcar(e->imdb, e->tipo, e->temps, e->nt, e->visto);
    else
      ok = simkl_episodios_marcar_destino ? simkl_episodios_marcar_destino(&e->simkl, e->imdb, e->pares, e->n, e->visto)
           : simkl_episodios_marcar(e->imdb, e->pares, e->n, e->visto);
    if (ok) enviados |= VISTO_SIMKL;
  }
  if (e->destinos & VISTO_MDBLIST) {
    mapearAlvos(e->alvos, e->nAlvos);
    (void)mdblistacoes_historico(&e->mdb, e->alvos, e->nAlvos, !e->visto, e->ms);
  }
  contapend_confirmar_gesto(e->imdb, e->pares, e->n, e->ms, enviados);
  if (e->titulo && enviados) contapend_reenviar_overrides(e->imdb, e->ms);
  nv_perfil_sessao_destravar();
  if (e->destinos & VISTO_CONTA) contapend_enviar(); // each journal record owns its account/profile
  memset(e, 0, sizeof *e);
  free(e);
  return NULL;
}

static int lancar(Envio *e) {
  pthread_t t;
  if (pthread_create(&t, NULL, fio, e) != 0) { free(e); return 0; }
  pthread_detach(t);
  return 1;
}

static void capturarDestinos(Envio *e) { // caller holds the profile opening gate
  if ((e->destinos & VISTO_TRAKT) && trakt_destino_capturar && !trakt_destino_capturar(&e->trakt)) e->destinos &= ~VISTO_TRAKT;
  if ((e->destinos & VISTO_SIMKL) && simkl_destino_capturar && !simkl_destino_capturar(&e->simkl)) e->destinos &= ~VISTO_SIMKL;
  // O escopo e os alvos congelam AQUI: a fila fala do gesto que o perfil fez
  // agora (a mesma autenticacao congelada dos destinos Trakt/Simkl).
  if (e->destinos & VISTO_MDBLIST) {
    e->nAlvos = e->titulo ? alvoTitulo(e->alvos, e->imdb, e->tipo)
                          : alvosEpisodios(e->alvos, VT_LOTE + 1, e->imdb, e->pares, e->n);
    if (e->nAlvos < 1 || !mdblistauth_escopo(&e->mdb)) e->destinos &= ~VISTO_MDBLIST;
  }
}
int visto_episodios(const char *imdb, const char *tipo, const VistoPar *pares,
                    int n, int visto, int destinos) {
  if (!imdb || !imdb[0] || !pares || n < 1) return 0;
  if (n > VT_LOTE) n = VT_LOTE;
  NvPerfilSessao sessao = nv_perfil_sessao_ler();
  if (!nv_perfil_sessao_travar(sessao)) return 0;
  long long ms = contapend_gesto(imdb, tipo, pares, n, visto, destinos, NULL, 0);
  Envio *e = calloc(1, sizeof *e);
  if (!e) { nv_perfil_sessao_destravar(); return 0; }
  snprintf(e->imdb, sizeof e->imdb, "%s", imdb);
  snprintf(e->tipo, sizeof e->tipo, "%s", tipo && tipo[0] ? tipo : "series");
  memcpy(e->pares, pares, sizeof(VistoPar) * (size_t)n);
  e->n = n; e->visto = visto; e->destinos = destinos; e->sessao = sessao; e->ms = ms;
  capturarDestinos(e);
  int ok = lancar(e);
  nv_perfil_sessao_destravar(); return ok;
}
int visto_titulo(const char *imdb, const char *tipo, const int *temporadas,
                 int nt, int visto, int destinos) {
  if (!imdb || !imdb[0]) return 0;
  NvPerfilSessao sessao = nv_perfil_sessao_ler();
  if (!nv_perfil_sessao_travar(sessao)) return 0;
  vistoep_titulo_gesto(imdb, visto);
  long long ms = contapend_gesto(imdb, tipo, NULL, 0, visto, destinos, temporadas, nt);
  Envio *e = calloc(1, sizeof *e);
  if (!e) { nv_perfil_sessao_destravar(); return 0; }
  snprintf(e->imdb, sizeof e->imdb, "%s", imdb);
  snprintf(e->tipo, sizeof e->tipo, "%s", tipo && tipo[0] ? tipo : "movie");
  if (temporadas && nt > 0) {
    if (nt > VT_TEMPS) nt = VT_TEMPS;
    memcpy(e->temps, temporadas, sizeof(int) * (size_t)nt); e->nt = nt;
  }
  e->visto = visto; e->destinos = destinos; e->titulo = 1; e->sessao = sessao; e->ms = ms;
  capturarDestinos(e);
  int ok = lancar(e);
  nv_perfil_sessao_destravar(); return ok;
}
