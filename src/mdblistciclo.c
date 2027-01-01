// Ciclo de sincronizacao do tracking MDBList. Ve mdblistciclo.h.
// Espelha MdbListTracking.refresh do web: TTL de 15 min entre ciclos bons,
// recuo de no minimo 60 s depois de falha, um ciclo por vez por perfil, e o
// retrato guardado no disco DO dono da conta e do perfil (trocar de perfil ou
// de conta troca de retrato). O relogio aqui e o DE PAREDE em ms, de proposito:
// o checadoEmMs guardado tem de sobreviver a reinicio do app, como o expiraAbs
// do token. Cada lancamento captura um escopo NOVO do vinculo; a publicacao so
// acontece se o escopo, o perfil e o vinculo continuam os mesmos.
#include "mdblistciclo.h"
#include "mdblistauth.h"
#include "mdblistrede.h"
#include "mdbtrack.h"
#include "idirmaos.h"
#include "dados.h"
#include "ajustes.h"
#include <pthread.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define MDBL_TTL_MS (15LL * 60LL * 1000LL)
#define MDBL_RECUO_MS (60LL * 1000LL)

typedef struct {
  MdbSyncRetrato retrato;
  int perfil;                // perfil dono do retrato em memoria
  int carregou;              // disco ja lido para este perfil
  int escopoValido;
  MbaEscopo escopo;
  long contaId;
} MdbCicloEstado;

static MdbCicloEstado cic = { .perfil = -1 };
static MdbSyncTransporte transporteReal;   // modelo de producao (rede)
static MdbSyncTransporte transporteFio;    // copia do lancamento em curso
static MbaEscopo escopoFio;                // escopo capturado no lancamento
static long long contaFio;                 // id da conta capturado no lancamento
static long long inicioFio;                // ms completos tambem em plataformas 32-bit
static int transporteDado;                 // 1 = teste injetou
static pthread_mutex_t trava = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t cicloConcluido = PTHREAD_COND_INITIALIZER;
static pthread_t fio;
static int fioVivo, fioPronto, falhou;
static long long proximoOkAbs;             // recuo pos-falha (ms de parede)
static int perfilFio;
static int escopoAnteriorConhecido, discoInvalidado;
static int notasAtual = -1, notasFio, notasForcar;
static unsigned notasGeracao, notasGeracaoFio;

void mdblistciclo_notas(int incluir) {
  incluir = !!incluir;
  pthread_mutex_lock(&trava);
  if (notasAtual != incluir) {
    if (notasAtual >= 0) { notasGeracao++; notasForcar = 1; }
    notasAtual = incluir;
    if (!incluir) {
      free(cic.retrato.notas); cic.retrato.notas = NULL; cic.retrato.nNotas = 0;
    }
  }
  pthread_mutex_unlock(&trava);
}

static long long agoraMuro(void) {
  return (long long)time(NULL) * 1000LL;
}

void mdblistciclo_definir_transporte(const MdbSyncTransporte *t) {
  transporteDado = 1;
  if (t) transporteReal = *t;
}

void mdblistciclo_perfil(int perfil) {
  pthread_mutex_lock(&trava);
  if (cic.perfil != perfil) {
    idirmaos_limpar("mdblist");
    mdblistsync_retrato_limpar(&cic.retrato);
    memset(&cic, 0, sizeof cic);
    cic.perfil = perfil;
    proximoOkAbs = 0;
    falhou = 0;
  }
  pthread_mutex_unlock(&trava);
}

