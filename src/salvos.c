// Lista local de "Salvos". Ver a nota longa em salvos.h — em especial por que
// ela existe (sem Trakt, o "+" nao guardava nada) e por que ela nao e uma
// quarta superficie de biblioteca.
#include "salvos.h"
#include "ajustes.h"
#include "dados.h"
#include <errno.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

// UM ARQUIVO POR PERFIL (salvos-p<N>.txt), como a conta. Era um so
// (salvos.txt) para a TV inteira: o perfil 2 via e editava a lista do 1. O
// arquivo antigo e LEGADO: na primeira leitura desta versao ele vira a lista do
// perfil ativo naquele momento, e so dele (ver adotarLegado).
#define SALVOS_LEGADO   "salvos.txt"
// "<perfil>\t<0|1>": quem recebeu o legado, e se ele ja foi para a conta.
#define SALVOS_MIGRACAO "salvos-migracao.txt"
#define SALVOS_PERFIS_MAX 32

static int perfilSalvos = 1;
static void nomeArquivo(char *d, size_t tam, int perfil) {
  snprintf(d, tam, "salvos-p%d.txt", perfil);
}

static SalvoItem *itens;
static int nItens, capItens;

// Garante vaga para `n` itens. Cresce em blocos, dobrando, ate SALVOS_MAX.
static int garantir(int n) {
  SalvoItem *novo;
  int cap;
  if (n <= capItens) return 1;
  if (n > SALVOS_MAX) return 0;
  cap = capItens ? capItens * 2 : 64;
  while (cap < n) cap *= 2;
  if (cap > SALVOS_MAX) cap = SALVOS_MAX;
  novo = (SalvoItem *)realloc(itens, sizeof *itens * (size_t)cap);
  if (!novo) return 0;
  itens = novo;
  capItens = cap;
  return 1;
}
static int carregado;
static int (*registrarStatus)(const SalvoItem *item);
// Sobe a cada mudanca da lista (leitura do arquivo, salvar, remover, esquecer).
// O painel de Salvos reconstroi por ela, e nao por contagem: remover um e
// salvar outro no mesmo quadro deixaria a contagem igual.
static unsigned revisao;
unsigned salvos_revisao(void) { return revisao; }

// Marca de reconciliacao, igual a de contalib.c: quantos itens o catalogo tinha
// e QUAL era o ultimo item que tocamos. Contagem igual nao prova catalogo
// igual — a descoberta republica o mesmo numero de titulos com outro conteudo.
static int  marcaCatN = -1;
static int  marcaIdx  = -1;
static char marcaId[24];

// ":<digitos>:<digitos>" e so isso. Copia de ehSufixoEp em catalogo.c: linkar
// catalogo.c aqui arrastaria descoberta e rede para dentro de tests/salvos.sh.
static int sufixoEp(const char *r) {
  int k = 0;
  if (*r != ':') return 0;
  r++;
  while (*r >= '0' && *r <= '9') { r++; k++; }
  if (!k || *r != ':') return 0;
  r++; k = 0;
  while (*r >= '0' && *r <= '9') { r++; k++; }
  return k && !*r;
}

int salvos_mesmo_titulo(const char *a, const char *b) {
  char ka[64], kb[64];
  if (!a || !b || !a[0] || !b[0]) return 0;
  if (!strcmp(a, b)) return 1;
  salvos_id_titulo(a, ka, sizeof ka);
  salvos_id_titulo(b, kb, sizeof kb);
  return !strcmp(ka, kb);
}

void salvos_id_titulo(const char *id, char *out, size_t tam) {
  const char *c;
  size_t k;
  if (!out || tam < 1) return;
  out[0] = 0;
  if (!id) return;
  k = strlen(id);
  // O sufixo sao os DOIS ultimos ':' — procura o penultimo de tras para frente.
  c = strrchr(id, ':');
  if (c && c > id) {
    const char *d = c - 1;
    while (d > id && *d != ':') d--;
    // O que sobra tem de ser um id de titulo: "tt..." ou "<fonte>:<id>".
    // "kitsu:12:1" e episodio 1 do anime 12, e "kitsu" nao e titulo nenhum.
    if (*d == ':' && d > id && sufixoEp(d) &&
        (!strncmp(id, "tt", 2) || memchr(id, ':', (size_t)(d - id))))
      k = (size_t)(d - id);
  }
  if (k >= tam) k = tam - 1;
  memcpy(out, id, k);
  out[k] = 0;
}

