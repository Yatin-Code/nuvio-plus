#include "arteurl.h"
#include "contapend.h"
#include "contacache.h"
#include "jfid.h"
#include "mdblistauth.h"
#define NV_DUBLE_SESSAO
#define NV_CONTAPEND_PRODUCER
#include "perfisessao.h"
#include "visto.h"
#include "sessao.h"
#include "nuvem.h"
#include "perfis.h"
#include "dados.h"
#include "js.h"
#include "jsw.h"
#include <errno.h>
#include <math.h>
#include <ctype.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef int (*CpEnvio)(const char *, const char *, const VistoPar *, int, int,
                       int, const int *, int);
static CpEnvio cpEnvio;
static int contapend_reenviar_existe(void) { return cpEnvio != NULL; }
void contapend_reenviar_com(int (*f)(const char *, const char *, const VistoPar *,
                                     int, int, int, const int *, int)) {
  cpEnvio = f;
}
#include <time.h>

// Mesmo prototipo que contalib.c e app.c usam; mora em catalogo.c.
extern void cat_historico_definir_id(const char *imdb, const char *tipo, int visto);

// Lote por RPC de vistos. O web manda ate 5000 num corpo so; 200 deixa o corpo
// abaixo de ~30 KB e uma falha custa pouco para repetir.
#define CP_LOTE 200
// Paginas de sync_pull_library no ler-mesclar-escrever: o mesmo 500 do web.
// Sem teto de ultima pagina NAO HA PUSH — uma lista que nao coube inteira nao
// pode ser a base de um push que substitui a remota.
#define CP_PAG 500
#define CP_PAGS 40

typedef struct {
  char sup;            // 'V' visto, 'L' lista (biblioteca/Salvos)
  char op;             // '+' marca/salva, '-' desmarca/tira
  char conf;           // 1 = a conta ja respondeu 2xx (fica ate a poda)
  int  perfil;
  char id[24];
  char tipo[8];
  int  temp, ep;       // 0/0 = titulo inteiro (season/episode nulos)
  long long ms;        // quando a pessoa fez o gesto
  long long confMs;
  unsigned long long revision;  // Local library snapshot identity, independent of wall time.
  char nome[160];
  int destinos;       // Pending watched destinations; zero keeps local evidence.
  int status;
  long long statusMs;
  char poster[NV_ARTE_URL_MAX];   // o de CatItem.poster (#433); o arquivo e texto com TAB
} Ent;

static pthread_mutex_t trava = PTHREAD_MUTEX_INITIALIZER;
static Ent *ents;
// Protected by trava. Reloaded records get fresh identities so an in-flight
// reply cannot acknowledge a replacement, even after a clock rollback.
static unsigned long long libraryRevision;
static int nEnt, capEnt, carregado;
static char usuario[80];
static long long (*relogio)(void);
static int semFio;

// ---------------------------------------------------------------- base

long long contapend_agora_ms(void) {
  struct timespec ts;
  if (relogio) return relogio();
  clock_gettime(CLOCK_REALTIME, &ts);
  return (long long)ts.tv_sec * 1000LL + ts.tv_nsec / 1000000;
}
void contapend_relogio(long long (*f)(void)) { relogio = f; }
void contapend_sem_fio(int sim) { semFio = sim; }

static int ok2xx(const char *r, int st) { return r && st >= 200 && st < 300; }

// Vistos: o id do titulo e tudo antes do primeiro ':' (a regra de syncprog.c e
// vistoep.c). Lista: so o sufixo ":<temp>:<ep>" em digitos sai — "tmdb:55" e
// um id inteiro (a regra de salvos_id_titulo).
static void idVisto(const char *s, char *d, size_t tam) {
  size_t k = 0;
  d[0] = 0;
  if (!s) return;
#ifdef NV_TPK_NUVIO_HOME
  // Entity Browse uses a stable `tmdb:<numeric-id>` watched key. Keep that
  // whole title id; ordinary provider ids still stop at the first colon
  // (episode suffixes such as `tt1234567:1:2` keep their old behavior).
  if (!strncmp(s, "tmdb:", 5)) {
    for (k = 5; s[k] && isdigit((unsigned char)s[k]); k++);
    if (k == 5 || (s[k] && s[k] != ':') || k >= tam) return;
    memcpy(d, s, k);
    d[k] = 0;
    return;
  }
#endif
  while (s[k] && s[k] != ':' && k + 1 < tam) { d[k] = s[k]; k++; }
  d[k] = 0;
}
static void idLista(const char *s, char *d, size_t tam) {
  const char *a, *b;
  size_t n;
  d[0] = 0;
  if (!s) return;
  n = strlen(s);
  b = strrchr(s, ':');
  if (b && b > s && b[1] && isdigit((unsigned char)b[1])) {
    const char *q = b + 1;
    while (*q && isdigit((unsigned char)*q)) q++;
    if (!*q) {
      a = b - 1;
      while (a > s && isdigit((unsigned char)*a)) a--;
      if (*a == ':' && a < b - 1) n = (size_t)(a - s);
    }
  }
  if (n + 1 > tam) n = tam - 1;
  memcpy(d, s, n);
  d[n] = 0;
}

static void limpo(char *d, size_t tam, const char *s) {
  size_t k = 0;
  if (!s) s = "";
  while (s[k] && k + 1 < tam) {
    d[k] = (s[k] == '\t' || s[k] == '\n' || s[k] == '\r') ? ' ' : s[k];
    k++;
  }
  d[k] = 0;
}

static void nomeArquivo(char *d, size_t tam) {
  char u[64];
  size_t k = 0, j = 0;
  while (usuario[k] && j + 1 < sizeof u) {
    char c = usuario[k++];
    if (isalnum((unsigned char)c) || c == '-') u[j++] = c;
  }
  u[j] = 0;
  snprintf(d, tam, "conta-pend-%s.txt", u[0] ? u : "anon");
}

// So com a trava.
static int gravar(void) {
  char arq[128], *buf, *p;
  size_t tam = 64;
  int i;
  for (i = 0; i < nEnt; i++) tam += sizeof(Ent) + 64;   // linha <= campos + TABs
  buf = (char *)malloc(tam);
  int ok;
  if (!buf) return 0;
  p = buf;
  *p = 0;
  for (i = 0; i < nEnt; i++) {
    const Ent *e = &ents[i];
    int k = snprintf(p, tam - (size_t)(p - buf),
                     "%c\t%c\t%d\t%d\t%s\t%s\t%d\t%d\t%lld\t%lld\t%s\t%s\t%d\t%d\t%lld\n",
                     e->sup, e->op, e->conf, e->perfil, e->id, e->tipo,
                     e->temp, e->ep, e->ms, e->confMs, e->nome, e->poster, e->destinos,
                     e->status, e->statusMs);
    if (k < 0 || (size_t)k >= tam - (size_t)(p - buf)) break;
    p += k;
  }
  nomeArquivo(arq, sizeof arq);
  if (nEnt) ok = dados_gravar(arq, buf);
  else ok = dados_apagar(arq);
  free(buf);
  return ok;
}

static int caber(int n) {
  Ent *x;
  int novo;
  if (n <= capEnt) return 1;
  novo = capEnt ? capEnt * 2 : 64;
  while (novo < n) novo *= 2;
  if (novo > CONTAPEND_MAX) novo = CONTAPEND_MAX;
  if (novo < n) return 0;
  x = (Ent *)realloc(ents, sizeof *x * (size_t)novo);
  if (!x) return 0;
  ents = x;
  capEnt = novo;
  return 1;
}