// Caller holds cycle lock; do not expose a snapshot after auth/session change,
// even before the app has processed its next frame.
static int retratoAtualTravado(void) {
  MbaEscopo atual;
  char nome[208];
  int ok;
  if (!cic.carregou || !cic.escopoValido || !mdblistauth_escopo(&atual)) return 0;
  if (atual.perfil != cic.escopo.perfil || atual.geracao != cic.escopo.geracao ||
      atual.sessao != cic.escopo.sessao) return 0;
  if (!mdblistauth_escopo_travar(&atual, nome, sizeof nome)) return 0;
  ok = cic.contaId > 0 && mdblistauth_usuario_id_travado() == cic.contaId;
  mdblistauth_escopo_destravar();
  return ok;
}
int mdblistciclo_inicializado(void) {
  pthread_mutex_lock(&trava);
  int r = retratoAtualTravado() && cic.retrato.inicializado;
  pthread_mutex_unlock(&trava);
  return r;
}
// Copia profunda do retrato em vigor para o leitor da fileira CW
// (mdblistcw.c), sob a trava do ciclo. Os ponteiros sao malloc e liberados
// pelo chamador. 0 quando nao ha retrato valido desta conta (nunca
// sincronizou, vinculo/perfil/sessao mudou) ou sem memoria — o consumidor
// trata como fileira vazia, como o web trata um snapshot nunca carregado.
int mdblistciclo_retrato_copiar(MdbTrackLinha **assistidos, int *nAssistidos,
                                MdbTrackLinha **playback, int *nPlayback,
                                MdbTrackDrop **drops, int *nDrops) {
  MdbTrackLinha *a = NULL, *p = NULL;
  MdbTrackDrop *d = NULL;
  int ok = 0;
  if (!assistidos || !nAssistidos || !playback || !nPlayback || !drops || !nDrops) return 0;
  *assistidos = NULL; *nAssistidos = 0;
  *playback = NULL; *nPlayback = 0;
  *drops = NULL; *nDrops = 0;
  pthread_mutex_lock(&trava);
  if (retratoAtualTravado() && cic.retrato.inicializado) {
    if (cic.retrato.nAssistidos > 0) {
      a = malloc((size_t)cic.retrato.nAssistidos * sizeof *a);
      if (!a) goto feito;
      memcpy(a, cic.retrato.assistidos, (size_t)cic.retrato.nAssistidos * sizeof *a);
    }
    if (cic.retrato.nPlayback > 0) {
      p = malloc((size_t)cic.retrato.nPlayback * sizeof *p);
      if (!p) goto feito;
      memcpy(p, cic.retrato.playback, (size_t)cic.retrato.nPlayback * sizeof *p);
    }
    if (cic.retrato.nDrops > 0) {
      d = malloc((size_t)cic.retrato.nDrops * sizeof *d);
      if (!d) goto feito;
      memcpy(d, cic.retrato.drops, (size_t)cic.retrato.nDrops * sizeof *d);
    }
    *assistidos = a; *nAssistidos = cic.retrato.nAssistidos;
    *playback = p; *nPlayback = cic.retrato.nPlayback;
    *drops = d; *nDrops = cic.retrato.nDrops;
    a = p = NULL; d = NULL;
    ok = 1;
  }
feito:
  pthread_mutex_unlock(&trava);
  if (!ok) { free(a); free(p); free(d); }
  return ok;
}
long long mdblistciclo_checado_em(void) {
  pthread_mutex_lock(&trava);
  long long r = retratoAtualTravado() ? cic.retrato.checadoEmMs : 0;
  pthread_mutex_unlock(&trava);
  return r;
}

// ------------------------------------------------------------- disco simples

// Linha de retrato: tipo, ids, coordenadas, progresso e carimbo, um item por
// linha, cabecalho "c" de controle. Nada de JSON: o retrato e escrito e lido
// so por aqui, e cada coluna e plana de comparar em revisao. Abas e quebras
// viram espaco para uma linha nunca virar duas.
static void textoLimpo(char *dst, size_t tam, const char *s) {
  size_t i = 0;
  for (; s && s[i] && i < tam - 1; i++)
    dst[i] = (s[i] == '\t' || s[i] == '\n' || s[i] == '\r') ? ' ' : s[i];
  dst[i] = 0;
}

static void idsParaLinha(const MdbIds *ids, char *out, size_t tam) {
  out[0] = 0;
  if (ids->imdb[0]) snprintf(out + strlen(out), tam - strlen(out), "i%s,", ids->imdb);
  if (ids->tmdb) snprintf(out + strlen(out), tam - strlen(out), "t%ld,", ids->tmdb);
  if (ids->tvdb) snprintf(out + strlen(out), tam - strlen(out), "v%ld,", ids->tvdb);
  if (ids->trakt) snprintf(out + strlen(out), tam - strlen(out), "k%ld,", ids->trakt);
  if (ids->mdblist[0]) snprintf(out + strlen(out), tam - strlen(out), "m%s,", ids->mdblist);
  { size_t n = strlen(out);
    if (n && out[n - 1] == ',') out[n - 1] = 0; }
}

static int idsDeLinha(const char *s, MdbIds *ids) {
  memset(ids, 0, sizeof *ids);
  while (*s) {
    if (*s == 'i' || *s == 'm') {
      const char *fim = strchr(s + 1, ',');
      size_t n = fim ? (size_t)(fim - s - 1) : strlen(s + 1);
      if (*s == 'i') snprintf(ids->imdb, sizeof ids->imdb, "%.*s", (int)n, s + 1);
      else snprintf(ids->mdblist, sizeof ids->mdblist, "%.*s", (int)n, s + 1);
      s = fim ? fim : s + strlen(s);
    } else if (*s == 't') ids->tmdb = strtol(s + 1, (char **)&s, 10);
    else if (*s == 'v') ids->tvdb = strtol(s + 1, (char **)&s, 10);
    else if (*s == 'k') ids->trakt = strtol(s + 1, (char **)&s, 10);
    else if (*s == ',') s++;
    else return 0;
  }
  return ids->imdb[0] || ids->tmdb || ids->tvdb || ids->trakt || ids->mdblist[0];
}

// Acumulador de linhas: o retrato inteiro numa so string para dados_gravar
// (escrita atomica no espaco do usuario, nao fopen solto no diretorio atual).
typedef struct { char *s; size_t n, cap; } Buf;

static int bufCat(Buf *b, const char *linha) {
  size_t n = strlen(linha);
  if (b->n + n + 1 > b->cap) {
    size_t cap = b->cap ? b->cap : 4096;
    char *r;
    while (b->n + n + 1 > cap) cap *= 2;
    r = realloc(b->s, cap);
    if (!r) return 0;
    b->s = r;
    b->cap = cap;
  }
  memcpy(b->s + b->n, linha, n + 1);
  b->n += n;
  return 1;
}