static int acharLocal(const char *imdb) {
  int i;
  if (!imdb || !imdb[0]) return -1;
  for (i = 0; i < nItens; i++)
    if (salvos_mesmo_titulo(itens[i].id, imdb)) return i;
  return -1;
}

int salvos_n(void) { return nItens; }
const SalvoItem *salvos_item(int i) {
  return (i >= 0 && i < nItens) ? &itens[i] : NULL;
}
int salvos_tem(const char *imdb) { return acharLocal(imdb) >= 0; }
int salvos_status(const char *imdb) {
  int i = acharLocal(imdb);
  return i < 0 ? -1 : (itens[i].status ? itens[i].status : SALVOS_PLANEJADO);
}

// --- ARQUIVO ----------------------------------------------------------------
//
// Uma linha por titulo, campos separados por TAB. Nao e JSON de proposito: o
// app ja carrega um leitor (js.c) mas ele e para RESPOSTA DE REDE, e escrever
// um gerador so para este arquivo custaria mais que o formato inteiro. TAB e
// nao ";" ou "|" porque titulo de filme tem os dois e nao tem tabulacao.
//
// Campo que faltar na leitura vira vazio, e a linha continua valida: uma versao
// futura que acrescente coluna nao pode invalidar o arquivo de quem ja usa o
// app — foi assim que ajustes.c se protegeu (ver a nota de CHAVE la).

static int gravar(void) {
  // ~1330 bytes de campos por item + folga, do tamanho da lista DE AGORA. No
  // heap e nao na pilha: a pilha do fio principal no webOS nao tem centenas de
  // KB de sobra para um buffer temporario. Acompanha sizeof(SalvoItem): com o
  // poster de 1024 (#361) os 900 de antes cortariam o fim da lista.
  size_t cap = (size_t)nItens * (sizeof(SalvoItem) + 128u) + 64u;
  char *buf = (char *)malloc(cap);
  size_t k = 0;
  int i;
  int ok;
  if (!buf) return 0;
  k += (size_t)snprintf(buf + k, cap - k, "# nuvio salvos v1\n");
  for (i = 0; i < nItens && k + 1 < cap; i++) {
    k += (size_t)snprintf(buf + k, cap - k, "%s\t%s\t%lld\t%d\t%s\t%s\t%s\n",
                          itens[i].id, itens[i].tipo, itens[i].quandoS,
                          itens[i].nota, itens[i].meta, itens[i].poster,
                          itens[i].titulo);
    if (itens[i].status)
      k += (size_t)snprintf(buf + k, cap - k, "#status\t%s\t%d\t%lld\t%d\t%s\n",
                            itens[i].id, itens[i].status, itens[i].statusMs,
                            itens[i].statusPendente, itens[i].statusDono);
  }
  { char nome[32];
    nomeArquivo(nome, sizeof nome, perfilSalvos);
    ok = dados_gravar(nome, buf); }
  free(buf);
  return ok;
}

void salvos_status_ao_registrar(int (*registrar)(const SalvoItem *item)) { registrarStatus = registrar; }

int salvos_status_reenviar(const char *dono) {
  int n = 0, falhou = 0; unsigned char *limpos;
  if (!dono || !dono[0] || !registrarStatus) return -1;
  if (!carregado) salvos_iniciar();
  limpos = calloc((size_t)nItens + 1, 1);
  if (!limpos) return -1;
  for (int i = 0; i < nItens; i++) {
    if (!itens[i].statusPendente || strcmp(itens[i].statusDono, dono)) continue;
    if (registrarStatus(&itens[i]) < 0) { falhou = 1; continue; }
    itens[i].statusPendente = 0; limpos[i] = 1; n++;
  }
  if (n && !gravar()) {
    for (int i = 0; i < nItens; i++) if (limpos[i]) itens[i].statusPendente = 1;
    free(limpos); return -1;
  }
  free(limpos); return falhou ? -1 : n;
}