static void lerArquivo(void) {
  char arq[128], *b, *linha;
  nomeArquivo(arq, sizeof arq);
  b = dados_ler(arq);
  if (!b) return;
  for (linha = b; linha && *linha;) {
    char *fim = strchr(linha, '\n'), *c[15];
    int k = 0;
    if (fim) *fim = 0;
    c[k++] = linha;
    { char *q;
      for (q = linha; *q && k < 15; q++) if (*q == '\t') { *q = 0; c[k++] = q + 1; } }
    if (k >= 10 && (c[0][0] == 'V' || c[0][0] == 'L') &&
        (c[1][0] == '+' || c[1][0] == '-') && c[4][0] && caber(nEnt + 1)) {
      Ent *e = &ents[nEnt];
      memset(e, 0, sizeof *e);
      e->sup = c[0][0];
      e->op = c[1][0];
      e->conf = (char)(atoi(c[2]) ? 1 : 0);
      e->perfil = atoi(c[3]);
      snprintf(e->id, sizeof e->id, "%s", c[4]);
      snprintf(e->tipo, sizeof e->tipo, "%s", c[5]);
      e->temp = atoi(c[6]);
      e->ep = atoi(c[7]);
      e->ms = atoll(c[8]);
      e->confMs = atoll(c[9]);
      if (k > 10) snprintf(e->nome, sizeof e->nome, "%s", c[10]);
      if (k > 11) snprintf(e->poster, sizeof e->poster, "%s", c[11]);
      e->destinos = k > 12 ? atoi(c[12]) : (e->conf ? 0 : VISTO_CONTA);
      if (k > 14) {
        char *endStatus, *endMs;
        long s; long long ms;
        errno = 0; s = strtol(c[13], &endStatus, 10);
        if (!errno && endStatus != c[13] && !*endStatus && s >= SALVOS_PLANEJADO && s <= SALVOS_ABANDONADO) {
          errno = 0; ms = strtoll(c[14], &endMs, 10);
          if (!errno && endMs != c[14] && !*endMs && ms > 0) { e->status = (int)s; e->statusMs = ms; }
        }
      }
      if (!libstatus_nome(e->status) || e->statusMs <= 0) { e->status = 0; e->statusMs = 0; }
      if (e->sup == 'L') e->revision = ++libraryRevision;
      if (e->perfil > 0) nEnt++;
    }
    linha = fim ? fim + 1 : NULL;
  }
  free(b);
}

// So com a trava. 1 quando ha usuario logado e o jornal dele esta em memoria.
static int garantir(void) {
  const char *u;
  u = sessao_logada() ? sessao_usuario() : "";
  if (!u) u = "";
  if (carregado && !strcmp(usuario, u)) return 1;
  nEnt = 0;
  snprintf(usuario, sizeof usuario, "%s", u);
  carregado = 1;
  lerArquivo();
  if (nEnt) {
    int i, p = 0;
    for (i = 0; i < nEnt; i++) if (!ents[i].conf) p++;
    printf("[sync] jornal da conta: %d entradas, %d pendentes de envio\n", nEnt, p);
    fflush(stdout);
  }
  return 1;
}

static int achar(char sup, int perfil, const char *id, int t, int e) {
  int i;
  for (i = 0; i < nEnt; i++)
    if (ents[i].sup == sup && ents[i].perfil == perfil && ents[i].temp == t &&
        ents[i].ep == e && !strcmp(ents[i].id, id)) return i;
  return -1;
}

static void tirar(int i) {
  memmove(&ents[i], &ents[i + 1], sizeof *ents * (size_t)(nEnt - i - 1));
  nEnt--;
}

// So com a trava. Devolve 1 quando a entrada mudou.
static int registrar(char sup, int perfil, const char *id, const char *tipo,
                     int t, int e, char op, const char *nome,
                     const char *poster, long long ms) {
  int i = achar(sup, perfil, id, t, e);
  Ent *x;
  if (i >= 0) {
    // A MESMA INTENCAO AINDA PENDENTE nao muda nada. Confirmada, o gesto novo
    // sobe de novo: e idempotente na conta e e o que a pessoa pediu agora.
    if (ents[i].op == op && !ents[i].conf && sup != 'V') return 0;
    x = &ents[i];
  } else {
    if (nEnt >= CONTAPEND_MAX || !caber(nEnt + 1)) {
      // CHEIO: sai a confirmada mais velha; sem nenhuma, a nova e recusada e o
      // log diz. Nunca sai uma pendente — seria perder um gesto em silencio.
      int k, velho = -1;
      for (k = 0; k < nEnt; k++)
        if (ents[k].conf && (velho < 0 || ents[k].confMs < ents[velho].confMs)) velho = k;
      if (velho < 0) {
        printf("[sync] jornal da conta cheio (%d pendentes): gesto em %s nao "
               "entrou\n", nEnt, id);
        fflush(stdout);
        return 0;
      }
      tirar(velho);
    }
    x = &ents[nEnt++];
    memset(x, 0, sizeof *x);
    x->sup = sup;
    x->perfil = perfil;
    snprintf(x->id, sizeof x->id, "%s", id);
    x->temp = t;
    x->ep = e;
  }
  if (sup == 'L') x->revision = ++libraryRevision;
  x->op = op;
  if (sup == 'L' && op == '-') { x->status = 0; x->statusMs = 0; }
  x->conf = 0;
  x->destinos = VISTO_CONTA;
  x->confMs = 0;
  x->ms = ms;
  limpo(x->tipo, sizeof x->tipo, tipo && tipo[0] ? tipo : (sup == 'V' && e > 0 ? "series" : "movie"));
  if (strcmp(x->tipo, "series") && strcmp(x->tipo, "movie"))
    snprintf(x->tipo, sizeof x->tipo, "%s",
             (!strcmp(x->tipo, "show") || !strcmp(x->tipo, "tv")) ? "series" : "movie");
  limpo(x->nome, sizeof x->nome, nome);
  limpo(x->poster, sizeof x->poster, poster);
  return 1;
}

// ---------------------------------------------------------------- registro

int contapend_episodios(const char *imdb, const char *tipo,
                        const VistoPar *pares, int n, int visto) {
  char id[24];
  int i, k = 0, perfil = perfis_ativo();
  long long ms = contapend_agora_ms();
  if (jfid_e(imdb)) return 0;   // personal-server ids never sync to the account
  idVisto(imdb, id, sizeof id);
  if (!id[0] || !pares || n < 1 || perfil < 1 || !sessao_logada()) return 0;
  pthread_mutex_lock(&trava);
  if (garantir()) {
    for (i = 0; i < n; i++)
      if (pares[i].episodio > 0 && pares[i].temporada >= 0)
        k += registrar('V', perfil, id, tipo && tipo[0] ? tipo : "series",
                       pares[i].temporada, pares[i].episodio,
                       visto ? '+' : '-', "", "", ms);
    if (k) gravar();
  }
  pthread_mutex_unlock(&trava);
  return k;
}

int contapend_titulo(const char *imdb, const char *tipo, int visto) {
  char id[24];
  int k = 0, perfil = perfis_ativo();
  if (jfid_e(imdb)) return 0;   // personal-server ids never sync to the account
  idVisto(imdb, id, sizeof id);
  if (!id[0] || perfil < 1 || !sessao_logada()) return 0;
  pthread_mutex_lock(&trava);
  if (garantir()) {
    k = registrar('V', perfil, id, tipo && !strcmp(tipo, "series") ? "series" : "movie",
                  0, 0, visto ? '+' : '-', "", "", contapend_agora_ms());
    if (k) gravar();
  }
  pthread_mutex_unlock(&trava);
  return k;
}

int contapend_lista(const char *imdb, const char *tipo, const char *nome,
                    const char *poster, int salvo) {
  char id[24];
  int k = 0, perfil = perfis_ativo();
  if (jfid_e(imdb)) return 0;   // personal-server ids never sync to the account
  idLista(imdb, id, sizeof id);
  if (!id[0] || perfil < 1 || !sessao_logada()) return 0;
  pthread_mutex_lock(&trava);
  if (garantir()) {
    k = registrar('L', perfil, id, tipo, 0, 0, salvo ? '+' : '-',
                  nome, poster, contapend_agora_ms());
    if (k) gravar();
  }
  pthread_mutex_unlock(&trava);
  return k;
}