static int bufLinhaTrack(Buf *b, const char *chave, const MdbTrackLinha *l) {
  char ids[160], titulo[sizeof l->title], linha[512];
  textoLimpo(titulo, sizeof titulo, l->title);
  idsParaLinha(&l->ids, ids, sizeof ids);
  snprintf(linha, sizeof linha, "%s\t%d\t%s\t%d\t%d\t%.2f\t%lld\t%s\n",
           chave, (int)l->tipo, ids, l->season, l->episode, l->progress,
           (long long)l->updatedAtMs, titulo);
  return bufCat(b, linha);
}

static int retratoGravar(const MdbSyncRetrato *r, const char *nome, const char *id) {
  char linha[512];
  Buf b = { 0, 0, 0 };
  int i, ok = 1;
  if (!id || strlen(id) != 32) return 0;
  snprintf(linha, sizeof linha, "c\t%d\t%lld\t%lld\t%lld\t%s\n", r->inicializado,
           (long long)r->watermarkMs, (long long)r->checadoEmMs, (long long)r->contaId, id);
  ok = bufCat(&b, linha);
  for (i = 0; ok && i < r->nAssistidos; i++) ok = bufLinhaTrack(&b, "a", &r->assistidos[i]);
  for (i = 0; ok && i < r->nPlayback; i++) ok = bufLinhaTrack(&b, "p", &r->playback[i]);
  for (i = 0; ok && i < r->nDrops; i++) {
    char ids[160];
    idsParaLinha(&r->drops[i].ids, ids, sizeof ids);
    snprintf(linha, sizeof linha, "d\t0\t%s\t%d\n", ids, r->drops[i].season);
    ok = bufCat(&b, linha);
  }
  for (i = 0; ok && i < r->nNotas; i++) {
    char ids[160], quando[sizeof r->notas[i].ratedAt];
    textoLimpo(quando, sizeof quando, r->notas[i].ratedAt);
    idsParaLinha(&r->notas[i].ids, ids, sizeof ids);
    snprintf(linha, sizeof linha, "n\t%d\t%s\t%d\t%d\t%.4f\t%s\t%ld\t%ld\n",
             (int)r->notas[i].tipo, ids, r->notas[i].season, r->notas[i].episode,
             r->notas[i].nota, quando, r->notas[i].epTmdb, r->notas[i].epTvdb);
    ok = bufCat(&b, linha);
  }
  if (ok) {
    ok = dados_gravar(nome, b.s ? b.s : "");
  }
  free(b.s);
  return ok;
}

static int trackMesmaChave(const MdbTrackLinha *a, const MdbTrackLinha *b) {
  return a->tipo == b->tipo && a->season == b->season && a->episode == b->episode &&
         mdbrecibo_casa(&a->ids, &b->ids);
}

int mdblistciclo_aplicar_scrobble(const MbaEscopo *escopo, const MdbTrackLinha *linha,
                                  int acaoStart, int watched, long long updatedAtMs) {
  char nome[208];
  int ok = 0;
  if (!escopo || !linha || !mdblistauth_escopo_atual(escopo)) return 0;
  pthread_mutex_lock(&trava);
  while (fioVivo && !fioPronto) pthread_cond_wait(&cicloConcluido, &trava);
  if (!cic.escopoValido ||
      cic.escopo.perfil != escopo->perfil ||
      cic.escopo.geracao != escopo->geracao ||
      cic.escopo.sessao != escopo->sessao ||
      !mdblistauth_escopo_travar(escopo, nome, sizeof nome)) {
    pthread_mutex_unlock(&trava);
    return 0;
  }
  if (cic.contaId <= 0 || mdblistauth_usuario_id_travado() != cic.contaId) {
    mdblistauth_escopo_destravar();
    pthread_mutex_unlock(&trava);
    return 0;
  }
  int np = 0;
  MdbTrackLinha *pb = NULL;
  size_t pbCap = (size_t)cic.retrato.nPlayback + (!acaoStart && !watched ? 1 : 0);
  if (pbCap) {
    pb = malloc(pbCap * sizeof *pb);
    if (!pb) goto fail;
    for (int i = 0; i < cic.retrato.nPlayback; i++) {
      if (!trackMesmaChave(&cic.retrato.playback[i], linha))
        pb[np++] = cic.retrato.playback[i];
    }
  }
  if (!acaoStart && !watched) {
    MdbTrackLinha item = *linha;
    item.updatedAtMs = updatedAtMs;
    pb[np++] = item;
  }
  if (!acaoStart && watched) {
    int na = 0;
    size_t waCap = (size_t)cic.retrato.nAssistidos + 1;
    MdbTrackLinha *wa = malloc(waCap * sizeof *wa);
    if (!wa) { free(pb); goto fail; }
    for (int i = 0; i < cic.retrato.nAssistidos; i++) {
      if (!trackMesmaChave(&cic.retrato.assistidos[i], linha))
        wa[na++] = cic.retrato.assistidos[i];
    }
    MdbTrackLinha item = *linha;
    item.progress = 100.0;
    item.updatedAtMs = updatedAtMs;
    wa[na++] = item;
    MdbTrackLinha *normA = NULL, *normP = NULL;
    int nNormA = 0, nNormP = 0;
    if (mdblistsync_normalizar(wa, na, pb, np, &normA, &nNormA, &normP, &nNormP) < 0) {
      free(wa); free(pb); goto fail;
    }
    free(wa); free(pb);
    free(cic.retrato.assistidos); cic.retrato.assistidos = normA; cic.retrato.nAssistidos = nNormA;
    free(cic.retrato.playback); cic.retrato.playback = normP; cic.retrato.nPlayback = nNormP;
    idirmaos_limpar("mdblist");
    mdbtrack_registrar_irmaos(cic.retrato.assistidos, cic.retrato.nAssistidos,
                              cic.retrato.playback, cic.retrato.nPlayback);
  } else {
    free(cic.retrato.playback);
    cic.retrato.playback = pb;
    cic.retrato.nPlayback = np;
  }
  cic.carregou = 1;
  cic.retrato.contaId = cic.contaId;
  if (!retratoGravar(&cic.retrato, nome, mdblistauth_vinculo_travado()))
    discoInvalidado = 1;
  ok = 1;
  goto done;
fail:
  cic.retrato.invalidado = 1;
  cic.retrato.inicializado = 0;
  falhou = 0;
  proximoOkAbs = 0;
  discoInvalidado = 1;
done:
  mdblistauth_escopo_destravar();
  pthread_mutex_unlock(&trava);
  return ok;
}