int salvos_status_definir_conta(const char *imdb, int status, long long ms, const char *dono) {
  int i, anterior, pendente; long long anteriorMs; char donoAnterior[80];
  if (!dono) dono = "";
  if (strlen(dono) >= sizeof donoAnterior) return -1;
  for (const unsigned char *p = (const unsigned char *)dono; *p; p++)
    if (!isalnum(*p) && *p != '-' && *p != '_' && *p != '.') return -1;
  if (!carregado) salvos_iniciar();
  if (status < SALVOS_PLANEJADO || status > SALVOS_ABANDONADO || ms <= 0) return 0;
  i = acharLocal(imdb);
  if (i < 0) return 0;
  if (itens[i].statusPendente && strcmp(itens[i].statusDono, dono)) return -1;
  if (salvos_status(imdb) == status) {
    if (itens[i].statusPendente) return salvos_status_reenviar(dono) < 0 || itens[i].statusPendente ? -1 : 0;
    return 0;
  }
  if (ms <= itens[i].statusMs) return 0;
  anterior = itens[i].status; anteriorMs = itens[i].statusMs;
  pendente = itens[i].statusPendente;
  memcpy(donoAnterior, itens[i].statusDono, sizeof donoAnterior);
  itens[i].status = status; itens[i].statusMs = ms; itens[i].statusPendente = dono[0] != 0;
  snprintf(itens[i].statusDono, sizeof itens[i].statusDono, "%s", dono);
  if (!gravar()) {
    itens[i].status = anterior; itens[i].statusMs = anteriorMs; itens[i].statusPendente = pendente;
    memcpy(itens[i].statusDono, donoAnterior, sizeof donoAnterior); return -1;
  }
  revisao++;
  if (itens[i].statusPendente && (salvos_status_reenviar(dono) < 0 || itens[i].statusPendente)) return -1;
  return 1;
}

int salvos_status_definir(const char *imdb, int status, long long ms) {
  return salvos_status_definir_conta(imdb, status, ms, "");
}

int salvos_status_aplicar_auto_conta(const char *imdb, const char *tipo,
                                     const LibStatusAtividade *at,
                                     const char *dono) {
  int i, target;
  long long novoMs = 0;
  if (!imdb || !imdb[0] || !tipo || !tipo[0] || !at) return 0;
  if (!carregado) salvos_iniciar();
  i = acharLocal(imdb);
  if (i < 0) return 0;
  if (!libstatus_tipo_igual(itens[i].tipo, tipo)) return 0;
  target = libstatus_auto_mudar(itens[i].tipo, itens[i].status,
                                itens[i].statusMs, at, &novoMs);
  if (!target) return 0;
  return salvos_status_definir_conta(imdb, target, novoMs, dono);
}

static void (*aoDefinir)(const CatItem *ci, int salvo);

int salvos_status_salvar_conta(const CatItem *ci, int status, long long ms, const char *dono) {
  int i;
  if (!dono) dono = "";
  if (strlen(dono) >= sizeof itens[0].statusDono) return -1;
  for (const unsigned char *p = (const unsigned char *)dono; *p; p++)
    if (!isalnum(*p) && *p != '-' && *p != '_' && *p != '.') return -1;
  if (!ci || !ci->imdb[0]) return -1;
  if (!carregado) salvos_iniciar();
  i = acharLocal(ci->imdb);
  if (status == 0) {
    SalvoItem backup;
    if (i < 0) return 0;
    if (itens[i].statusPendente && strcmp(itens[i].statusDono, dono)) return -1;
    backup = itens[i];
    memmove(&itens[i], &itens[i + 1], sizeof(SalvoItem) * (size_t)(nItens - i - 1));
    nItens--;
    if (!gravar()) {
      memmove(&itens[i + 1], &itens[i], sizeof(SalvoItem) * (size_t)(nItens - i));
      itens[i] = backup;
      nItens++;
      return -1;
    }
    revisao++;
    if (aoDefinir) aoDefinir(ci, 0);
    return 1;
  }
  if (status < SALVOS_PLANEJADO || status > SALVOS_ABANDONADO || ms <= 0) return 0;
  if (i >= 0) return salvos_status_definir_conta(ci->imdb, status, ms, dono);
  {
    int hadEvicted = 0, pos;
    SalvoItem evicted;
    if (nItens >= SALVOS_MAX || !garantir(nItens + 1)) {
      if (nItens < 1) return -1;
      evicted = itens[0];
      hadEvicted = 1;
      memmove(&itens[0], &itens[1], sizeof(SalvoItem) * (size_t)(nItens - 1));
      nItens--;
    }
    pos = nItens++;
    memset(&itens[pos], 0, sizeof itens[pos]);
    salvos_id_titulo(ci->imdb, itens[pos].id, sizeof itens[pos].id);
    snprintf(itens[pos].tipo, sizeof itens[pos].tipo, "%s", ci->tipo[0] ? ci->tipo : "movie");
    snprintf(itens[pos].titulo, sizeof itens[pos].titulo, "%s", ci->titulo);
    snprintf(itens[pos].poster, sizeof itens[pos].poster, "%s", ci->poster);
    snprintf(itens[pos].meta, sizeof itens[pos].meta, "%s", ci->meta);
    itens[pos].nota = ci->nota;
    itens[pos].quandoS = (long long)time(NULL);
    itens[pos].status = status;
    itens[pos].statusMs = ms;
    itens[pos].statusPendente = dono[0] != 0;
    snprintf(itens[pos].statusDono, sizeof itens[pos].statusDono, "%s", dono);
    if (!gravar()) {
      if (hadEvicted) {
        memmove(&itens[1], &itens[0], sizeof(SalvoItem) * (size_t)pos);
        itens[0] = evicted;
      } else {
        nItens--;
      }
      return -1;
    }
    revisao++;
    if (itens[pos].statusPendente && (salvos_status_reenviar(dono) < 0 || itens[pos].statusPendente))
      return -1;
    return 1;
  }
}