static int listaStatusNoEscopo(const char *imdb, const char *tipo, const char *nome,
                           const char *poster, int status, long long statusMs,
                           const char *dono, int perfil) {
  char id[24];
  int i, existed, nAntes;
  Ent anterior;
  if (!libstatus_nome(status) || statusMs <= 0 || perfil < 1 || !dono || !dono[0]) return -1;
  if (jfid_e(imdb)) return -1;  // personal-server ids never sync to the account
  idLista(imdb, id, sizeof id);
  if (!id[0]) return -1;
  pthread_mutex_lock(&trava);
  if (!sessao_logada() || perfis_ativo() != perfil || strcmp(sessao_usuario(), dono) ||
      !garantir() || strcmp(usuario, dono)) { pthread_mutex_unlock(&trava); return -1; }
  i = achar('L', perfil, id, 0, 0);
  existed = i >= 0;
  if (existed && ents[i].op == '+' && ents[i].status &&
      (ents[i].status == status || ents[i].statusMs >= statusMs)) {
    pthread_mutex_unlock(&trava); return 0;
  }
  nAntes = nEnt;
  if (existed) anterior = ents[i];
  else if (nEnt >= CONTAPEND_MAX) { pthread_mutex_unlock(&trava); return -1; }
  registrar('L', perfil, id, tipo, 0, 0, '+', nome, poster, contapend_agora_ms());
  i = achar('L', perfil, id, 0, 0);
  if (i < 0) { pthread_mutex_unlock(&trava); return -1; }
  ents[i].status = status; ents[i].statusMs = statusMs;
  ents[i].revision = ++libraryRevision; ents[i].conf = 0; ents[i].destinos = VISTO_CONTA;
  if (!gravar()) {
    if (existed) ents[i] = anterior;
    else nEnt = nAntes;
    pthread_mutex_unlock(&trava); return -1;
  }
  pthread_mutex_unlock(&trava);
  return 1;
}

int contapend_lista_status_escopo(const char *imdb, const char *tipo, const char *nome,
                           const char *poster, int status, long long statusMs,
                           const char *dono, int perfil) {
  uint64_t sessao = nv_perfil_sessao_ler();
  int r;
  // Lock order matches the journal's other session-bound writes: session,
  // then journal. Profile/logout cannot advance while the intent is written.
  if (!nv_perfil_sessao_travar(sessao)) return -1;
  r = listaStatusNoEscopo(imdb, tipo, nome, poster, status, statusMs, dono, perfil);
  nv_perfil_sessao_destravar();
  return r;
}

int contapend_lista_status(const char *imdb, const char *tipo, const char *nome,
                           const char *poster, int status, long long statusMs) {
  char dono[80];
  snprintf(dono, sizeof dono, "%s", sessao_logada() ? sessao_usuario() : "");
  return contapend_lista_status_escopo(imdb, tipo, nome, poster, status, statusMs,
                                      dono, perfis_ativo());
}

long long contapend_gesto(const char *imdb, const char *tipo, const VistoPar *pares, int n,
                    int visto, int destinos, const int *temporadas, int nt) {
  char id[24], temps[160] = "";
  int i, k = 0, perfil = perfis_ativo();
  long long ms = contapend_agora_ms();
  if (jfid_e(imdb)) return 0;   // personal-server ids never sync to the account
  idVisto(imdb, id, sizeof id);
  if (!id[0] || perfil < 1 || n < 0 || (n && !pares)) return 0;
  if (!sessao_logada() && !(destinos & (VISTO_TRAKT | VISTO_SIMKL))) return 0;
  for (i = 0; temporadas && i < nt; i++) {
    size_t u = strlen(temps);
    if (u + 12 >= sizeof temps) return 0;
    snprintf(temps + u, sizeof temps - u, "%s%d", i ? "," : "", temporadas[i]);
  }
  pthread_mutex_lock(&trava);
  garantir();
  for (i = 0; i < nEnt; i++)
    if (ents[i].perfil == perfil && ents[i].ms >= ms) ms = ents[i].ms + 1;
  // A title gesture replaces older episode overrides, including unsent ones.
  if (!n)
    for (i = nEnt - 1; i >= 0; i--)
      if (ents[i].sup == 'V' && ents[i].perfil == perfil && !strcmp(ents[i].id, id)) tirar(i);
  for (i = 0; i < (n ? n : 1); i++) {
    int t = n ? pares[i].temporada : 0, e = n ? pares[i].episodio : 0;
    if (t < 0 || (n && e < 1)) continue;
    k += registrar('V', perfil, id, tipo, t, e, visto ? '+' : '-', temps, "", ms);
    int p = achar('V', perfil, id, t, e);
    if (p >= 0) {
      ents[p].destinos = destinos & (VISTO_TRAKT | VISTO_SIMKL | VISTO_CONTA);
      ents[p].conf = !ents[p].destinos;
    }
  }
  if (k) gravar();
  pthread_mutex_unlock(&trava);
  return k ? ms : 0;
}

int contapend_estado(const char *imdb, const char *tipo, int t, int e, long long remotoMs, int remoto) {
  char id[24];
  int i, melhor = -1, perfil = perfis_ativo();
  idVisto(imdb, id, sizeof id);
  pthread_mutex_lock(&trava);
  garantir();
  for (i = 0; i < nEnt; i++) {
    Ent *p = &ents[i];
    if (p->sup != 'V' || p->perfil != perfil || strcmp(p->id, id) ||
        !((p->temp == t && p->ep == e) || (p->ep == 0 && e == 0) ||
          (!p->ep && e > 0 && !strcmp(p->tipo, "series") && (!tipo || !strcmp(tipo, p->tipo))))) continue;
    if (melhor < 0 || p->ms >= ents[melhor].ms) melhor = i;
  }
  if (melhor >= 0) {
    if (remoto < 0 || remotoMs <= ents[melhor].ms) remoto = ents[melhor].op == '+'; else if (remotoMs > ents[melhor].ms) {
      // Keep newer remote evidence too: another stale service must not undo it.
      if (e > 0 && ents[melhor].ep == 0) {
        registrar('V', perfil, id, "series", t, e, remoto ? '+' : '-', "", "", remotoMs);
        melhor = achar('V', perfil, id, t, e);
      }
      if (melhor < 0) { pthread_mutex_unlock(&trava); return remoto; }
      ents[melhor].ms = remotoMs;
      ents[melhor].op = remoto ? '+' : '-';
      ents[melhor].destinos = 0;
      ents[melhor].conf = 1;
      gravar();
    }
  }
  pthread_mutex_unlock(&trava);
  return remoto;
}

// A broad tracker write also overwrites newer, already-confirmed episodes.
// Keep those overrides durable until they have been replayed after the title.
static void repetirOverrides(const Ent *titulo, int destinos) {
  if (titulo->sup != 'V' || titulo->ep || strcmp(titulo->tipo, "series")) return;
  destinos &= VISTO_TRAKT | VISTO_SIMKL;
  for (int i = 0; i < nEnt; i++) {
    Ent *p = &ents[i];
    if (p->sup == 'V' && p->perfil == titulo->perfil && p->ep > 0 &&
        p->ms > titulo->ms && !strcmp(p->id, titulo->id)) {
      p->destinos |= destinos;
      p->conf = !p->destinos;
    }
  }
}

// A copia enviada so quita a entrada se ela nao mudou durante a viagem (mesma
// intencao, mesmo instante). Um gesto novo no meio fica pendente.
static void confirmar(const char *usu, const Ent *env, int n, int destino) {
  int i, k;
  long long agora = contapend_agora_ms();
  pthread_mutex_lock(&trava);
  if (carregado && !strcmp(usuario, usu)) {
    for (i = 0; i < n; i++) {
      k = achar(env[i].sup, env[i].perfil, env[i].id, env[i].temp, env[i].ep);
      if (k >= 0 && ents[k].op == env[i].op && ents[k].ms == env[i].ms &&
          ents[k].revision == env[i].revision && !ents[k].conf) {
        repetirOverrides(&ents[k], destino);
        ents[k].destinos &= ~destino;
        ents[k].conf = !ents[k].destinos;
        ents[k].confMs = agora;
      }
    }
    gravar();
  }
  pthread_mutex_unlock(&trava);
}