void mdblistciclo_invalidar(const MbaEscopo *escopo) {
  char nome[208];
  if (!escopo || !mdblistauth_escopo_atual(escopo)) return;
  pthread_mutex_lock(&trava);
  while (fioVivo && !fioPronto) pthread_cond_wait(&cicloConcluido, &trava);
  if (cic.escopoValido &&
      cic.escopo.perfil == escopo->perfil &&
      cic.escopo.geracao == escopo->geracao &&
      cic.escopo.sessao == escopo->sessao &&
      mdblistauth_escopo_travar(escopo, nome, sizeof nome)) {
    if (cic.contaId > 0 && mdblistauth_usuario_id_travado() == cic.contaId) {
      cic.retrato.invalidado = 1;
      cic.retrato.inicializado = 0;
      falhou = 0;
      proximoOkAbs = 0;
      discoInvalidado = 1;
    }
    mdblistauth_escopo_destravar();
  }
  pthread_mutex_unlock(&trava);
}

void mdblistciclo_invalidar_balde(const MbaEscopo *escopo, int assistidos, int playback, int notas) {
  char nome[208];
  if (!escopo || (!assistidos && !playback && !notas) || !mdblistauth_escopo_atual(escopo)) return;
  pthread_mutex_lock(&trava);
  while (fioVivo && !fioPronto) pthread_cond_wait(&cicloConcluido, &trava);
  if (cic.escopoValido &&
      cic.escopo.perfil == escopo->perfil &&
      cic.escopo.geracao == escopo->geracao &&
      cic.escopo.sessao == escopo->sessao &&
      mdblistauth_escopo_travar(escopo, nome, sizeof nome)) {
    if (cic.contaId > 0 && mdblistauth_usuario_id_travado() == cic.contaId) {
      if (assistidos) cic.retrato.bucketAssistidos = 1;
      if (playback) cic.retrato.bucketPlayback = 1;
      if (notas) cic.retrato.bucketNotas = 1;
      falhou = 0;
      proximoOkAbs = 0;
    }
    mdblistauth_escopo_destravar();
  }
  pthread_mutex_unlock(&trava);
}

int mdblistciclo_remover_playback(const MbaEscopo *escopo, const MdbIds *ids,
                                  int season, int episode) {
  char nome[208];
  int ok = 0;
  if (!escopo || !ids || !mdblistauth_escopo_atual(escopo)) return 0;
  pthread_mutex_lock(&trava);
  while (fioVivo && !fioPronto) pthread_cond_wait(&cicloConcluido, &trava);
  if (!cic.escopoValido ||
      cic.escopo.perfil != escopo->perfil ||
      cic.escopo.geracao != escopo->geracao ||
      cic.escopo.sessao != escopo->sessao ||
      !mdblistauth_escopo_travar(escopo, nome, sizeof nome)) {
    pthread_mutex_unlock(&trava);
    return 0;
  }
  if (cic.contaId > 0 && mdblistauth_usuario_id_travado() == cic.contaId) {
    int i, nw = 0, mudou = 0;
    for (i = 0; i < cic.retrato.nPlayback; i++) {
      const MdbTrackLinha *r = &cic.retrato.playback[i];
      int casa = mdbrecibo_casa(&r->ids, ids) &&
                 (season < 0 || (r->season == season && r->episode == episode));
      if (casa) { mudou = 1; continue; }
      cic.retrato.playback[nw++] = *r;
    }
    if (mudou) {
      cic.retrato.nPlayback = nw;
      if (!retratoGravar(&cic.retrato, nome, mdblistauth_vinculo_travado()))
        discoInvalidado = 1;
    }
    ok = 1;
  }
  mdblistauth_escopo_destravar();
  pthread_mutex_unlock(&trava);
  return ok;
}