int salvos_status_mesclar(const SalvoStatusRemoto *v, int n, const char *dono) {
  typedef struct { int i, status, pending; long long ms; char owner[80]; } Antes;
  Antes *antes; int alterados = 0;
  if ((!v && n) || n < 0 || n > SALVOS_MAX || !dono || !dono[0]) return -1;
  if (!carregado) salvos_iniciar();
  if (!n || !nItens) return 0;
  if ((size_t)n > ((size_t)-1) / sizeof *antes) return -1;
  antes = malloc((size_t)n * sizeof *antes);
  if (!antes) return -1;
  for (int j = 0; j < n; j++) {
    int i = acharLocal(v[j].id);
    if (i < 0 || !libstatus_tipo_igual(itens[i].tipo, v[j].tipo) ||
        !libstatus_nome(v[j].status) || v[j].ms < 0 ||
        (itens[i].statusPendente && strcmp(itens[i].statusDono, dono)) ||
        ((itens[i].statusPendente || v[j].pendente) && v[j].ms <= itens[i].statusMs) ||
        (itens[i].status == v[j].status && itens[i].statusMs == v[j].ms && !itens[i].statusPendente)) continue;
    antes[alterados].i = i; antes[alterados].status = itens[i].status;
    antes[alterados].pending = itens[i].statusPendente; antes[alterados].ms = itens[i].statusMs;
    memcpy(antes[alterados].owner, itens[i].statusDono, sizeof antes[alterados].owner);
    alterados++;
    itens[i].status = v[j].status; itens[i].statusMs = v[j].ms;
    itens[i].statusPendente = 0; itens[i].statusDono[0] = 0;
  }
  if (alterados && !gravar()) {
    for (int j = alterados - 1; j >= 0; j--) {
      int i = antes[j].i;
      itens[i].status = antes[j].status; itens[i].statusMs = antes[j].ms;
      itens[i].statusPendente = antes[j].pending;
      memcpy(itens[i].statusDono, antes[j].owner, sizeof itens[i].statusDono);
    }
    free(antes); return -1;
  }
  free(antes);
  if (alterados) revisao++;
  return alterados;
}

// Recorta o proximo campo ate o TAB, avanca `p` e devolve o inicio. Escreve NUL
// no separador: o buffer e nosso e morre no fim de salvos_iniciar.
static char *campo(char **p) {
  char *ini = *p, *t;
  if (!ini) return (char *)"";
  t = strchr(ini, '\t');
  if (t) { *t = 0; *p = t + 1; } else { *p = NULL; }
  return ini;
}

static void lerBuffer(char *b);

// A LISTA ANTIGA (salvos.txt, um arquivo para a TV inteira) VAI PARA O PERFIL
// ATIVO, e so para ele, uma vez: grava salvos-p<N>.txt, anota quem recebeu e
// apaga o legado. A marca de migracao tambem diz que a lista ainda precisa
// subir para a conta (salvos_migracao_conta).
static int adotarLegado(void) {
  char *b, *m, marca[32];
  m = dados_ler(SALVOS_MIGRACAO);
  if (m) { free(m); return 0; }   // ja aconteceu nesta TV
  b = dados_ler(SALVOS_LEGADO);
  if (!b) return 0;
  lerBuffer(b);
  free(b);
  gravar();
  snprintf(marca, sizeof marca, "%d\t0\n", perfilSalvos);
  dados_gravar(SALVOS_MIGRACAO, marca);
  dados_apagar(SALVOS_LEGADO);
  printf("[salvos] lista antiga (%d titulos) movida para o perfil %d\n",
         nItens, perfilSalvos);
  fflush(stdout);
  return 1;
}