int contapend_gesto_atual(const char *imdb, int t, int e, long long ms) {
  char id[24];
  int atual = 0, perfil = perfis_ativo();
  idVisto(imdb, id, sizeof id);
  pthread_mutex_lock(&trava);
  if (garantir()) {
    int k = achar('V', perfil, id, t, e);
    atual = k >= 0 && ents[k].ms == ms;
  }
  pthread_mutex_unlock(&trava);
  return atual;
}

void contapend_confirmar_gesto(const char *imdb, const VistoPar *pares, int n,
                              long long ms, int destinos) {
  char id[24];
  int i, perfil = perfis_ativo();
  idVisto(imdb, id, sizeof id);
  pthread_mutex_lock(&trava);
  garantir();
  for (i = 0; i < (n ? n : 1); i++) {
    int k = achar('V', perfil, id, n ? pares[i].temporada : 0, n ? pares[i].episodio : 0);
    if (k >= 0 && ents[k].ms == ms) {
      repetirOverrides(&ents[k], destinos);
      ents[k].destinos &= ~destinos;
      ents[k].conf = !ents[k].destinos;
    }
  }
  gravar();
  pthread_mutex_unlock(&trava);
}

// A conta tem uma mudanca MAIS NOVA que o gesto: o gesto sai (ultima vence).
static void superar(const char *usu, const Ent *env) {
  int k;
  pthread_mutex_lock(&trava);
  if (carregado && !strcmp(usuario, usu)) {
    k = achar(env->sup, env->perfil, env->id, env->temp, env->ep);
    if (k >= 0 && ents[k].op == env->op && ents[k].ms == env->ms &&
        ents[k].revision == env->revision) { tirar(k); gravar(); }
  }
  pthread_mutex_unlock(&trava);
}

// ---------------------------------------------------------------- vistos

typedef struct { char usuario[80], token[3000]; NvPerfilSessao sessao; } CpPedido;

static int pedidoAtual(const CpPedido *p) {
  return p && nv_perfil_sessao_atual(p->sessao) && sessao_logada() &&
         !strcmp(p->usuario, sessao_usuario());
}

// A request always carries the identity captured with the journal snapshot.
// Switching accounts while HTTP is in flight cannot send old work as the new
// account; an expired credential is refreshed and left pending for retry.
static char *rpcDoPedido(const CpPedido *p, const char *nome, const char *corpo, int *st) {
  char *r; int status = 0;
  if (st) *st = 0;
  if (!pedidoAtual(p)) return NULL;
  r = nuvem_rpc_com(nome, corpo, p->token, &status);
  if (status == 401 && pedidoAtual(p)) sessao_token_recusado(p->token);
  if (!pedidoAtual(p)) { free(r); return NULL; }
  if (st) *st = status;
  return r;
}

static int enviarVistos(const CpPedido *pedido, const char *usu, int perfil, const Ent *env, int n, char op) {
  Jsw w;
  char *r;
  int i, st = 0, ok;
  if (n < 1) return 0;
  jsw_iniciar(&w);
  jsw_obj_ini(&w);
  jsw_ci(&w, "p_profile_id", perfil);
  jsw_cs(&w, "p_origin_client_id", dados_cliente_id());
  jsw_chave(&w, op == '+' ? "p_items" : "p_keys");
  jsw_arr_ini(&w);
  for (i = 0; i < n; i++) {
    const Ent *e = &env[i];
    jsw_obj_ini(&w);
    jsw_cs(&w, "content_id", e->id);
    if (op == '+') {
      // toRemoteItem do web: content_id, content_type, title, season, episode,
      // watched_at (ms). Titulo inteiro = season/episode nulos.
      jsw_cs(&w, "content_type", e->tipo);
      jsw_cs(&w, "title", "");
      if (e->ep > 0) { jsw_ci(&w, "season", e->temp); jsw_ci(&w, "episode", e->ep); }
      else { jsw_chave(&w, "season"); jsw_nulo(&w); jsw_chave(&w, "episode"); jsw_nulo(&w); }
      jsw_ci(&w, "watched_at", e->ms);
    } else if (e->ep > 0) {
      // toDeleteKey: so content_id, e season/episode quando existem.
      jsw_ci(&w, "season", e->temp);
      jsw_ci(&w, "episode", e->ep);
    }
    jsw_obj_fim(&w);
  }
  jsw_arr_fim(&w);
  jsw_obj_fim(&w);
  if (op == '+') {
    printf("[visto] marcado por conta-jornal-reenvio pos=0 dur=0 assistido=0s perfil=%d n=%d (gestos ja registrados)\n", perfil, n);
    fflush(stdout);
  }
  r = rpcDoPedido(pedido, op == '+' ? "sync_push_watched_items" : "sync_delete_watched_items",
                 jsw_texto_final(&w), &st);
  jsw_livre(&w);
  ok = ok2xx(r, st);
  free(r);
  printf("[sync] vistos perfil %d: %s %d na conta -> %s (HTTP %d)\n", perfil,
         op == '+' ? "marcar" : "desmarcar", n, ok ? "ok" : "falhou", st);
  fflush(stdout);
  if (!ok) return -1;
  confirmar(usu, env, n, VISTO_CONTA);
  return n;
}

// ---------------------------------------------------------------- lista

typedef struct { char *pag[CP_PAGS]; int nPag, nLinhas; } Paginas;

static void paginasLivrar(Paginas *p) {
  int i;
  for (i = 0; i < p->nPag; i++) free(p->pag[i]);
  memset(p, 0, sizeof *p);
}

static int arrayCru(const char *r) {
  while (r && (*r == ' ' || *r == '\n' || *r == '\r' || *r == '\t')) r++;
  return r && *r == '[';
}

// A lista INTEIRA da conta, ou -1. Pagina que falha, resposta que nao e array
// ou o teto de paginas = -1: sem a lista inteira nao ha base para o push.
static int puxarListaInteira(const CpPedido *pedido, int perfil, Paginas *out) {
  int pagina;
  memset(out, 0, sizeof *out);
  for (pagina = 0; pagina < CP_PAGS; pagina++) {
    char corpo[128];
    const char *p;
    char *r;
    int st = 0, c = 0;
    snprintf(corpo, sizeof corpo,
             "{\"p_profile_id\":%d,\"p_limit\":%d,\"p_offset\":%d}",
             perfil, CP_PAG, pagina * CP_PAG);
    r = rpcDoPedido(pedido, "sync_pull_library", corpo, &st);
    if (!ok2xx(r, st) || !arrayCru(r)) {
      printf("[sync] lista perfil %d: pagina %d nao veio (HTTP %d); nada sobe\n",
             perfil, pagina + 1, st);
      fflush(stdout);
      free(r);
      paginasLivrar(out);
      return -1;
    }
    for (p = js_raiz_array(r); p; p = js_prox(js_fim(p))) c++;
    out->pag[out->nPag++] = r;
    out->nLinhas += c;
    if (c < CP_PAG) return out->nLinhas;
  }
  printf("[sync] lista perfil %d: mais de %d linhas na conta; nada sobe\n",
         perfil, CP_PAG * CP_PAGS);
  fflush(stdout);
  paginasLivrar(out);
  return -1;
}

static long long instanteMs(const char *ini, const char *fim, const char *chave) {
  char t[64];
  double d;
  if (js_texto(ini, fim, chave, t, sizeof t)) {
    if (strchr(t, '-') || strchr(t, 'T') || strchr(t, ' ')) return js_ms_iso(t);
    d = atof(t);
  } else d = js_num(ini, fim, chave, 0.0);
  if (d <= 0.0) return 0;
  return (long long)(d < 1e12 ? d * 1000.0 : d);
}