static int notaCasa(const MdbSyncNota *a, const MdbSyncNota *b) {
  if (a->tipo != b->tipo || !mdbrecibo_casa(&a->ids, &b->ids)) return 0;
  if (a->tipo != MDBT_EPISODE) return 1;
  if (a->epTmdb > 0 && a->epTmdb == b->epTmdb) return 1;
  if (a->epTvdb > 0 && a->epTvdb == b->epTvdb) return 1;
  return a->season == b->season && a->episode == b->episode;
}

int mdblistciclo_aplicar_nota(const MbaEscopo *escopo, const MdbSyncNota *nota, int remover) {
  char nome[208];
  int ok = 0;
  if (!escopo || !nota || !mdblistauth_escopo_atual(escopo)) return 0;
  pthread_mutex_lock(&trava);
  while (fioVivo && !fioPronto) pthread_cond_wait(&cicloConcluido, &trava);
  if (!cic.escopoValido ||
      cic.escopo.perfil != escopo->perfil ||
      cic.escopo.geracao != escopo->geracao ||
      cic.escopo.sessao != escopo->sessao ||
      !mdblistauth_escopo_travar(escopo, nome, sizeof nome)) {
    pthread_mutex_unlock(&trava);
    return 0;
  }
  if (cic.contaId > 0 && mdblistauth_usuario_id_travado() == cic.contaId && cic.retrato.notas) {
    int i, nn = 0;
    size_t cap = (size_t)cic.retrato.nNotas + (remover ? 0 : 1);
    MdbSyncNota *arr = malloc((cap ? cap : 1) * sizeof *arr);
    if (!arr) {
      cic.retrato.bucketNotas = 1;
    } else {
      for (i = 0; i < cic.retrato.nNotas; i++) {
        if (!notaCasa(&cic.retrato.notas[i], nota)) arr[nn++] = cic.retrato.notas[i];
      }
      if (!remover) arr[nn++] = *nota;
      free(cic.retrato.notas);
      cic.retrato.notas = arr;
      cic.retrato.nNotas = nn;
      if (!retratoGravar(&cic.retrato, nome, mdblistauth_vinculo_travado()))
        discoInvalidado = 1;
      ok = 1;
    }
  }
  mdblistauth_escopo_destravar();
  pthread_mutex_unlock(&trava);
  return ok;
}

static int linhaCasaAlvo(const MdbTrackLinha *r, const MdbAlvo *t) {
  MdbTrackTipo tt = t->episodio ? MDBT_EPISODE : MDBT_MOVIE;
  return r->tipo == tt && r->season == t->season && r->episode == t->episode &&
         mdbrecibo_casa(&r->ids, &t->ids);
}