void salvos_iniciar(void) {
  char *b, nome[32];
  if (carregado) return;
  carregado = 1;
  nItens = 0;
  nomeArquivo(nome, sizeof nome, perfilSalvos);
  b = dados_ler(nome);
  if (!b) {
    if (adotarLegado()) revisao++;
    return;
  }
  lerBuffer(b);
  free(b);
  revisao++;
  printf("[salvos] %d titulos na lista local do perfil %d\n", nItens, perfilSalvos);
  fflush(stdout);
}

static void lerBuffer(char *b) {
  char *linha, *prox;
  for (linha = b; linha && *linha; linha = prox) {
    char *p, *id, *tipo, *quando, *nota, *meta, *poster, *titulo;
    char *fim = strchr(linha, '\n');
    prox = fim ? fim + 1 : NULL;
    if (fim) *fim = 0;
    if (!strncmp(linha, "#status\t", 8)) {
      char *q = linha + 8, *idStatus = campo(&q), *estado = campo(&q), *ms = campo(&q);
      char *pending = campo(&q), *owner = campo(&q);
      char *endStatus, *endMs;
      int i = acharLocal(idStatus);
      long s; long long quandoStatus;
      errno = 0; s = strtol(estado, &endStatus, 10);
      if (errno || endStatus == estado || *endStatus) continue;
      errno = 0; quandoStatus = strtoll(ms, &endMs, 10);
      if (errno || endMs == ms || *endMs) continue;
      if (i >= 0 && s >= SALVOS_PLANEJADO && s <= SALVOS_ABANDONADO && quandoStatus >= 0 &&
          (!itens[i].status || quandoStatus > itens[i].statusMs)) {
        itens[i].status = (int)s;
        itens[i].statusMs = quandoStatus;
        if (!strcmp(pending, "1") && owner[0] && strlen(owner) < sizeof itens[i].statusDono) {
          int valido = 1;
          for (const unsigned char *p = (const unsigned char *)owner; *p; p++)
            if (!isalnum(*p) && *p != '-' && *p != '_' && *p != '.') valido = 0;
          if (valido) { itens[i].statusPendente = 1; snprintf(itens[i].statusDono, sizeof itens[i].statusDono, "%s", owner); }
        }
      }
      continue;
    }
    if (linha[0] == '#' || !linha[0]) continue;
    if (nItens >= SALVOS_MAX) continue;
    p = linha;
    id     = campo(&p);
    tipo   = campo(&p);
    quando = campo(&p);
    nota   = campo(&p);
    meta   = campo(&p);
    poster = campo(&p);
    // O TITULO E O ULTIMO CAMPO de proposito: ele e o unico que pode conter
    // qualquer coisa, e sendo o ultimo nao precisa de separador depois dele.
    titulo = p ? p : (char *)"";
    if (strncmp(id, "tt", 2)) continue;   // linha sem IMDb nao serve para nada
    // ARQUIVO GRAVADO POR VERSAO ANTERIOR pode ter o mesmo titulo duas vezes:
    // salvar pelo card de "Continuar assistindo" guardava "tt123:1:2", e o
    // mesmo titulo salvo pelo detalhe entrava de novo como "tt123". A primeira
    // (a mais antiga) fica; a outra nao entra, e o proximo gravar() limpa.
    if (acharLocal(id) >= 0) continue;
    if (!garantir(nItens + 1)) break;
    { SalvoItem *s = &itens[nItens++];
      memset(s, 0, sizeof *s);
      salvos_id_titulo(id, s->id, sizeof s->id);
      snprintf(s->tipo, sizeof s->tipo, "%s", tipo[0] ? tipo : "movie");
      snprintf(s->meta, sizeof s->meta, "%s", meta);
      snprintf(s->poster, sizeof s->poster, "%s", poster);
      snprintf(s->titulo, sizeof s->titulo, "%s", titulo);
      s->quandoS = atoll(quando);
      s->nota = atoi(nota); }
  }
}

void salvos_perfil(int perfil) {
  if (perfil < 1) return;
  if (perfil == perfilSalvos && carregado) return;
  free(itens);
  itens = NULL;
  capItens = 0;
  nItens = 0;
  marcaCatN = marcaIdx = -1;
  marcaId[0] = 0;
  perfilSalvos = perfil;
  carregado = 0;
  revisao++;
  salvos_iniciar();
}