static int statusRemoto(const char *p, const char *f, double *ms) {
  char s[32], raw[96], decoded[96], *end;
  const char *v;
  int status = js_texto_raiz_em(p, f, "status", s, sizeof s) ? libstatus_ler(s) : 0;
  *ms = 0;
  if (!js_bruto_raiz_em(p, f, "status_updated_at", raw, sizeof raw) || !strcmp(raw, "null"))
    if (!js_bruto_raiz_em(p, f, "statusUpdatedAt", raw, sizeof raw)) return status;
  v = raw;
  if (*v == '"') {
    if (!js_cadeia(v, decoded, sizeof decoded)) return status;
    v = decoded;
  }
  *ms = strtod(v, &end);
  while (isspace((unsigned char)*end)) end++;
  if (end == v || *end || !isfinite(*ms)) *ms = 0;
  return status;
}

static int statusPrecisa(const char *p, const char *f, const Ent *e) {
  double remotoMs;
  int remoto;
  if (!e || !e->status) return 0;
  remoto = statusRemoto(p, f, &remotoMs);
  return !remoto || (double)e->statusMs > remotoMs ||
         ((double)e->statusMs == remotoMs && e->status != remoto);
}

// A linha REMOTA de volta, no formato toRemoteItem do web. Os valores que
// existem vao CRUS (o que veio, volta igual); os que faltam ganham o padrao do
// web. `buf` tem o tamanho da linha inteira, entao nenhum valor deixa de caber.
static void emitirLinha(Jsw *w, const char *p, const char *f, char *buf, size_t tam,
                        long long addedMs, const Ent *status) {
  static const struct { const char *chave, *padrao; } campos[] = {
    { "content_id", NULL }, { "content_type", "\"movie\"" }, { "name", NULL },
    { "poster", "null" }, { "poster_shape", "\"POSTER\"" }, { "background", "null" },
    { "description", "\"\"" }, { "release_info", "\"\"" }, { "imdb_rating", "null" },
    { "genres", "[]" }, { "addon_base_url", "null" },
  };
  unsigned i;
  jsw_obj_ini(w);
  for (i = 0; i < sizeof campos / sizeof *campos; i++) {
    jsw_chave(w, campos[i].chave);
    if (js_bruto(p, f, campos[i].chave, buf, tam)) { jsw_bruto(w, buf); continue; }
    if (!strcmp(campos[i].chave, "name")) {
      if (js_bruto(p, f, "title", buf, tam)) jsw_bruto(w, buf);
      else jsw_str(w, "Untitled");
      continue;
    }
    jsw_bruto(w, campos[i].padrao);
  }
  // `logo` e coluna da tabela e o web nao manda; se veio, volta.
  if (js_bruto(p, f, "logo", buf, tam)) { jsw_chave(w, "logo"); jsw_bruto(w, buf); }
  // status/status_updated_at: o web (toRemoteItem, savedLibrarySyncService.js)
  // SEMPRE manda as duas chaves — nulo quando nao ha status valido. Sem elas,
  // cada push do jornal regravava a linha remota SEM status e apagava na conta
  // o "watching"/"completed" que outro aparelho (ou a automacao do web,
  // libraryStatusRules) tinha posto. Os valores vao crus, como os demais.
  jsw_chave(w, "status");
  if (statusPrecisa(p, f, status)) jsw_str(w, libstatus_nome(status->status));
  else if (js_bruto_raiz_em(p, f, "status", buf, tam)) jsw_bruto(w, buf); else jsw_nulo(w);
  jsw_chave(w, "status_updated_at");
  if (statusPrecisa(p, f, status)) jsw_int(w, status->statusMs);
  else if ((js_bruto_raiz_em(p, f, "status_updated_at", buf, tam) && strcmp(buf, "null")) ||
      js_bruto_raiz_em(p, f, "statusUpdatedAt", buf, tam)) jsw_bruto(w, buf);
  else jsw_nulo(w);
  jsw_ci(w, "added_at", addedMs > 0 ? addedMs : contapend_agora_ms());
  jsw_obj_fim(w);
}

static void emitirNovo(Jsw *w, const Ent *e) {
  jsw_obj_ini(w);
  jsw_cs(w, "content_id", e->id);
  jsw_cs(w, "content_type", e->tipo);
  jsw_cs(w, "name", e->nome[0] ? e->nome : "Untitled");
  if (e->poster[0]) jsw_cs(w, "poster", e->poster); else { jsw_chave(w, "poster"); jsw_nulo(w); }
  jsw_cs(w, "poster_shape", "POSTER");
  jsw_chave(w, "background"); jsw_nulo(w);
  jsw_cs(w, "description", "");
  jsw_cs(w, "release_info", "");
  jsw_chave(w, "imdb_rating"); jsw_nulo(w);
  jsw_chave(w, "genres"); jsw_arr_ini(w); jsw_arr_fim(w);
  jsw_chave(w, "addon_base_url"); jsw_nulo(w);
  jsw_chave(w, "status"); if (e->status) jsw_str(w, libstatus_nome(e->status)); else jsw_nulo(w);
  jsw_chave(w, "status_updated_at"); if (e->status) jsw_int(w, e->statusMs); else jsw_nulo(w);
  jsw_ci(w, "added_at", e->ms);
  jsw_obj_fim(w);
}

static int indiceOp(const Ent *ops, int n, const char *id) {
  int i;
  for (i = 0; i < n; i++) if (!strcmp(ops[i].id, id)) return i;
  return -1;
}

// 1 quando `id` esta em alguma pagina.
static int naLista(const Paginas *pg, const char *id) {
  int i;
  for (i = 0; i < pg->nPag; i++) {
    const char *p;
    for (p = js_raiz_array(pg->pag[i]); p; p = js_prox(js_fim(p))) {
      char cid[64], b[24];
      if (!js_texto(p, js_fim(p), "content_id", cid, sizeof cid)) continue;
      idLista(cid, b, sizeof b);
      if (!strcmp(b, id)) return 1;
    }
  }
  return 0;
}

// 1: desired status verified; 2: a newer remote status wins; 0: unverified.
static int statusConferido(const Paginas *pg, const Ent *e) {
  for (int i = 0; i < pg->nPag; i++) {
    for (const char *p = js_raiz_array(pg->pag[i]); p; p = js_prox(js_fim(p))) {
      const char *f = js_fim(p);
      char cid[64], id[24]; double ms;
      if (!js_texto(p, f, "content_id", cid, sizeof cid)) continue;
      idLista(cid, id, sizeof id);
      if (!strcmp(id, e->id)) {
        int status = statusRemoto(p, f, &ms);
        if (!status || ms < (double)e->statusMs) return 0;
        if (status == e->status) return 1;
        return ms > (double)e->statusMs ? 2 : 0;
      }
    }
  }
  return 0;
}

// ---------------------------------------------------------------- lista

static void iniciarLoteLista(Jsw *w, int perfil, const char *chave) {
  jsw_iniciar(w);
  jsw_obj_ini(w);
  jsw_ci(w, "p_profile_id", perfil);
  jsw_cs(w, "p_origin_client_id", dados_cliente_id());
  jsw_chave(w, chave);
  jsw_arr_ini(w);
}

static int enviarLoteLista(const CpPedido *pedido, int perfil, const char *fn,
                           Jsw *w, int nLote, int *stOut) {
  const char *corpo;
  char *r;
  int st = 0, ok;
  jsw_arr_fim(w);
  jsw_obj_fim(w);
  corpo = jsw_texto_final(w);
  if (!corpo) { jsw_livre(w); if (stOut) *stOut = 0; return 0; }
  r = rpcDoPedido(pedido, fn, corpo, &st);
  jsw_livre(w);
  ok = ok2xx(r, st);
  free(r);
  if (stOut) *stOut = st;
  printf("[sync] lista perfil %d: %s %d -> %s (HTTP %d)\n",
         perfil, fn, nLote, ok ? "ok" : "falhou", st);
  fflush(stdout);
  return ok;
}