int mdblistciclo_aplicar_historico(const MbaEscopo *escopo, const MdbAlvo *alvos, int nAlvos,
                                   const MdbAlvo *confirmados, int nConf,
                                   int remove, int completo, int precisaSnapshot) {
  char nome[208];
  int ok = 0;
  if (!escopo || !alvos || nAlvos < 0 || !mdblistauth_escopo_atual(escopo)) return 0;
  pthread_mutex_lock(&trava);
  while (fioVivo && !fioPronto) pthread_cond_wait(&cicloConcluido, &trava);
  if (!cic.escopoValido ||
      cic.escopo.perfil != escopo->perfil ||
      cic.escopo.geracao != escopo->geracao ||
      cic.escopo.sessao != escopo->sessao ||
      !mdblistauth_escopo_travar(escopo, nome, sizeof nome)) {
    pthread_mutex_unlock(&trava);
    return 0;
  }
  if (cic.contaId > 0 && mdblistauth_usuario_id_travado() == cic.contaId) {
    const MdbAlvo *remList = (remove && completo) ? alvos : confirmados;
    int nRem = (remove && completo) ? nAlvos : nConf;
    size_t waCap = (size_t)cic.retrato.nAssistidos + (size_t)(remove ? 0 : nConf);
    MdbTrackLinha *wa = malloc((waCap ? waCap : 1) * sizeof *wa);
    MdbTrackLinha *pb = malloc((cic.retrato.nPlayback ? (size_t)cic.retrato.nPlayback : 1) * sizeof *pb);
    if (!wa || !pb) {
      free(wa); free(pb);
      cic.retrato.bucketAssistidos = 1;
      falhou = 0; proximoOkAbs = 0;
    } else {
      int na = 0, np = 0, pbMudou = 0;
      for (int i = 0; i < cic.retrato.nAssistidos; i++) {
        int drop = 0;
        for (int j = 0; j < nRem; j++) {
          if (linhaCasaAlvo(&cic.retrato.assistidos[i], &remList[j])) { drop = 1; break; }
        }
        if (!drop) wa[na++] = cic.retrato.assistidos[i];
      }
      if (!remove) {
        for (int j = 0; j < nConf; j++) {
          MdbTrackLinha ln;
          memset(&ln, 0, sizeof ln);
          ln.tipo = confirmados[j].episodio ? MDBT_EPISODE : MDBT_MOVIE;
          ln.ids = confirmados[j].ids;
          ln.season = confirmados[j].episodio ? confirmados[j].season : -1;
          ln.episode = confirmados[j].episodio ? confirmados[j].episode : -1;
          ln.epTmdb = confirmados[j].epTmdb;
          ln.epTvdb = confirmados[j].epTvdb;
          ln.progress = 100.0;
          ln.updatedAtMs = confirmados[j].watchedAtMs;
          wa[na++] = ln;
        }
      }
      for (int i = 0; i < cic.retrato.nPlayback; i++) {
        int drop = 0;
        if (!remove) {
          for (int j = 0; j < nAlvos; j++) {
            if (linhaCasaAlvo(&cic.retrato.playback[i], &alvos[j])) { drop = 1; break; }
          }
        }
        if (drop) pbMudou = 1;
        else pb[np++] = cic.retrato.playback[i];
      }
      MdbTrackLinha *normA = NULL, *normP = NULL;
      int nNormA = 0, nNormP = 0;
      if (mdblistsync_normalizar(wa, na, pb, np, &normA, &nNormA, &normP, &nNormP) < 0) {
        free(wa); free(pb);
        cic.retrato.bucketAssistidos = 1;
        falhou = 0; proximoOkAbs = 0;
      } else {
        free(wa); free(pb);
        free(cic.retrato.assistidos); cic.retrato.assistidos = normA; cic.retrato.nAssistidos = nNormA;
        free(cic.retrato.playback); cic.retrato.playback = normP; cic.retrato.nPlayback = nNormP;
        if (precisaSnapshot) cic.retrato.bucketAssistidos = 1;
        if (pbMudou) cic.retrato.bucketPlayback = 1;
        if (precisaSnapshot || pbMudou) { falhou = 0; proximoOkAbs = 0; }
        idirmaos_limpar("mdblist");
        mdbtrack_registrar_irmaos(cic.retrato.assistidos, cic.retrato.nAssistidos,
                                  cic.retrato.playback, cic.retrato.nPlayback);
        if (!retratoGravar(&cic.retrato, nome, mdblistauth_vinculo_travado()))
          discoInvalidado = 1;
        ok = 1;
      }
    }
  }
  mdblistauth_escopo_destravar();
  pthread_mutex_unlock(&trava);
  return ok;
}

// Devolve 0 se o arquivo do dono/perfil nao existe ou nao tem cabecalho.
static int retratoCarregar(MdbSyncRetrato *r, const char *nome, const char *id) {
  char *texto, *p;
  int valido = 0;
  if (!r || !id || strlen(id) != 32) return 0;
  texto = dados_ler(nome);
  if (!texto) return 0;
  mdblistsync_retrato_limpar(r);
  memset(r, 0, sizeof *r);
  r->watermarkMs = -1;
  p = texto;
  while (p && *p) {
    char *fim = strchr(p, '\n');
    char *campos[10];
    int nc = 0;
    char *c = p;
    if (fim) *fim = 0;
    p = fim ? fim + 1 : NULL;
    { size_t n = strlen(c);
      if (n && c[n - 1] == '\r') c[n - 1] = 0; }
    while (nc < 10) {
      char *tab = strchr(c, '\t');
      campos[nc++] = c;
      if (!tab) break;
      *tab = 0;
      c = tab + 1;
    }
    if (nc < 1) continue;
    if (!strcmp(campos[0], "c")) {
      if (valido || nc != 6 || strcmp(campos[5], id)) { valido = 0; break; }
      valido = 1;
      r->inicializado = atoi(campos[1]);
      r->watermarkMs = strtoll(campos[2], NULL, 10);
      r->checadoEmMs = strtoll(campos[3], NULL, 10);
      r->contaId = strtoll(campos[4], NULL, 10);
    } else if (!valido) { break;
    } else if (valido && (!strcmp(campos[0], "a") || !strcmp(campos[0], "p")) && nc >= 8) {
      MdbTrackLinha l;
      MdbTrackLinha *novo;
      memset(&l, 0, sizeof l);
      l.tipo = (MdbTrackTipo)atoi(campos[1]);
      idsDeLinha(campos[2], &l.ids);
      l.season = atoi(campos[3]);
      l.episode = atoi(campos[4]);
      l.progress = strtod(campos[5], NULL);
      l.updatedAtMs = strtoll(campos[6], NULL, 10);
      snprintf(l.title, sizeof l.title, "%s", campos[7]);
      if (campos[0][0] == 'a') {
        novo = realloc(r->assistidos, (size_t)(r->nAssistidos + 1) * sizeof *novo);
        if (!novo) { valido = 0; break; }
        r->assistidos = novo;
        r->assistidos[r->nAssistidos++] = l;
      } else {
        novo = realloc(r->playback, (size_t)(r->nPlayback + 1) * sizeof *novo);
        if (!novo) { valido = 0; break; }
        r->playback = novo;
        r->playback[r->nPlayback++] = l;
      }
    } else if (valido && !strcmp(campos[0], "d") && nc >= 4) {
      MdbTrackDrop d;
      MdbTrackDrop *novo;
      memset(&d, 0, sizeof d);
      idsDeLinha(campos[2], &d.ids);
      d.season = atoi(campos[3]);
      novo = realloc(r->drops, (size_t)(r->nDrops + 1) * sizeof *novo);
      if (!novo) { valido = 0; break; }
      r->drops = novo;
      r->drops[r->nDrops++] = d;
    } else if (valido && !strcmp(campos[0], "n") && nc >= 9) {
      MdbSyncNota n;
      MdbSyncNota *novo;
      memset(&n, 0, sizeof n);
      n.tipo = (MdbTrackTipo)atoi(campos[1]);
      idsDeLinha(campos[2], &n.ids);
      n.season = atoi(campos[3]);
      n.episode = atoi(campos[4]);
      n.nota = strtod(campos[5], NULL);
      snprintf(n.ratedAt, sizeof n.ratedAt, "%s", campos[6]);
      n.epTmdb = strtol(campos[7], NULL, 10);
      n.epTvdb = strtol(campos[8], NULL, 10);
      novo = realloc(r->notas, (size_t)(r->nNotas + 1) * sizeof *novo);
      if (!novo) { valido = 0; break; }
      r->notas = novo;
      r->notas[r->nNotas++] = n;
    } else if (!strcmp(campos[0], "a") || !strcmp(campos[0], "p") ||
               !strcmp(campos[0], "d") || !strcmp(campos[0], "n")) {
      // A recognized but truncated record must not become a fresh snapshot.
      valido = 0;
      break;
    }
  }
  free(texto);
  if (!valido) { mdblistsync_retrato_limpar(r); memset(r, 0, sizeof *r); }
  return valido && r->inicializado;
}

