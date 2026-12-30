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
#include "dados.h"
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
} MdbCicloEstado;

static MdbCicloEstado cic = { .perfil = -1 };
static MdbSyncTransporte transporteReal;   // modelo de producao (rede)
static MdbSyncTransporte transporteFio;    // copia do lancamento em curso
static MbaEscopo escopoFio;                // escopo capturado no lancamento
static long long contaFio;                 // id da conta capturado no lancamento
static int transporteDado;                 // 1 = teste injetou
static pthread_mutex_t trava = PTHREAD_MUTEX_INITIALIZER;
static pthread_t fio;
static int fioVivo, fioPronto, falhou;
static long long proximoOkAbs;             // recuo pos-falha (ms de parede)
static int perfilFio;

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
    mdblistsync_retrato_limpar(&cic.retrato);
    memset(&cic, 0, sizeof cic);
    cic.perfil = perfil;
    proximoOkAbs = 0;
    falhou = 0;
  }
  pthread_mutex_unlock(&trava);
}

int mdblistciclo_inicializado(void) {
  pthread_mutex_lock(&trava);
  int r = cic.carregou && cic.retrato.inicializado;
  pthread_mutex_unlock(&trava);
  return r;
}

long long mdblistciclo_checado_em(void) {
  pthread_mutex_lock(&trava);
  long long r = cic.retrato.checadoEmMs;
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

static int retratoGravar(const MdbSyncRetrato *r, int perfil) {
  char nome[208], linha[512];
  Buf b = { 0, 0, 0 };
  int i, ok = 1;
  snprintf(linha, sizeof linha, "c\t%d\t%lld\t%lld\t%lld\n", r->inicializado,
           (long long)r->watermarkMs, (long long)r->checadoEmMs, (long long)r->contaId);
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
    mdblistauth_arquivo(nome, sizeof nome, perfil, "-retrato");
    ok = dados_gravar(nome, b.s ? b.s : "");
  }
  free(b.s);
  return ok;
}

// Devolve 0 se o arquivo do dono/perfil nao existe ou nao tem cabecalho.
static int retratoCarregar(MdbSyncRetrato *r, int perfil) {
  char nome[208];
  char *texto, *p;
  if (!r) return 0;
  mdblistauth_arquivo(nome, sizeof nome, perfil, "-retrato");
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
    if (!strcmp(campos[0], "c") && nc >= 5) {
      r->inicializado = atoi(campos[1]);
      r->watermarkMs = strtoll(campos[2], NULL, 10);
      r->checadoEmMs = strtoll(campos[3], NULL, 10);
      r->contaId = strtoll(campos[4], NULL, 10);
    } else if ((!strcmp(campos[0], "a") || !strcmp(campos[0], "p")) && nc >= 8) {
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
        if (!novo) break;
        r->assistidos = novo;
        r->assistidos[r->nAssistidos++] = l;
      } else {
        novo = realloc(r->playback, (size_t)(r->nPlayback + 1) * sizeof *novo);
        if (!novo) break;
        r->playback = novo;
        r->playback[r->nPlayback++] = l;
      }
    } else if (!strcmp(campos[0], "d") && nc >= 4) {
      MdbTrackDrop d;
      MdbTrackDrop *novo;
      memset(&d, 0, sizeof d);
      idsDeLinha(campos[2], &d.ids);
      d.season = atoi(campos[3]);
      novo = realloc(r->drops, (size_t)(r->nDrops + 1) * sizeof *novo);
      if (!novo) break;
      r->drops = novo;
      r->drops[r->nDrops++] = d;
    } else if (!strcmp(campos[0], "n") && nc >= 9) {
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
      if (!novo) break;
      r->notas = novo;
      r->notas[r->nNotas++] = n;
    }
  }
  free(texto);
  return r->inicializado;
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
  long long agoraMs = (long long)(uintptr_t)u;
  int rc, pegou = 0, publicou = 0;
  MdbTrackLinha *ass = NULL, *pb = NULL;
  int nAss = 0, nPb = 0;
  memset(&anterior, 0, sizeof anterior);
  anterior.watermarkMs = -1;
  pthread_mutex_lock(&trava);
  if (cic.carregou) {
    anterior = cic.retrato;
    memset(&cic.retrato, 0, sizeof cic.retrato);
    cic.retrato.watermarkMs = -1;
    pegou = 1;
  }
  t = transporteFio;
  escopo = escopoFio;
  pthread_mutex_unlock(&trava);

  rc = mdblistsync_sincronizar(&t, pegou ? &anterior : NULL, 1, agoraMs,
                               contaFio, &novo);
  if (rc != 0) mdblistsync_retrato_limpar(&novo);

  pthread_mutex_lock(&trava);
  if (perfilFio == cic.perfil && mdblistauth_escopo_atual(&escopo) &&
      mdblistauth_ligado()) {
    if (rc == 0) {
      mdblistsync_retrato_limpar(&cic.retrato);   // so o espaco do emprestimo
      cic.retrato = novo;                          // arrays mudam de dono
      ass = novo.assistidos; nAss = novo.nAssistidos;
      pb = novo.playback; nPb = novo.nPlayback;
      memset(&novo, 0, sizeof novo);
      cic.carregou = 1;
      falhou = 0;
      proximoOkAbs = 0;
      retratoGravar(&cic.retrato, cic.perfil);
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
  fioPronto = 1;
  pthread_mutex_unlock(&trava);
  // Os irmaos do calendario saem de qualquer ciclo publicado no escopo valido
  // (T135) — nunca antes de validar perfil/escopo/vinculo.
  if (publicou) mdbtrack_registrar_irmaos(ass, nAss, pb, nPb);
  return NULL;
}

static void soltarTravado(long long agoraMs) {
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
  contaFio = (long long)mdblistauth_usuario_id();
  if (pthread_create(&fio, NULL, fioCiclo, (void *)(uintptr_t)agoraMs) == 0) {
    pthread_detach(fio);
    fioVivo = 1;
  }
}

static void recolherSeProntoTravado(void) {
  if (fioVivo && fioPronto) { fioVivo = 0; fioPronto = 0; }
}

void mdblistciclo_passo(unsigned agoraMs) {
  int ligado, perfil, ciclos;
  long long checado, agora;
  (void)agoraMs;
  pthread_mutex_lock(&trava);
  recolherSeProntoTravado();
  perfil = mdblistauth_perfil();
  if (cic.perfil != perfil) {
    mdblistsync_retrato_limpar(&cic.retrato);
    memset(&cic, 0, sizeof cic);
    cic.perfil = perfil;
    proximoOkAbs = 0;
    falhou = 0;
  }
  if (!cic.carregou && perfil > 0) cic.carregou = retratoCarregar(&cic.retrato, perfil);
  ligado = mdblistauth_ligado();
  checado = cic.retrato.checadoEmMs;
  ciclos = cic.retrato.inicializado;
  if (!ligado || perfil <= 0 || fioVivo) { pthread_mutex_unlock(&trava); return; }
  agora = agoraMuro();
  // Recuo depois de falha (o Retry-After do web, minimo 60 s).
  if (falhou && proximoOkAbs && agora < proximoOkAbs) { pthread_mutex_unlock(&trava); return; }
  // TTL de 15 min entre ciclos bons, medido no checkedAt guardado.
  if (ciclos && !falhou && checado > 0 && agora - checado < MDBL_TTL_MS) {
    pthread_mutex_unlock(&trava);
    return;
  }
  soltarTravado(agora);
  pthread_mutex_unlock(&trava);
}