// Per-item library mutations matching SavedLibrarySyncService in the reference:
// pull the remote snapshot to preserve metadata and resolve newer remote edits,
// then send only changed/new items via sync_push_library_items and deletions
// via sync_delete_library_items (batches of CP_PAG). Never calls
// sync_push_library (full-list replace).
static int enviarLista(const CpPedido *pedido, const char *usu, int perfil, Ent *ops, int n) {
  Paginas pg;
  Jsw w;
  char *buf = NULL;
  size_t bufTam = 0;
  int i, remoto, tirados = 0, novos = 0, statusMudados = 0, st = 0, lote = 0;
  int pushOk = 0, delOk = 0, pushErr = 0, delErr = 0;
  char *usado;

  remoto = puxarListaInteira(pedido, perfil, &pg);
  if (remoto < 0) return -1;

  // Empty remote snapshot with a non-empty cached copy: refuse to push or
  // confirm deletes so a bogus empty pull cannot overwrite metadata or drop
  // pending removals.
  if (remoto == 0) {
    long q = 0;
    char *c = contacache_ler(CC_BIBLIOTECA, perfil, usu, &q);
    int k = 0;
    const char *p;
    for (p = c ? js_raiz_array(c) : NULL; p; p = js_prox(js_fim(p))) k++;
    free(c);
    if (k > 0) {
      printf("[sync] lista perfil %d: conta respondeu vazia e a copia tem %d; "
             "nada sobe\n", perfil, k);
      fflush(stdout);
      paginasLivrar(&pg);
      return -1;
    }
  }

  usado = (char *)calloc((size_t)n + 1, 1);
  if (!usado) { paginasLivrar(&pg); return -1; }

  // Pass 1: classify each local intent against the remote rows. Duplicate
  // remote rows for one normalized id are all resolved before any write so a
  // newer row always wins over an older local intent.
  for (i = 0; i < pg.nPag; i++) {
    const char *p;
    for (p = js_raiz_array(pg.pag[i]); p; p = js_prox(js_fim(p))) {
      const char *f = js_fim(p);
      char cid[64], id[24];
      long long added;
      int k;
      if (!js_texto(p, f, "content_id", cid, sizeof cid) || !cid[0]) continue;
      idLista(cid, id, sizeof id);
      k = indiceOp(ops, n, id);
      if (k < 0) continue;
      if (ops[k].op == '-') {
        added = instanteMs(p, f, "added_at");
        if (added > ops[k].ms) usado[k] = 2; // re-added remotely later
        else if (usado[k] != 2) usado[k] = 1;
      } else {
        double msRemoto;
        int stRemoto = statusRemoto(p, f, &msRemoto);
        if (usado[k] != 2) usado[k] = 1;
        if (ops[k].status && stRemoto && msRemoto > (double)ops[k].statusMs && stRemoto != ops[k].status)
          usado[k] = 2; // newer remote status wins
      }
    }
  }
  for (i = 0; i < pg.nPag; i++) {
    const char *p;
    for (p = js_raiz_array(pg.pag[i]); p; p = js_prox(js_fim(p))) {
      const char *f = js_fim(p);
      char cid[64], id[24];
      int k;
      if (!js_texto(p, f, "content_id", cid, sizeof cid) || !cid[0]) continue;
      idLista(cid, id, sizeof id);
      k = indiceOp(ops, n, id);
      if (k < 0 || usado[k] != 1) continue;
      if (ops[k].op == '-') tirados++;
      else if (statusPrecisa(p, f, &ops[k])) statusMudados++;
    }
  }
  for (i = 0; i < n; i++)
    if (ops[i].op == '+' && !usado[i]) novos++;

  if (pedidoAtual(pedido)) {
    for (i = 0; i < n; i++) if (usado[i] == 2) superar(usu, &ops[i]);
  }

  if (!tirados && !novos && !statusMudados) {
    if (!pedidoAtual(pedido)) { free(usado); paginasLivrar(&pg); return -1; }
    for (i = 0; i < n; i++) if (usado[i] != 2) confirmar(usu, &ops[i], 1, VISTO_CONTA);
    printf("[sync] lista perfil %d: conta %d, nada a mudar\n", perfil, remoto);
    fflush(stdout);
    free(usado); paginasLivrar(&pg);
    return n;
  }

  // Pass 2: push only updated existing rows and new items in CP_PAG batches.
  if (statusMudados || novos) {
    lote = 0;
    for (i = 0; i < pg.nPag && !pushErr; i++) {
      const char *p;
      for (p = js_raiz_array(pg.pag[i]); p && !pushErr; p = js_prox(js_fim(p))) {
        const char *f = js_fim(p);
        char cid[64], id[24];
        int k;
        size_t lin;
        if (!js_texto(p, f, "content_id", cid, sizeof cid) || !cid[0]) continue;
        idLista(cid, id, sizeof id);
        k = indiceOp(ops, n, id);
        if (k < 0 || ops[k].op != '+' || usado[k] != 1 || !statusPrecisa(p, f, &ops[k])) continue;
        lin = (size_t)(f - p) + 1;
        if (lin > bufTam) {
          char *nb = (char *)realloc(buf, lin);
          if (!nb) {
            if (lote) jsw_livre(&w);
            free(buf); free(usado); paginasLivrar(&pg);
            return -1;
          }
          buf = nb; bufTam = lin;
        }
        if (!lote) iniciarLoteLista(&w, perfil, "p_items");
        emitirLinha(&w, p, f, buf, bufTam, instanteMs(p, f, "added_at"), &ops[k]);
        lote++;
        if (lote == CP_PAG) {
          if (!enviarLoteLista(pedido, perfil, "sync_push_library_items", &w, lote, &st)) pushErr = 1;
          else pushOk += lote;
          lote = 0;
        }
      }
    }
    for (i = 0; i < n && !pushErr; i++) {
      if (ops[i].op != '+' || usado[i] != 0) continue;
      if (!lote) iniciarLoteLista(&w, perfil, "p_items");
      emitirNovo(&w, &ops[i]);
      lote++;
      if (lote == CP_PAG) {
        if (!enviarLoteLista(pedido, perfil, "sync_push_library_items", &w, lote, &st)) pushErr = 1;
        else pushOk += lote;
        lote = 0;
      }
    }
    if (!pushErr && lote) {
      if (!enviarLoteLista(pedido, perfil, "sync_push_library_items", &w, lote, &st)) pushErr = 1;
      else pushOk += lote;
    }
    free(buf);
    buf = NULL;
    if (pushErr) {
      free(usado); paginasLivrar(&pg);
      return -1;
    }
  }

  // Pass 3: delete only matched remote rows in CP_PAG batches. Last-item
  // removal is now a single keyed delete, never an empty full-list replace.
  if (tirados) {
    lote = 0;
    for (i = 0; i < pg.nPag && !delErr; i++) {
      const char *p;
      for (p = js_raiz_array(pg.pag[i]); p && !delErr; p = js_prox(js_fim(p))) {
        const char *f = js_fim(p);
        char cid[64], ctype[32], id[24];
        int k;
        if (!js_texto(p, f, "content_id", cid, sizeof cid) || !cid[0]) continue;
        idLista(cid, id, sizeof id);
        k = indiceOp(ops, n, id);
        if (k < 0 || ops[k].op != '-' || usado[k] != 1) continue;
        if (!js_texto(p, f, "content_type", ctype, sizeof ctype) || !ctype[0])
          snprintf(ctype, sizeof ctype, "%s", "movie");
        if (!lote) iniciarLoteLista(&w, perfil, "p_keys");
        jsw_obj_ini(&w);
        jsw_cs(&w, "content_type", ctype);
        jsw_cs(&w, "content_id", cid);
        jsw_obj_fim(&w);
        lote++;
        if (lote == CP_PAG) {
          if (!enviarLoteLista(pedido, perfil, "sync_delete_library_items", &w, lote, &st)) delErr = 1;
          else delOk += lote;
          lote = 0;
        }
      }
    }
    if (!delErr && lote) {
      if (!enviarLoteLista(pedido, perfil, "sync_delete_library_items", &w, lote, &st)) delErr = 1;
      else delOk += lote;
    }
    if (delErr) {
      free(usado); paginasLivrar(&pg);
      return -1;
    }
  }
  printf("[sync] lista perfil %d: conta %d, push=%d del=%d ok\n",
         perfil, remoto, pushOk, delOk);
  fflush(stdout);
  paginasLivrar(&pg);

  // A successful write response alone does not prove membership. On retry,
  // the initial pull resolves already-applied changes without another write.
  int incomplete = 0;
  { Paginas v;
    if (puxarListaInteira(pedido, perfil, &v) < 0) { free(usado); return -1; }
    int presentes = 0, ausentes = 0;
    for (i = 0; i < n; i++) {
      if (usado[i] == 2) continue;
      int present = naLista(&v, ops[i].id);
      if (ops[i].op == '+') presentes += present;
      else ausentes += !present;
      if (present != (ops[i].op == '+')) {
        usado[i] = 0;
        incomplete = 1;
      } else if (present && ops[i].status) {
        int status = statusConferido(&v, &ops[i]);
        usado[i] = (char)status;
        if (!status) incomplete = 1;
      } else usado[i] = 1;
    }
    printf("[sync] lista perfil %d: conferido %d linhas; %d de %d salvos "
           "presentes, %d de %d tirados ausentes\n", perfil, v.nLinhas,
           presentes, novos, ausentes, tirados);
    fflush(stdout);
    paginasLivrar(&v);
  }
  for (i = 0; i < n; i++) {
    if (usado[i] == 1) confirmar(usu, &ops[i], 1, VISTO_CONTA);
    else if (usado[i] == 2) superar(usu, &ops[i]);
  }
  free(usado);
  return incomplete ? -1 : n;
}