int salvos_perfil_atual(void) { return perfilSalvos; }

int salvos_migracao_conta(int *perfil) {
  char *m = dados_ler(SALVOS_MIGRACAO);
  int p = 0, feito = 1;
  if (!m) return 0;
  if (sscanf(m, "%d\t%d", &p, &feito) < 1) feito = 1;
  free(m);
  if (feito || p < 1) return 0;
  if (perfil) *perfil = p;
  return 1;
}

void salvos_migracao_conta_feita(void) {
  int p = 0;
  char marca[32];
  if (!salvos_migracao_conta(&p)) return;
  snprintf(marca, sizeof marca, "%d\t1\n", p);
  dados_gravar(SALVOS_MIGRACAO, marca);
}

void salvos_ao_definir(void (*f)(const CatItem *ci, int salvo)) { aoDefinir = f; }

static int definir(const CatItem *ci, int salvo, int gesto) {
  int k;
  if (!ci || !ci->imdb[0]) return 0;
  // O GESTO VAI PARA A CONTA mesmo quando a lista LOCAL nao muda: tirar um
  // titulo que so a conta tinha nao mexe em salvos.txt e tem de chegar la.
  if (gesto && aoDefinir) aoDefinir(ci, salvo);
  // Carregar sob demanda: se alguem salvar antes de salvos_iniciar (nao deveria,
  // mas o roteador tem muitos caminhos), gravar por cima de uma lista nao lida
  // APAGARIA o arquivo inteiro. Ler primeiro custa uma vez.
  if (!carregado) salvos_iniciar();
  k = acharLocal(ci->imdb);
  if (salvo) {
    if (k >= 0) return 0;
    // CHEIA: sai o MAIS ANTIGO (o primeiro, a lista e na ordem de insercao) e
    // o novo entra. Recusar o novo era o defeito — o "+" acendia e o titulo
    // nao ia para lugar nenhum.
    if (nItens >= SALVOS_MAX || !garantir(nItens + 1)) {
      if (nItens < 1) return 0;
      printf("[salvos] lista cheia (%d); saiu o mais antigo \"%s\" para "
             "\"%s\" entrar\n", nItens, itens[0].titulo, ci->titulo);
      fflush(stdout);
      memmove(&itens[0], &itens[1], sizeof(SalvoItem) * (size_t)(nItens - 1));
      nItens--;
    }
    { SalvoItem *s = &itens[nItens++];
      memset(s, 0, sizeof *s);
      // O ID DO TITULO, nunca o do episodio: o "+" do card de "Continuar
      // assistindo" chega com "tt123:1:2", e guardado assim ele nao batia com
      // o "tt123" da conta nem da watchlist.
      salvos_id_titulo(ci->imdb, s->id, sizeof s->id);
      snprintf(s->tipo, sizeof s->tipo, "%s", ci->tipo[0] ? ci->tipo : "movie");
      snprintf(s->titulo, sizeof s->titulo, "%s", ci->titulo);
      snprintf(s->poster, sizeof s->poster, "%s", ci->poster);
      snprintf(s->meta, sizeof s->meta, "%s", ci->meta);
      s->nota = ci->nota;
      s->quandoS = (long long)time(NULL); }
  } else {
    if (k < 0) return 0;
    // Ordem preservada na remocao: a lista e desenhada na ordem de insercao e
    // trocar o removido pelo ultimo reordenaria o painel debaixo do dedo de
    // quem acabou de apertar OK.
    memmove(&itens[k], &itens[k + 1],
            sizeof(SalvoItem) * (size_t)(nItens - k - 1));
    nItens--;
  }
  revisao++;
  gravar();
  return 1;
}

int salvos_definir(const CatItem *ci, int salvo) { return definir(ci, salvo, 1); }
void salvos_remover_remoto(const char *id) {
  CatItem ci = {0};
  snprintf(ci.imdb, sizeof ci.imdb, "%s", id);
  definir(&ci, 0, 0);
}