// ------------------------------------------------------------------- o fio

// O fio TOMA o retrato emprestado: zera os ponteiros de cic.retrato sob a
// trava e devolve um retrato novo (publicacao) ou o MESMO retrato (falha
// ainda no escopo) — nunca ha dois donos dos mesmos arrays nem retrato
// perdido no caminho. Falha fora do escopo descarta tudo: os dados eram de
// outra conta/perfil.
static void *fioCiclo(void *u) {
  MdbSyncRetrato anterior, novo;
  MdbSyncTransporte t;
  MbaEscopo escopo;
  long long agoraMs;
  (void)u;
  int rc, pegou = 0, publicou = 0, guardado = 0;
  char nomeGuardado[208];
  MdbTrackLinha *ass = NULL, *pb = NULL;
  int nAss = 0, nPb = 0;
  memset(&anterior, 0, sizeof anterior);
  memset(&novo, 0, sizeof novo); // sync may fail before publishing an output
  anterior.watermarkMs = -1;
  pthread_mutex_lock(&trava);
  agoraMs = inicioFio;
  if (cic.carregou) {
    anterior = cic.retrato;
    memset(&cic.retrato, 0, sizeof cic.retrato);
    cic.retrato.watermarkMs = -1;
    pegou = 1;
  }
  t = transporteFio;
  escopo = escopoFio;
  pthread_mutex_unlock(&trava);

  rc = mdblistsync_sincronizar(&t, pegou ? &anterior : NULL, notasFio, agoraMs,
                               contaFio, &novo);
  if (rc != 0) mdblistsync_retrato_limpar(&novo);

  pthread_mutex_lock(&trava);
  if (notasGeracaoFio != notasGeracao) {
    // A stale worker may finish after a different profile has already loaded
    // its own snapshot. Only invalidate the worker's original auth scope.
    if (cic.escopoValido && cic.escopo.perfil == escopo.perfil &&
        cic.escopo.geracao == escopo.geracao && cic.escopo.sessao == escopo.sessao &&
        cic.contaId == contaFio) {
      cic.carregou = 0; discoInvalidado = 1;
    }
  } else if (perfilFio == cic.perfil &&
      (guardado = mdblistauth_escopo_travar(&escopo, nomeGuardado, sizeof nomeGuardado)) &&
      mdblistauth_usuario_id_travado() == contaFio) {
    if (rc == 0) {
      mdblistsync_retrato_limpar(&cic.retrato);   // so o espaco do emprestimo
      cic.retrato = novo;                          // arrays mudam de dono
      ass = novo.assistidos; nAss = novo.nAssistidos;
      pb = novo.playback; nPb = novo.nPlayback;
      memset(&novo, 0, sizeof novo);
      cic.carregou = 1;
      discoInvalidado = 0;
      falhou = 0;
      proximoOkAbs = 0;
      notasForcar = 0;
      if (!retratoGravar(&cic.retrato, nomeGuardado, mdblistauth_vinculo_travado()))
        discoInvalidado = 1;
      publicou = 1;
    } else {
      falhou = 1;
      proximoOkAbs = agoraMs + MDBL_RECUO_MS;
      if (pegou) {                                 // devolve o emprestado
        mdblistsync_retrato_limpar(&cic.retrato);
        cic.retrato = anterior;
        memset(&anterior, 0, sizeof anterior);
        pegou = 0;
      }
    }
  }
  if (!publicou) mdblistsync_retrato_limpar(&novo);
  if (pegou) mdblistsync_retrato_limpar(&anterior);
  // Os arrays pertencem ao retrato: mantenha a trava ate o produtor terminar.
  if (publicou) {
    idirmaos_limpar("mdblist");
    mdbtrack_registrar_irmaos(ass, nAss, pb, nPb);
  }
  if (guardado) mdblistauth_escopo_destravar();
  fioPronto = 1;
  pthread_cond_broadcast(&cicloConcluido);
  pthread_mutex_unlock(&trava);
  return NULL;
}