// ---------------------------------------------------------------- envio

static pthread_mutex_t envioTrava = PTHREAD_MUTEX_INITIALIZER;
static int enviarJa(void);

// UM ENVIO POR VEZ: o fio do gesto e o ciclo do sync podem chegar juntos, e
// dois ler-mesclar-escrever da lista em paralelo sobem bases diferentes.
int contapend_enviar(void) {
  int r;
  pthread_mutex_lock(&envioTrava);
  r = enviarJa();
  pthread_mutex_unlock(&envioTrava);
  return r;
}

// T077: keep contapend SDL-free (ajustes.h includes SDL.h). Index 4 is
// checked by _Static_assert in ajustes.c.
extern int ajustes_cw_fonte(void) NV_PERFIL_OPCIONAL;
extern int mdblistauth_escopo(MbaEscopo *out) NV_PERFIL_OPCIONAL;
extern int mdbtrack_deve_pular_supabase(int mdblistSelecionado, int mdblistConectado) NV_PERFIL_OPCIONAL;
static int mdblistPularVistosSupabase(int perfil) {
  if (perfil != perfis_ativo() || !ajustes_cw_fonte || !mdblistauth_escopo) return 0;
  MbaEscopo scope = {0};
  int sel = ajustes_cw_fonte() == 4; /* AJ_CWF_MDBLIST */
  int con = mdblistauth_escopo(&scope) && scope.perfil == perfil;
  return mdbtrack_deve_pular_supabase ? mdbtrack_deve_pular_supabase(sel, con) : (sel && con);
}

static int enviarJa(void) {
  Ent *snap;
  char usu[80];
  CpPedido pedido = {0};
  int i, n = 0, falhou = 0, total = 0, perfis[16], nPerfis = 0;

  pedido.sessao = nv_perfil_sessao_ler();
  pthread_mutex_lock(&trava);
  if (!garantir()) { pthread_mutex_unlock(&trava); return 0; }
  for (i = 0; i < nEnt; i++) if (!ents[i].conf) n++;
  if (!n) { pthread_mutex_unlock(&trava); return 0; }
  snap = (Ent *)malloc(sizeof *snap * (size_t)n);
  if (!snap) { pthread_mutex_unlock(&trava); return -1; }
  n = 0;
  for (i = 0; i < nEnt; i++) if (!ents[i].conf) snap[n++] = ents[i];
  snprintf(usu, sizeof usu, "%s", usuario);
  pthread_mutex_unlock(&trava);
  if (!sessao_identidade_local_copiar(pedido.usuario, sizeof pedido.usuario,
                                     pedido.token, sizeof pedido.token) ||
      strcmp(pedido.usuario, usu) || !pedidoAtual(&pedido)) {
    memset(pedido.token, 0, sizeof pedido.token); free(snap); return -1;
  }

  for (i = 0; i < n; i++) {
    int k, tem = 0;
    for (k = 0; k < nPerfis; k++) if (perfis[k] == snap[i].perfil) tem = 1;
    if (!tem && nPerfis < 16) perfis[nPerfis++] = snap[i].perfil;
  }

  { Ent *grupo = (Ent *)malloc(sizeof *grupo * (size_t)n);
    int p;
    if (!grupo) { memset(pedido.token, 0, sizeof pedido.token); free(snap); return -1; }
    for (p = 0; p < nPerfis; p++) {
      static const char ops[2] = { '+', '-' };
      int o, g;
      // CADA GESTO NO PERFIL ONDE FOI FEITO. O ativo pode ter mudado depois;
      // a marca e de quem a fez.
      if (mdblistPularVistosSupabase(perfis[p])) {
        printf("[sync] vistos perfil %d: MDBList selecionado e conectado; pulando push/delete Supabase\n",
               perfis[p]);
      } else for (o = 0; o < 2; o++) {
        g = 0;
        for (i = 0; i < n; i++)
          if (snap[i].sup == 'V' && (snap[i].destinos & VISTO_CONTA) &&
              snap[i].perfil == perfis[p] && snap[i].op == ops[o] && sessao_logada()) {
            grupo[g++] = snap[i];
            if (g == CP_LOTE) {
              int r = enviarVistos(&pedido, usu, perfis[p], grupo, g, ops[o]);
              if (r < 0) falhou = 1; else total += r;
              g = 0;
            }
          }
        if (g) {
          int r = enviarVistos(&pedido, usu, perfis[p], grupo, g, ops[o]);
          if (r < 0) falhou = 1; else total += r;
        }
      }
      g = 0;
      for (i = 0; i < n; i++)
        if (snap[i].sup == 'L' && snap[i].perfil == perfis[p] && sessao_logada()) grupo[g++] = snap[i];
      if (g) {
        int r = enviarLista(&pedido, usu, perfis[p], grupo, g);
        if (r < 0) falhou = 1; else total += r;
      }
    }
    free(grupo); }
  free(snap);
  memset(pedido.token, 0, sizeof pedido.token);
  return falhou ? -1 : total;
}

static int reenviar(const char *id, long long ms) {
  if (!contapend_reenviar_existe()) return 0;
  NvPerfilSessao sessao = nv_perfil_sessao_ler();
  Ent *snap;
  char usu[80];
  int i, n = 0, falhou = 0;
  pthread_mutex_lock(&trava);
  garantir();
  snap = malloc(sizeof *snap * (size_t)(nEnt + 1));
  if (snap) for (i = 0; i < nEnt; i++)
    if (ents[i].sup == 'V' && ents[i].perfil == perfis_ativo() &&
        (!id || (ents[i].ep > 0 && ents[i].ms > ms && !strcmp(ents[i].id, id))) &&
        contapend_reenviar_existe()) snap[n++] = ents[i];
  snprintf(usu, sizeof usu, "%s", usuario);
  pthread_mutex_unlock(&trava);
  if (!snap) return -1;
  for (i = 0; i < n; i++) {
    int bits = snap[i].destinos & (VISTO_TRAKT | VISTO_SIMKL);
    if (!nv_perfil_sessao_travar(sessao)) { falhou = 1; break; }
    // Revalidate after the write gate: a newer gesture may already be confirmed.
    pthread_mutex_lock(&trava);
    int k = carregado && !strcmp(usuario, usu)
          ? achar('V', snap[i].perfil, snap[i].id, snap[i].temp, snap[i].ep) : -1;
    if (k < 0 || ents[k].ms != snap[i].ms || ents[k].op != snap[i].op) bits = 0;
    else bits = ents[k].destinos & (VISTO_TRAKT | VISTO_SIMKL);
    pthread_mutex_unlock(&trava);
    // Keep credential capture and confirmation in the journal's profile session.
    if (snap[i].sup == 'V' && bits && snap[i].perfil == perfis_ativo()) {
      VistoPar par = { (short)snap[i].temp, (short)snap[i].ep };
      int temps[64], nt = 0;
      const char *p = snap[i].nome;
      while (*p && nt < 64) {
        char *fim;
        long t = strtol(p, &fim, 10);
        if (fim == p || t < 0 || t > 32767) break;
        temps[nt++] = (int)t;
        p = *fim == ',' ? fim + 1 : fim;
      }
      int ok = cpEnvio(snap[i].id, snap[i].tipo, &par, snap[i].ep > 0,
                       snap[i].op == '+', bits, temps, nt);
      if (ok) confirmar(usu, &snap[i], 1, ok);
      if (ok != bits) falhou = 1;
    }
    nv_perfil_sessao_destravar();
  }
  free(snap);
  return falhou ? -1 : n;
}