int salvos_aplicar_catalogo(void) {
  int i, marcados = 0, ultimo = -1;
  if (nItens < 1) return 0;
  // A lista local e o feed Nuvio: so a fonte LOCAL pode apontar os itens dela
  // no catalogo. Com Trakt/Simkl efetivos a marca viria acompanhada de um selo
  // remoto errado (ver a nota da lista local em biblioteca.c).
  if (!ajustes_fonte_traz_locais(ajustes_fonte_biblioteca())) return 0;
  // Catalogo vazio nao tem onde marcar. Sair sem tocar na marca faz a
  // reconciliacao tentar de novo assim que o catalogo existir.
  if (cat_n() < 1) return 0;
  for (i = 0; i < nItens; i++) {
    int k = cat_indice_por_imdb(itens[i].id);
    if (k < 0) continue;
    cat_definir_na_lista(k, 1);
    marcados++;
    ultimo = k;
  }
  // NAO ACRESCENTA AO CATALOGO, e a diferenca para contalib_aplicar_catalogo e
  // deliberada. La os itens da conta PRECISAM entrar no catalogo, senao a tela
  // de Biblioteca nao teria o que mostrar. Aqui o painel de Salvos desenha da
  // PROPRIA lista (titulo e poster estao guardados no arquivo), entao inflar o
  // catalogo com 300 titulos so para marca-los custaria memoria nesta TV sem
  // dar nada em troca. Quem estiver no catalogo fica marcado; quem nao estiver
  // aparece no painel do mesmo jeito.
  marcaCatN = cat_n();
  marcaIdx = ultimo;
  marcaId[0] = 0;
  if (ultimo >= 0 && ultimo < cat_n()) {
    const CatItem *c = cat_item(ultimo);
    if (c) snprintf(marcaId, sizeof marcaId, "%s", c->imdb);
  }
  return marcados;
}

void salvos_reconciliar(void) {
  const CatItem *c;
  if (!ajustes_fonte_traz_locais(ajustes_fonte_biblioteca())) return;
  if (nItens < 1 || cat_n() < 1) return;
  if (cat_n() != marcaCatN) { salvos_aplicar_catalogo(); return; }
  if (marcaIdx < 0 || marcaIdx >= cat_n()) return;
  c = cat_item(marcaIdx);
  if (c && !strcmp(c->imdb, marcaId) && (c->listaFontes & (1u << AJ_SALVOS_LOCAL))) return;
  salvos_aplicar_catalogo();
}

// A UNIAO EM UMA PASSADA PELO CATALOGO, com uma tabela de espalhamento por id
// de titulo.
//
// A versao anterior era quadratica e, pior, andava pelo catalogo de novo para
// cada salvo local (melhorCopia) e pela uniao ja montada para cada copia
// marcada (uniaoAchar), relendo o CatItem de cada uma. Um CatItem passa de
// 15 KB: com 2000 no catalogo, cada leitura de `imdb` e um desencontro de
// cache e de TLB no ARM da TV, e a conta chegava a dezenas de milhares por
// reconstrucao do painel de Salvos (0,5 ms no Mac, varios ms na C9). Aqui cada
// item do catalogo e lido UMA vez e cada id vira chave uma vez.
//
// O RESULTADO E O MESMO, na mesma ordem, e tests/salvos.sh cobra os casos:
//   - salvo local: aponta para a PRIMEIRA copia com progresso, senao a
//     primeira copia de qualquer fileira (marcada ou nao);
//   - so do catalogo: uma entrada por titulo, na ordem da primeira copia
//     marcada; outra copia marcada so toma o lugar se so ELA tem progresso.
typedef struct { unsigned h; int ent; } UniaoSlot;
static UniaoSlot *tabU;
static unsigned   capTabU;
static unsigned char *progU;   // entrada ja aponta para copia com progresso
static int        capProgU;

static unsigned hashTitulo(const char *id, char *chave, size_t tam) {
  const unsigned char *p;
  unsigned h = 2166136261u;
  salvos_id_titulo(id, chave, tam);
  for (p = (const unsigned char *)chave; *p; p++) { h ^= *p; h *= 16777619u; }
  return h ? h : 1u;   // 0 marca vaga livre
}

// Id de titulo da entrada `e` da uniao, para conferir colisao de hash.
static const char *idDaEntrada(const SalvosEntrada *out, int e) {
  const CatItem *c;
  if (out[e].local >= 0) return itens[out[e].local].id;
  c = cat_item(out[e].cat);
  return c ? c->imdb : "";
}