static void soltarTravado(long long agoraMs, const MbaEscopo *validado, long conta) {
  if (fioVivo) return;
  fioPronto = 0;
  perfilFio = cic.perfil;
  if (transporteDado) {
    mdblistauth_escopo(&escopoFio);
    transporteFio = transporteReal;
  } else {
    // Escopo NOVO a cada lancamento: reconnect ou troca de perfil invalida
    // o escopo velho e a publicacao dele.
    transporteFio = mdblistrede_transporte(&escopoFio);
  }
  escopoFio = *validado; // transport ctx points to this same captured scope
  contaFio = (long long)conta;
  inicioFio = agoraMs;
  notasFio = notasAtual;
  notasGeracaoFio = notasGeracao;
  if (pthread_create(&fio, NULL, fioCiclo, NULL) == 0) {
    pthread_detach(fio);
    fioVivo = 1;
  }
}

static void recolherSeProntoTravado(void) {
  if (fioVivo && fioPronto) { fioVivo = 0; fioPronto = 0; }
}

void mdblistciclo_passo(unsigned agoraMs) {
  int ciclos, mudou, lerDisco;
  long conta;
  long long checado, agora;
  MbaEscopo atual;
  char nome[208];
  (void)agoraMs;
  mdblistciclo_notas(ajustes_ratings_fonte() == 3);
  pthread_mutex_lock(&trava);
  recolherSeProntoTravado();
  if (!mdblistauth_escopo(&atual) ||
      !mdblistauth_escopo_travar(&atual, nome, sizeof nome)) {
    if (escopoAnteriorConhecido) discoInvalidado = 1;
    if (cic.escopoValido) idirmaos_limpar("mdblist");
    mdblistsync_retrato_limpar(&cic.retrato);
    memset(&cic, 0, sizeof cic);
    cic.perfil = -1;
    proximoOkAbs = 0; falhou = 0;
    pthread_mutex_unlock(&trava);
    return;
  }
  conta = mdblistauth_usuario_id_travado();
  mudou = cic.escopoValido &&
    (cic.escopo.perfil != atual.perfil || cic.escopo.geracao != atual.geracao ||
     cic.escopo.sessao != atual.sessao || cic.contaId != conta);
  if (mudou) discoInvalidado = 1;
  lerDisco = !cic.escopoValido && !discoInvalidado;
  escopoAnteriorConhecido = 1;
  if (mudou || cic.perfil != atual.perfil) {
    idirmaos_limpar("mdblist");
    mdblistsync_retrato_limpar(&cic.retrato);
    memset(&cic, 0, sizeof cic);
    cic.perfil = atual.perfil;
    proximoOkAbs = 0; falhou = 0;
  }
  cic.escopo = atual; cic.escopoValido = 1; cic.contaId = conta;
  if (!cic.carregou && lerDisco && conta > 0 && atual.perfil > 0) {
    cic.carregou = retratoCarregar(&cic.retrato, nome, mdblistauth_vinculo_travado());
    if (cic.carregou && cic.retrato.contaId != conta) {
      mdblistsync_retrato_limpar(&cic.retrato);
      memset(&cic.retrato, 0, sizeof cic.retrato);
      cic.carregou = 0;
    }
    if (cic.carregou && !notasAtual) {
      free(cic.retrato.notas); cic.retrato.notas = NULL; cic.retrato.nNotas = 0;
    }
    if (cic.carregou) {
      idirmaos_limpar("mdblist");
      mdbtrack_registrar_irmaos(cic.retrato.assistidos, cic.retrato.nAssistidos,
                                cic.retrato.playback, cic.retrato.nPlayback);
    }
  }
  checado = cic.retrato.checadoEmMs;
  ciclos = cic.retrato.inicializado;
  mdblistauth_escopo_destravar();
  if (atual.perfil <= 0 || fioVivo) { pthread_mutex_unlock(&trava); return; }
  agora = agoraMuro();
  if (falhou && proximoOkAbs && agora < proximoOkAbs) { pthread_mutex_unlock(&trava); return; }
  if (ciclos && !cic.retrato.invalidado && !cic.retrato.bucketAssistidos &&
      !cic.retrato.bucketPlayback && !cic.retrato.bucketNotas &&
      !notasForcar && !falhou && checado > 0 && agora - checado < MDBL_TTL_MS) {
    pthread_mutex_unlock(&trava);
    return;
  }
  soltarTravado(agora, &atual, conta);
  pthread_mutex_unlock(&trava);
}