int contapend_reenviar(void) { return reenviar(NULL, 0); }
int contapend_reenviar_overrides(const char *imdb, long long ms) {
  char id[24];
  idVisto(imdb, id, sizeof id);
  return reenviar(id, ms);
}

static pthread_mutex_t fioTrava = PTHREAD_MUTEX_INITIALIZER;
static int fioNoAr, deNovo;

static void *fio(void *u) {
  (void)u;
  for (;;) {
    contapend_enviar();
    pthread_mutex_lock(&fioTrava);
    if (!deNovo) { fioNoAr = 0; pthread_mutex_unlock(&fioTrava); break; }
    deNovo = 0;
    pthread_mutex_unlock(&fioTrava);
  }
  return NULL;
}

void contapend_chutar(void) {
  pthread_t t;
  if (semFio) { contapend_enviar(); return; }
  pthread_mutex_lock(&fioTrava);
  if (fioNoAr) { deNovo = 1; pthread_mutex_unlock(&fioTrava); return; }
  fioNoAr = 1;
  pthread_mutex_unlock(&fioTrava);
  if (pthread_create(&t, NULL, fio, NULL) != 0) {
    pthread_mutex_lock(&fioTrava);
    fioNoAr = 0;
    pthread_mutex_unlock(&fioTrava);
    return;
  }
  pthread_detach(t);
}

// ---------------------------------------------------------------- pull

static int oculto(char sup, const char *id, int t, int e, long long remotoMs) {
  if (sup == 'L') {
    int k, perfil = perfis_ativo(), res = 0;
    pthread_mutex_lock(&trava);
    if (garantir()) {
      k = achar(sup, perfil, id, t, e);
      if (k >= 0 && ents[k].op == '-') {
        if (remotoMs > ents[k].ms) {
          if (!ents[k].conf) { tirar(k); gravar(); }
        } else res = 1;
      }
    }
    pthread_mutex_unlock(&trava);
    return res;
  }
  return contapend_estado(id, NULL, t, e, remotoMs, 1) == 0;
}

int contapend_visto_oculto(const char *imdb, int temporada, int episodio,
                           long long remotoMs) {
  char id[24];
  idVisto(imdb, id, sizeof id);
  if (!id[0]) return 0;
  if (episodio <= 0) temporada = episodio = 0;
  return contapend_estado(id, NULL, temporada, episodio, remotoMs, 1) == 0;
}

int contapend_lista_pendente(const char *imdb) {
  char id[24];
  int res = 0, perfil = perfis_ativo();
  idLista(imdb, id, sizeof id);
  if (!id[0]) return 0;
  pthread_mutex_lock(&trava);
  if (garantir()) {
    int k = achar('L', perfil, id, 0, 0);
    res = k >= 0 && ents[k].op == '+' && !ents[k].conf;
  }
  pthread_mutex_unlock(&trava);
  return res;
}

int contapend_lista_oculta(const char *imdb, long long remotoMs) {
  char id[24];
  idLista(imdb, id, sizeof id);
  if (!id[0]) return 0;
  return oculto('L', id, 0, 0, remotoMs);
}

int contapend_aplicar_local(void) {
  int i, k = 0, perfil = perfis_ativo();
  Ent *copia = NULL;
  VistoFonte fonte;
  int n = 0;
  memset(&fonte, 0, sizeof fonte);
  pthread_mutex_lock(&trava);
  if (garantir() && nEnt) {
    copia = (Ent *)malloc(sizeof *copia * (size_t)nEnt);
    if (copia)
      for (i = 0; i < nEnt; i++)
        if (ents[i].sup == 'V' && ents[i].perfil == perfil) copia[n++] = ents[i];
  }
  pthread_mutex_unlock(&trava);
  // Fora da trava: o historico tem a trava dele.
  for (i = 0; i < n; i++) {
    // O JORNAL TAMBEM E FONTE (vistoep_fonte): um '+' daqui e um gesto ANTIGO
    // sendo reaplicado a cada ciclo, com o instante dele — nao pode passar por
    // cima de uma desmarcacao mais nova do mesmo episodio.
    if (copia[i].ep > 0) {
      int antes = vistoep_estado(copia[i].id, copia[i].temp, copia[i].ep);
      int depois = vistoep_fonte(copia[i].id, copia[i].temp, copia[i].ep,
                                 copia[i].op == '+', copia[i].ms, &fonte)
                     ? vistoep_estado(copia[i].id, copia[i].temp, copia[i].ep)
                     : antes;
      if (antes != depois) {
        if (depois == 1)
          printf("[visto] marcado por conta-jornal-importacao pos=0 dur=0 assistido=0s id=%s T%dE%d\n",
                 copia[i].id, copia[i].temp, copia[i].ep);
        printf("[vistoep] %s T%dE%d: jornal perfil=%d op=%c gesto_ms=%lld confirmado=%d "
               "conf_ms=%lld mapa=%d->%d\n", copia[i].id, copia[i].temp, copia[i].ep,
               copia[i].perfil, copia[i].op, copia[i].ms, copia[i].conf,
               copia[i].confMs, antes, depois);
        fflush(stdout);
      }
    } else {
      if (copia[i].op == '+') {
        printf("[visto] marcado por conta-jornal-importacao pos=0 dur=0 assistido=0s id=%s\n", copia[i].id);
        fflush(stdout);
      }
      cat_historico_definir_id(copia[i].id, copia[i].tipo,
                               contapend_estado(copia[i].id, copia[i].tipo, 0, 0, copia[i].ms, copia[i].op == '+'));
    }
    k++;
  }
  free(copia);
  // Mudo no caso normal (roda a cada ciclo); fala quando algo foi barrado.
  if (fonte.bloqueados || fonte.venceu)
    printf("[vistoep] jornal da conta: +%d (bloqueados %d; remoto mais novo %d)\n",
           fonte.vistos, fonte.bloqueados, fonte.venceu);
  return k;
}

void contapend_podar(long long desdeMs) {
  int i, mudou = 0;
  pthread_mutex_lock(&trava);
  if (garantir()) {
    for (i = nEnt - 1; i >= 0; i--)
      if (ents[i].sup == 'L' && ents[i].op == '+' && ents[i].conf && ents[i].confMs < desdeMs) { tirar(i); mudou = 1; }
    if (mudou) gravar();
  }
  pthread_mutex_unlock(&trava);
}

int contapend_pendentes(void) {
  int i, k = 0;
  pthread_mutex_lock(&trava);
  if (garantir()) for (i = 0; i < nEnt; i++) if (!ents[i].conf) k++;
  pthread_mutex_unlock(&trava);
  return k;
}

void contapend_esquecer(void) {
  pthread_mutex_lock(&trava);
  nEnt = 0;
  carregado = 0;
  usuario[0] = 0;
  pthread_mutex_unlock(&trava);
}