// Entrada com a mesma chave, ou -1; `*vaga` recebe onde inserir.
static int tabAchar(const SalvosEntrada *out, unsigned h, const char *chave,
                    unsigned *vaga) {
  unsigned m = capTabU - 1, i = h & m;
  while (tabU[i].h) {
    if (tabU[i].h == h) {
      char k2[64];
      salvos_id_titulo(idDaEntrada(out, tabU[i].ent), k2, sizeof k2);
      if (!strcmp(k2, chave)) return tabU[i].ent;
    }
    i = (i + 1) & m;
  }
  *vaga = i;
  return -1;
}

int salvos_uniao(SalvosEntrada *out, int cap) {
  int i, k = 0, n = cat_n();
  int fonte = ajustes_fonte_biblioteca();
  unsigned precisa = 16;
  char chave[64];
  if (!out || cap < 1) return 0;
  // Tabela no minimo com o dobro de vagas das entradas possiveis: a sondagem
  // linear fica curta. Cresce e fica (fio principal apenas).
  while (precisa < (unsigned)(nItens + n) * 2u) precisa <<= 1;
  if (precisa > capTabU) {
    UniaoSlot *t = (UniaoSlot *)realloc(tabU, sizeof *tabU * precisa);
    if (!t) return 0;
    tabU = t; capTabU = precisa;
  }
  if (cap > capProgU) {
    unsigned char *pp = (unsigned char *)realloc(progU, (size_t)cap);
    if (!pp) return 0;
    progU = pp; capProgU = cap;
  }
  memset(tabU, 0, sizeof *tabU * capTabU);

  for (i = 0; ajustes_fonte_traz_locais(fonte) && i < nItens && k < cap; i++) {
    unsigned vaga, h = hashTitulo(itens[i].id, chave, sizeof chave);
    // Arquivo antigo pode ter o mesmo titulo duas vezes; acharLocal acha o
    // primeiro, e e o primeiro que responde pelo titulo.
    if (tabAchar(out, h, chave, &vaga) >= 0) {
      out[k].local = i; out[k].cat = -1; progU[k] = 0; k++;
      continue;
    }
    out[k].local = i; out[k].cat = -1; progU[k] = 0;
    tabU[vaga].h = h; tabU[vaga].ent = k;
    k++;
  }

  for (i = 0; i < n; i++) {
    const CatItem *c = cat_item(i);
    unsigned vaga, h;
    int j;
    if (!c || !c->imdb[0]) continue;
    // Local copies may supply metadata; remote rows must belong to this source.
    if (!ajustes_fonte_traz_locais(fonte) &&
        (!c->naLista || !(c->listaFontes & (1u << fonte)))) continue;
    h = hashTitulo(c->imdb, chave, sizeof chave);
    j = tabAchar(out, h, chave, &vaga);
    if (j >= 0) {
      if (out[j].local >= 0) {
        // Copia de um salvo local, marcada ou nao: a primeira com progresso,
        // senao a primeira.
        if (out[j].cat < 0) { out[j].cat = i; progU[j] = c->progresso > 0; }
        else if (!progU[j] && c->progresso > 0) { out[j].cat = i; progU[j] = 1; }
      } else if (c->naLista && c->progresso > 0 && !progU[j]) {
        // Segunda copia marcada do mesmo titulo: nao vira linha. Se so ELA tem
        // o progresso, passa a ser a copia da linha que ja existe.
        out[j].cat = i; progU[j] = 1;
      }
      continue;
    }
    if (!c->naLista || !(c->listaFontes & (1u << fonte)) || k >= cap) continue;
    out[k].local = -1; out[k].cat = i; progU[k] = c->progresso > 0;
    tabU[vaga].h = h; tabU[vaga].ent = k;
    k++;
  }
  return k;
}

void salvos_esquecer(void) {
  free(itens);
  itens = NULL;
  capItens = 0;
  nItens = 0;
  marcaCatN = marcaIdx = -1;
  marcaId[0] = 0;
  revisao++;
  // TODOS os perfis, o legado e a marca de migracao: sair da conta numa TV de
  // sala apaga a lista de quem saiu (o que ja subiu continua na conta dele).
  { int p; char nome[32];
    for (p = 1; p <= SALVOS_PERFIS_MAX; p++) {
      nomeArquivo(nome, sizeof nome, p);
      dados_apagar(nome);
    } }
  dados_apagar(SALVOS_LEGADO);
  dados_apagar(SALVOS_MIGRACAO);
  // O arquivo foi apagado: ler de novo da vazio, e deixa salvos_iniciar valer
  // para o proximo usuario em vez de ficar preso no "ja carreguei".
  carregado = 0;
}
