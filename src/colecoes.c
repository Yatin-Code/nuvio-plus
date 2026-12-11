#include "colecoes.h"
#include "marcastream.h"
#include "anos.h"
#include "fileiras.h"
#include "rede.h"
#include "js.h"
#include "jsw.h"
#include "addons.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <pthread.h>
/* NOMES LOCAIS (checkpoint 25). Fracos para os testes de colecao continuarem
   linkando colecoes.c sozinho; no app completo resolvem para dados.c/salvos.c.
   Sem eles o nome local continua valendo na sessao, so nao persiste. */
extern char *dados_ler(const char *nome) __attribute__((weak));
extern int dados_gravar(const char *nome, const char *conteudo) __attribute__((weak));
extern int salvos_perfil_atual(void) __attribute__((weak));
static pthread_mutex_t colTrava = PTHREAD_MUTEX_INITIALIZER;
// PASTAS EM BLOCOS (#255). Um bloco de 64 so e alocado quando a montagem chega
// nele, e nunca e devolvido: col_folder entrega o ENDERECO da pasta, e quem o
// guarda (vertudo) continua lendo o mesmo lugar depois de um sync, como fazia
// com o vetor estatico. A conta de 296 pastas usa 5 blocos (1,3 MB); o vetor
// fixo de antes custava 13,4 MB para qualquer conta.
#define COL_BLOCO 64
static ColFolder *blocos[COL_MAX / COL_BLOCO];
#define PASTA(i) (blocos[(i) / COL_BLOCO][(i) % COL_BLOCO])
static int count;
// Maior indice ja escrito: as pastas de [count, altaMarca) sobraram de um
// conjunto maior e sao apontadas para `vazias` (ver fecharSobras).
static int altaMarca;
static ColFolder extras[COL_EXTRA_MAX];
static int nExtras;
// FONTES. `fontesConta` e o bloco do conjunto na tela (pacote ou conta); `novas` e
// o que a montagem em curso enche, e vira `fontesConta` em fecharMontagem. Os dois
// terminam com COL_SOURCE_MAX posicoes zeradas de folga: quem guarda o
// endereco de uma pasta e le sources[k] com um k da pasta ANTERIOR que morava
// ali le zeros, e nao memoria alheia — a mesma garantia do vetor embutido.
static ColSource *fontesConta, *novas, *extrasFontes;
static int nFontes, nNovas, capNovas;
// Destino das pastas que sobraram de um conjunto maior. So zeros.
static ColSource vazias[COL_SOURCE_MAX];

static int vagaPasta(int i) {
  int b = i / COL_BLOCO;
  if (i < 0 || i >= COL_MAX) return 0;
  if (!blocos[b] && !(blocos[b] = calloc(COL_BLOCO, sizeof(ColFolder)))) {
    printf("[colecoes] sem memoria para mais %d pastas (bloco %d)\n", COL_BLOCO, b);
    return 0;
  }
  if (i >= altaMarca) altaMarca = i + 1;
  return 1;
}
// As pastas que nao sao mais do conjunto nao podem apontar para um bloco de
// fontes ja liberado.
static void fecharSobras(void) {
  for (int i = count; i < altaMarca; i++) {
    PASTA(i).sources = vazias;
    PASTA(i).nSources = 0;
  }
}
// Espaco para mais uma pasta inteira no fim de `novas`, com a folga zerada do
// fim ja garantida. NULL so sem memoria.
static ColSource *vagaFontes(void) {
  if (nNovas + 2 * COL_SOURCE_MAX > capNovas) {
    int cap = capNovas ? capNovas * 2 : 8 * COL_SOURCE_MAX;
    while (cap < nNovas + 2 * COL_SOURCE_MAX) cap *= 2;
    ColSource *n = realloc(novas, sizeof(ColSource) * (size_t)cap);
    if (!n) { printf("[colecoes] sem memoria para %d fontes\n", cap); return NULL; }
    novas = n; capNovas = cap;
  }
  return novas + nNovas;
}
static void comecarMontagem(void) {
  free(novas); novas = NULL; nNovas = capNovas = 0;
}
// A montagem terminou com as pastas [0,count), na ordem em que as fontes
// entraram em `novas` (realloc pode ter mudado o endereco no caminho: o
// ponteiro de cada pasta e refeito aqui, pela posicao). `novas` vira o bloco
// do conjunto e o anterior e liberado — depois de nenhuma pasta apontar mais
// para ele.
static void fecharMontagem(void) {
  int off = 0;
  if (!vagaFontes()) { count = 0; fecharSobras(); return; }
  memset(novas + nNovas, 0, sizeof(ColSource) * (size_t)(capNovas - nNovas));
  for (int i = 0; i < count; i++) {
    PASTA(i).sources = novas + off;
    off += PASTA(i).nSources;
  }
  fecharSobras();
  free(fontesConta);
  fontesConta = novas;
  nFontes = nNovas;
  novas = NULL; nNovas = capNovas = 0;
}
// Uma impressao digital do conjunto, para decidir se a Home remonta. Era um
// memcmp das pastas com as fontes embutidas; agora as fontes estao fora, e o
// ponteiro muda a cada montagem mesmo com o mesmo conteudo.
static unsigned long long assinatura(void) {
  unsigned long long h = 1469598103934665603ULL;
  for (int i = 0; i < count; i++) {
    ColFolder f = PASTA(i);
    const unsigned char *b;
    size_t k;
    f.sources = NULL;
    b = (const unsigned char *)&f;
    for (k = 0; k < sizeof f; k++) h = (h ^ b[k]) * 1099511628211ULL;
    b = (const unsigned char *)PASTA(i).sources;
    for (k = 0; b && k < sizeof(ColSource) * (size_t)PASTA(i).nSources; k++)
      h = (h ^ b[k]) * 1099511628211ULL;
  }
  return h;
}
// TROCA DE PERFIL (col_esquecer_perfil). A pasta do pacote fica guardada para a
// arte curada voltar quando a conta mandar as colecoes do perfil novo; semConta
// diz que folders[] foi esvaziado e que, se a conta nao mandar nada, deve
// continuar vazio — mostrar o pacote ali seria mostrar as colecoes de outro.
static char dirPacote[600];
static int semConta;
static int contaAplicada;
// ESCRITA LOCAL (25): a implementacao fica depois de col_arte_conta (precisa
// de ultimoJson/dirPacote para restaurar), mas toda reconstrucao a reaplica.
static void aplicarLocal(void);
static void localiza(char *value,size_t cap,const char *dir) {
  if(!value[0]||strstr(value,"://")||value[0]=='/')return;
  char rel[600];snprintf(rel,sizeof rel,"%s",value);snprintf(value,cap,"%s/%s",dir,rel);
}
int col_n(void) { int n; pthread_mutex_lock(&colTrava); n = count; pthread_mutex_unlock(&colTrava); return n; }

// SOBE A CADA TROCA DO CONJUNTO DE PASTAS. A home decide se remonta por uma
// assinatura, e ate agora essa assinatura so olhava as fileiras de CATALOGO —
// nada de colecao. Como as colecoes da conta chegam DEPOIS de o catalogo se
// acomodar, a assinatura nao mudava e a remontagem nao acontecia: as pastas
// existiam em memoria e nao entravam na tela. E o #30.
//
// Contador e nao `count`: trocar quinze pastas por outras quinze deixa o
// numero igual e a home errada.
static unsigned revisao;
unsigned col_revisao(void) { unsigned n; pthread_mutex_lock(&colTrava); n = revisao; pthread_mutex_unlock(&colTrava); return n; }
// EDIT EDITS LOCAIS vs RECONSTRUCAO: revisao sobe nas duas; revLocal so nas
// escritas locais (gravarLocal/gravarNomes/gravarFormas, os tres pontos de
// escrita por perfil). E a chave do push para a conta (sync_push_collections):
// um pull que reconstrói o conjunto nao publica nada de volta.
static unsigned revLocal;
unsigned col_rev_local(void) { unsigned n; pthread_mutex_lock(&colTrava); n = revLocal; pthread_mutex_unlock(&colTrava); return n; }
// A disp DA CONTA por colecao (pin/view/glow/showAll/backdrop): o parser le o
// backdrop para as pastas, mas pin/view/glow/showAll nao tinham onde morar —
// sem este cache um push sobrescreveria os valores da conta com os padroes.
// Reconstruido a cada col_definir_json valido, em lerColecaoWeb.
typedef struct { char grupoId[64]; char backdrop[512]; int pin, glow, view, showAll; } ColContaDisp;
#define COL_CONTA_DISP_MAX 64
static ColContaDisp dispsConta[COL_CONTA_DISP_MAX];
static int nDispsConta;
// focusGifUrl crua da conta por pasta: o parser limpa a URL quando
// focusGifEnabled e false (a Home nao anima), mas o campo oficial guarda a
// URL e a flag separados — o export precisa dos dois.
typedef struct { char grupoId[64]; char pastaId[96]; char url[512]; } ColContaGif;
#define COL_CONTA_GIF_MAX 128
static ColContaGif gifsConta[COL_CONTA_GIF_MAX];
static int nGifsConta;
static const ColContaDisp *acharDispConta(const char *gid) {
  int i;
  for (i = 0; i < nDispsConta; i++)
    if (!strcmp(dispsConta[i].grupoId, gid)) return &dispsConta[i];
  return NULL;
}
static const char *acharGifConta(const char *gid, const char *pid) {
  int i;
  for (i = 0; i < nGifsConta; i++)
    if (!strcmp(gifsConta[i].grupoId, gid) && !strcmp(gifsConta[i].pastaId, pid))
      return gifsConta[i].url;
  return NULL;
}
int col_tem_conta(void) { int n; pthread_mutex_lock(&colTrava); n = contaAplicada; pthread_mutex_unlock(&colTrava); return n; }
// Tira as extras que estao em folders[] e poe de volta as de agora. Chamada
// depois de TODA reconstrucao (pacote ou conta) e a cada troca do conjunto.
static void aplicarExtras(void) {
  int i, k = 0;
  for (i = 0; i < count; i++) if (!PASTA(i).extra) { if (k != i) PASTA(k) = PASTA(i); k++; }
  count = k;
  for (i = 0; i < nExtras && vagaPasta(count); i++) { PASTA(count) = extras[i]; count++; }
  fecharSobras();
}

// ------------------------------------------------------- nomes locais (25)
// O titulo de uma colecao da CONTA so existe no snapshot: o Tizen nao tem
// escrita de colecao (sync_push_collections nao foi portado). O que da para
// fazer sem inventar campo nem escrever na conta e um nome de EXIBICAO local,
// por perfil, aplicado depois de cada reconstrucao — a Home e a rota de
// colecoes leem o mesmo `group`, entao as duas concordam.
typedef struct { char chave[COL_NOME_MAX]; char nome[COL_NOME_MAX]; char original[COL_NOME_MAX]; } ColNomeLocal;
static ColNomeLocal nomesLocais[COL_NOMES_MAX];
static int nNomesLocais, nomesLidos, nomesPerfil;

static int perfilNomes(void) { return salvos_perfil_atual ? salvos_perfil_atual() : 1; }
static void arquivoNomes(char *dst, size_t n) {
  snprintf(dst, n, "colecoes-nomes-p%d.txt", perfilNomes());
}
static int acharNomeLocal(const char *chave) {
  for (int i = 0; i < nNomesLocais; i++) if (!strcmp(nomesLocais[i].chave, chave)) return i;
  return -1;
}
// TAB e quebra de linha viram espaco: sao os separadores do arquivo. Espacos
// das pontas somem para um titulo so de brancos nao virar nome valido.
static void nomeLimpo(char *dst, size_t n, const char *s) {
  size_t i = 0;
  if (!n) return;
  while (s && (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n')) s++;
  for (; s && *s && i + 1 < n; s++) {
    unsigned char c = (unsigned char)*s;
    if (c == '\t' || c == '\r' || c == '\n') c = ' ';
    dst[i++] = (char)c;
  }
  while (i > 0 && dst[i - 1] == ' ') i--;
  dst[i] = 0;
}
static int chaveValida(const char *s) {
  if (!s || !s[0] || strlen(s) >= COL_NOME_MAX) return 0;
  for (; *s; s++) if ((unsigned char)*s < 0x20) return 0;
  return 1;
}
static void lerNomes(void) {
  int p = perfilNomes();
  char arq[96];
  if (nomesLidos && nomesPerfil == p) return;
  nNomesLocais = 0;
  nomesPerfil = p;
  nomesLidos = 1;
  if (!dados_ler) return;
  arquivoNomes(arq, sizeof arq);
  { char *b = dados_ler(arq), *linha;
    if (!b) return;
    for (linha = b; *linha; ) {
      char *fim = strchr(linha, '\n'), *tab;
      if (fim) *fim++ = 0; else fim = linha + strlen(linha);
      if (linha[0] && linha[0] != '#' && (tab = strchr(linha, '\t')) != NULL) {
        char nome[COL_NOME_MAX];
        *tab++ = 0;
        nomeLimpo(nome, sizeof nome, tab);
        if (chaveValida(linha) && nome[0]) {
          int j = acharNomeLocal(linha);
          if (j < 0) {
            if (nNomesLocais >= COL_NOMES_MAX) { linha = fim; continue; }
            j = nNomesLocais++;
            memset(&nomesLocais[j], 0, sizeof nomesLocais[j]);
            snprintf(nomesLocais[j].chave, sizeof nomesLocais[j].chave, "%s", linha);
          }
          snprintf(nomesLocais[j].nome, sizeof nomesLocais[j].nome, "%s", nome);
        }
      }
      linha = fim;
    }
    free(b); }
}
static int gravarNomes(void) {
  revLocal++;   // o titulo exportado muda junto (push da conta)
  char arq[96], txt[COL_NOMES_MAX * (COL_NOME_MAX * 2 + 4) + 160];
  size_t k = 0;
  if (!dados_gravar) return 0;
  arquivoNomes(arq, sizeof arq);
  k += (size_t)snprintf(txt + k, sizeof txt - k,
      "# Nomes locais de colecoes neste perfil.\n# groupId\\ttitulo\n");
  for (int i = 0; i < nNomesLocais && k + COL_NOME_MAX * 2 + 4 < sizeof txt; i++)
    k += (size_t)snprintf(txt + k, sizeof txt - k, "%s\t%s\n",
                          nomesLocais[i].chave, nomesLocais[i].nome);
  return dados_gravar(arq, txt);
}
// Depois de TODA montagem: a conta/pacote manda o nome cru, o override vence.
static void aplicarNomes(void) {
  lerNomes();
  if (!nNomesLocais) return;
  for (int i = 0; i < count; i++) {
    ColFolder *f = &PASTA(i);
    int j;
    if (!f->groupId[0]) continue;
    j = acharNomeLocal(f->groupId);
    if (j < 0) continue;
    /* `group` is raw here after a rebuild. If it already shows the override
       this is a second pass over the same snapshot: keep the captured raw name
       (a later account rename refreshes it because the raw name differs). */
    if (strcmp(f->group, nomesLocais[j].nome)) {
      snprintf(nomesLocais[j].original, sizeof nomesLocais[j].original, "%s", f->group);
      snprintf(f->group, sizeof f->group, "%s", nomesLocais[j].nome);
    }
  }
}
int col_nome_tem(const char *groupId) {
  int tem;
  if (!chaveValida(groupId)) return 0;
  pthread_mutex_lock(&colTrava);
  lerNomes();
  tem = acharNomeLocal(groupId) >= 0;
  pthread_mutex_unlock(&colTrava);
  return tem;
}
int col_nome_editar(const char *groupId, const char *titulo) {
  char nome[COL_NOME_MAX];
  int j, mudou = 0;
  if (!chaveValida(groupId)) return 0;
  nomeLimpo(nome, sizeof nome, titulo);
  if (!nome[0]) return 0;
  pthread_mutex_lock(&colTrava);
  lerNomes();
  j = acharNomeLocal(groupId);
  if (j < 0) {
    if (nNomesLocais >= COL_NOMES_MAX) { pthread_mutex_unlock(&colTrava); return 0; }
    j = nNomesLocais++;
    memset(&nomesLocais[j], 0, sizeof nomesLocais[j]);
    snprintf(nomesLocais[j].chave, sizeof nomesLocais[j].chave, "%s", groupId);
    for (int i = 0; i < count; i++)
      if (!strcmp(PASTA(i).groupId, groupId)) {
        snprintf(nomesLocais[j].original, sizeof nomesLocais[j].original, "%s", PASTA(i).group);
        break;
      }
  }
  if (strcmp(nomesLocais[j].nome, nome)) {
    snprintf(nomesLocais[j].nome, sizeof nomesLocais[j].nome, "%s", nome);
    mudou = 1;
  }
  for (int i = 0; i < count; i++) {
    if (strcmp(PASTA(i).groupId, groupId)) continue;
    if (!nomesLocais[j].original[0])
      snprintf(nomesLocais[j].original, sizeof nomesLocais[j].original, "%s", PASTA(i).group);
    if (strcmp(PASTA(i).group, nome)) {
      snprintf(PASTA(i).group, sizeof PASTA(i).group, "%s", nome);
      mudou = 1;
    }
  }
  if (mudou) revisao++;
  gravarNomes();
  pthread_mutex_unlock(&colTrava);
  return 1;
}
int col_nome_restaurar(const char *groupId) {
  int j, mudou = 0;
  if (!chaveValida(groupId)) return 0;
  pthread_mutex_lock(&colTrava);
  lerNomes();
  j = acharNomeLocal(groupId);
  if (j < 0) { pthread_mutex_unlock(&colTrava); return 0; }
  for (int i = 0; i < count; i++) {
    if (strcmp(PASTA(i).groupId, groupId)) continue;
    if (nomesLocais[j].original[0] && strcmp(PASTA(i).group, nomesLocais[j].original)) {
      snprintf(PASTA(i).group, sizeof PASTA(i).group, "%s", nomesLocais[j].original);
      mudou = 1;
    }
  }
  memmove(&nomesLocais[j], &nomesLocais[j + 1],
          sizeof nomesLocais[0] * (size_t)(nNomesLocais - j - 1));
  nNomesLocais--;
  if (mudou) revisao++;
  gravarNomes();
  pthread_mutex_unlock(&colTrava);
  return 1;
}


// ------------------------------------------------------- formas locais (25)
// Mesmo desenho dos nomes locais, arquivo proprio por perfil.
typedef struct { char chave[COL_NOME_MAX]; int forma; } ColFormaLocal;
static ColFormaLocal formasLocais[COL_NOMES_MAX];
static int nFormasLocais, formasLidas, formasPerfil;

static void arquivoFormas(char *dst, size_t n) {
  snprintf(dst, n, "colecoes-formas-p%d.txt", perfilNomes());
}
static int acharFormaLocal(const char *chave) {
  for (int i = 0; i < nFormasLocais; i++) if (!strcmp(formasLocais[i].chave, chave)) return i;
  return -1;
}
static void lerFormas(void) {
  int p = perfilNomes();
  char arq[96];
  if (formasLidas && formasPerfil == p) return;
  nFormasLocais = 0;
  formasPerfil = p;
  formasLidas = 1;
  if (!dados_ler) return;
  arquivoFormas(arq, sizeof arq);
  { char *b = dados_ler(arq), *linha;
    if (!b) return;
    for (linha = b; *linha; ) {
      char *fim = strchr(linha, '\n'), *tab;
      if (fim) *fim++ = 0; else fim = linha + strlen(linha);
      if (linha[0] && linha[0] != '#' && (tab = strchr(linha, '\t')) != NULL) {
        int f = atoi(tab + 1);
        *tab = 0;
        if (chaveValida(linha) && f >= 0 && f < COL_FORMA_N) {
          int j = acharFormaLocal(linha);
          if (j < 0 && nFormasLocais < COL_NOMES_MAX) {
            j = nFormasLocais++;
            memset(&formasLocais[j], 0, sizeof formasLocais[j]);
            snprintf(formasLocais[j].chave, sizeof formasLocais[j].chave, "%s", linha);
          }
          if (j >= 0) formasLocais[j].forma = f;
        }
      }
      linha = fim;
    }
    free(b); }
}
static int gravarFormas(void) {
  revLocal++;   // a tileShape exportada muda junto (push da conta)
  char arq[96], txt[COL_NOMES_MAX * (COL_NOME_MAX + 6) + 160];
  size_t k = 0;
  if (!dados_gravar) return 0;
  arquivoFormas(arq, sizeof arq);
  k += (size_t)snprintf(txt + k, sizeof txt - k,
      "# Formas locais de colecoes neste perfil.\n# groupId\\tforma\n");
  for (int i = 0; i < nFormasLocais && k + COL_NOME_MAX + 6 < sizeof txt; i++)
    k += (size_t)snprintf(txt + k, sizeof txt - k, "%s\t%d\n",
                          formasLocais[i].chave, formasLocais[i].forma);
  return dados_gravar(arq, txt);
}
int col_forma_local_tem(const char *groupId) {
  int tem;
  if (!chaveValida(groupId)) return 0;
  pthread_mutex_lock(&colTrava);
  lerFormas();
  tem = acharFormaLocal(groupId) >= 0;
  pthread_mutex_unlock(&colTrava);
  return tem;
}
int col_forma_local(const char *groupId) {
  int f = -1, j;
  if (!chaveValida(groupId)) return -1;
  pthread_mutex_lock(&colTrava);
  lerFormas();
  j = acharFormaLocal(groupId);
  if (j >= 0) f = formasLocais[j].forma;
  pthread_mutex_unlock(&colTrava);
  return f;
}
int col_forma_local_definir(const char *groupId, int forma) {
  int j, mudou = 0;
  if (!chaveValida(groupId)) return 0;
  if (forma >= COL_FORMA_N) return 0;
  pthread_mutex_lock(&colTrava);
  lerFormas();
  j = acharFormaLocal(groupId);
  if (forma < 0) {
    if (j < 0) { pthread_mutex_unlock(&colTrava); return 0; }
    memmove(&formasLocais[j], &formasLocais[j + 1],
            sizeof formasLocais[0] * (size_t)(nFormasLocais - j - 1));
    nFormasLocais--;
    mudou = 1;
  } else if (j < 0) {
    if (nFormasLocais >= COL_NOMES_MAX) { pthread_mutex_unlock(&colTrava); return 0; }
    j = nFormasLocais++;
    memset(&formasLocais[j], 0, sizeof formasLocais[j]);
    snprintf(formasLocais[j].chave, sizeof formasLocais[j].chave, "%s", groupId);
    formasLocais[j].forma = forma;
    mudou = 1;
  } else if (formasLocais[j].forma != forma) {
    formasLocais[j].forma = forma;
    mudou = 1;
  }
  if (mudou) revisao++;
  gravarFormas();
  pthread_mutex_unlock(&colTrava);
  return 1;
}

static int fontesValidas(const ColFolder *v) {
  return v->nSources < 0 ? 0 : (v->nSources > COL_SOURCE_MAX ? COL_SOURCE_MAX : v->nSources);
}

int col_extra_definir(const ColFolder *v, int n) {
  int i, total = 0;
  ColSource *bloco, *velho;
  if (n < 0) n = 0;
  if (n > COL_EXTRA_MAX) n = COL_EXTRA_MAX;
  for (i = 0; i < n && v; i++) total += fontesValidas(&v[i]);
  // As fontes da pasta extra sao COPIADAS: quem chama monta a pasta na pilha.
  bloco = calloc((size_t)(total + COL_SOURCE_MAX), sizeof(ColSource));
  if (!bloco) { printf("[colecoes] pastas extras: sem memoria, ficam as de antes\n"); return nExtras; }
  pthread_mutex_lock(&colTrava);
  velho = extrasFontes;
  extrasFontes = bloco;
  nExtras = 0;
  for (i = 0, total = 0; i < n && v; i++) {
    int ns = fontesValidas(&v[i]);
    extras[nExtras] = v[i];
    extras[nExtras].sources = bloco + total;
    extras[nExtras].nSources = ns;
    if (ns && v[i].sources) memcpy(bloco + total, v[i].sources, sizeof(ColSource) * (size_t)ns);
    total += ns;
    extras[nExtras].extra = 1;
    extras[nExtras].local = 0;   // nao e do pacote: nao disputa a arte curada
    nExtras++;
  }
  aplicarExtras();
  aplicarNomes();
  aplicarLocal();
  free(velho);
  // A home so remonta quando ESTE numero muda. Sem o bump, fixar uma lista na
  // Home so apareceria no proximo ciclo de rede.
  revisao++;
  pthread_mutex_unlock(&colTrava);
  return nExtras;
}

// Fonte da conta vem com addonId e sem URL; a URL so existe depois que a sonda
// leu o manifesto daquele addon. Resolver no acesso deixa a pasta pronta assim
// que a sonda passar, sem ninguem precisar avisar.
//
// ColSource.base FICA EM 600 (#201), e nao em NV_ADDON_URL_MAX: sao
// COL_MAX x COL_SOURCE_MAX = 8192 fontes, e 2048 em cada uma custaria ~12 MB.
// Ela e so um atalho: a base inteira mora na tabela de addons e toda leitura
// cai em addons_base_por_id(addonId) quando o atalho esta vazio. Entao a regra
// e NUNCA guardar aqui uma base cortada — o que nao cabe fica vazio.
static int baseCabe(ColSource *a, const char *base) {
  if (!base || strlen(base) >= sizeof a->base) { a->base[0] = 0; return 0; }
  snprintf(a->base, sizeof a->base, "%s", base);
  return 1;
}
// Le a base de uma fonte do JSON para `a->base`, sem nunca deixa-la cortada.
// 0 quando a chave nao existe. A base que nao cabe fica VAZIA e a linha do log
// diz a pasta e o tamanho (nunca a URL: ela carrega a chave do addon).
static int lerBase(const char *s, const char *se, const char *chave, ColSource *a, const char *pasta) {
  char lida[NV_ADDON_URL_MAX];
  a->base[0] = 0;
  if (!js_texto(s, se, chave, lida, sizeof lida)) return 0;
  if (!baseCabe(a, lida))
    printf("[col] %s: base de addon com %lu caracteres ou mais nao cabe na fonte (maximo %lu): resolvida pelo id do addon\n",
           pasta && *pasta ? pasta : "pasta", (unsigned long)strlen(lida),
           (unsigned long)sizeof a->base - 1);
  return 1;
}
static void resolverBases(ColFolder *v) {
  for (int s = 0; s < v->nSources; s++)
    if (!v->sources[s].prov[0] && !v->sources[s].base[0] && v->sources[s].addonId[0])
      baseCabe(&v->sources[s], addons_base_por_id(v->sources[s].addonId));
}
const ColFolder *col_folder(int i) {
  pthread_mutex_lock(&colTrava);
  if (i < 0 || i >= count) { pthread_mutex_unlock(&colTrava); return NULL; }
  resolverBases(&PASTA(i));
  pthread_mutex_unlock(&colTrava);
  return &PASTA(i);
}
// FNV-1a de 32 bits, igual ao de homeestado.c: o valor tem de bater com o do
// hashColecoes que morava la, ou todo snapshot da Home ja gravado seria
// descartado uma vez sem motivo.
static unsigned colHashBytes(unsigned h, const void *data, size_t n) {
  const unsigned char *p = (const unsigned char *)data;
  while (n--) h = (h ^ *p++) * 16777619u;
  return h;
}
static unsigned colHashTexto(unsigned h, const char *s) {
  if (s) h = colHashBytes(h, s, strlen(s));
  return (h ^ 0xffu) * 16777619u;
}
unsigned col_hash_estrutura(void) {
  unsigned h = 2166136261u;
  pthread_mutex_lock(&colTrava);
  h = colHashBytes(h, &count, sizeof count);
  for (int i = 0; i < count; i++) {
    ColFolder *f = &PASTA(i);
    // Igual a col_folder(): a base de uma fonte de addon e resolvida antes de
    // entrar no hash.
    resolverBases(f);
    h = colHashTexto(h, f->group);
    h = colHashTexto(h, f->id);
    h = colHashBytes(h, &f->nSources, sizeof f->nSources);
    for (int s = 0; s < f->nSources; s++) {
      const ColSource *src = &f->sources[s];
      h = colHashTexto(h, src->prov); h = colHashTexto(h, src->addonId);
      h = colHashTexto(h, src->base); h = colHashTexto(h, src->type);
      h = colHashTexto(h, src->catId); h = colHashTexto(h, src->tmdbTipo);
      h = colHashBytes(h, &src->tmdbId, sizeof src->tmdbId);
      h = colHashTexto(h, src->midia); h = colHashTexto(h, src->ordenar);
      h = colHashTexto(h, src->ordem); h = colHashBytes(h, &src->traktLista, sizeof src->traktLista);
    }
  }
  pthread_mutex_unlock(&colTrava);
  return h;
}
// O ADDON DE UM GRUPO DE COLECOES, quando ha um so. Um grupo e um conjunto de
// pastas, cada pasta com fontes de varios addons (ou TMDB/Trakt), entao o
// "addon da colecao" nao existe em geral — mas na pratica quase toda colecao
// aponta para um addon so, e e assim que a tela de fileiras consegue agrupa-la
// junto dos catalogos dele em vez de num bloco "Colecao" a parte. Devolve o
// addonId dominante quando ele responde por TODAS as fontes de addon do grupo,
// senao "" (grupo misto fica como "Colecao").
int col_grupo_addon(const char *name, char *dst, unsigned n) {
  int i, k;
  char dono[96] = "";
  if (n) dst[0] = 0;
  for (i = 0; i < count; i++) {
    if (strcasecmp(name, PASTA(i).group)) continue;
    for (k = 0; k < PASTA(i).nSources; k++) {
      const ColSource *sc = &PASTA(i).sources[k];
      if (sc->prov[0] || !sc->addonId[0]) continue;   // TMDB/Trakt nao e addon
      if (!dono[0]) snprintf(dono, sizeof dono, "%s", sc->addonId);
      else if (strcmp(dono, sc->addonId)) return 0;   // misto
    }
  }
  if (!dono[0]) return 0;
  snprintf(dst, n, "%s", dono);
  return 1;
}

int col_forma_texto(const char *s) {
  if (s && !strcasecmp(s, "POSTER")) return COL_FORMA_POSTER;
  if (s && (!strcasecmp(s, "LANDSCAPE") || !strcasecmp(s, "WIDE"))) return COL_FORMA_PAISAGEM;
  return COL_FORMA_QUADRADO;
}

int col_grupo_forma(const char *name) {
  int conta[COL_FORMA_N] = {0}, primeira = -1, melhor, i;
  for (i = 0; i < count; i++) {
    int f = PASTA(i).forma;
    if (strcasecmp(name, PASTA(i).group) || f < 0 || f >= COL_FORMA_N) continue;
    if (primeira < 0) primeira = f;
    conta[f]++;
  }
  if (primeira < 0) return COL_FORMA_PAISAGEM;
  melhor = primeira;
  for (i = 0; i < COL_FORMA_N; i++) if (conta[i] > conta[melhor]) melhor = i;
  return melhor;
}

int col_grupo(const char *name,int *indices,int max) {
  int n=0;for(int i=0;i<count&&n<max;i++) if(!strcasecmp(name,PASTA(i).group)) indices[n++]=i;return n;
}
// RESOLVE A BASE ANTES DE COMPARAR, e isso e o conserto de verdade do #18.
//
// Era o unico leitor de `folders[]` que NAO passava por col_folder(), e por
// isso o unico que via a fonte crua. Uma fonte da CONTA chega com `addonId` e
// SEM URL (ver lerColecaoWeb), e a URL so existe depois que alguem le o
// manifesto daquele addon. A sequencia esta medida na C9 e anotada em
// descoberta.c (geracaoPedida): desc_iniciar() em 0,9 s, o sync aplica o que
// veio da conta em ~2 s, e os manifestos so sao lidos em ~7 s — colecoes e
// addons chegam no MESMO bloco de sync_passo, entao a colecao e sempre guardada
// antes de qualquer manifesto ter sido lido. Ou seja: no instante em que
// col_definir_json guarda a fonte, addons_base_por_id ainda devolve "" — a
// fonte fica com base VAZIA e esta funcao nunca casava com a base real que a
// descoberta lhe passa.
//
// Resultado: o catalogo que esta dentro de uma colecao nao era reconhecido como
// tal e virava fileira solta na home, exatamente o que o relator do #18 continua
// vendo depois do v1.0.11. O conserto daquela versao (pular o catalogo que ja
// aparece numa pasta) estava certo e simplesmente nunca disparava para quem tem
// colecao da CONTA — que no Tizen e o unico caminho possivel, porque o
// collections.json nao vai no .wgt (ver #10). No aparelho de quem consertou as
// pastas vinham do pacote, com `base` escrita no arquivo, e por isso funcionava.
//
// O unico caminho que resolvia a base era col_folder(), chamado do DESENHO da
// home — uma corrida contra o fio da descoberta, o que explica "as vezes".
//
// CUSTO, medido e nao suposto (tests/colcusto.c no Mac M-series, -O1, 32 pastas
// x 8 fontes = 256 fontes, 1.000.000 de chamadas no PIOR caso, em que nada casa
// e as duas varreduras vao ate o fim): 2048 e 2053 ms antes, 2101 e 2116 ms
// depois. Sao ~53 ns a mais por chamada, 2,6%, para 256 fontes — resolverBases
// vira um teste de `base[0]` por fonte e nao chama addons_base_por_id nenhuma
// vez depois que a base entrou. A montagem chama isto uma vez por catalogo
// declarado: com os 605 do Xperience sao ~32 us a mais no ciclo inteiro.
// QUANTAS FONTES DE COLECAO AINDA NAO TEM BASE. Enquanto a base e "", a fonte
// nao casa com nada e o catalogo dela vira fileira solta (#18). A base so
// aparece depois que o manifesto do addon e lido — na LG, 14 s depois do
// arranque. Este numero e o que separa "a colecao nao chegou" de "a colecao
// chegou mas ainda nao da para reconhece-la", que produzem o MESMO sintoma.
int col_fontes_sem_base(void) {
  int i, s, n = 0;
  pthread_mutex_lock(&colTrava);
  for (i = 0; i < count; i++) {
    for (s = 0; s < PASTA(i).nSources; s++)
      if (!PASTA(i).sources[s].prov[0] && !PASTA(i).sources[s].base[0] &&
          !addons_base_por_id(PASTA(i).sources[s].addonId)[0]) n++;
  }
  pthread_mutex_unlock(&colTrava);
  return n;
}

// O OUTRO LADO DA COMPARACAO. Base REDIGIDA: a fonte do Xperience carrega um
// JWT no caminho e este log vai para relato de defeito.
void col_despejar_fontes(int max) {
  char seg[120];
  int i, s2, n = 0;
  pthread_mutex_lock(&colTrava);
  for (i = 0; i < count && n < max; i++) {
    resolverBases(&PASTA(i));
    for (s2 = 0; s2 < PASTA(i).nSources && n < max; s2++, n++) {
      const ColSource *v = &PASTA(i).sources[s2];
      // O addonId ENTRA no despejo, e ele e o campo que decide.
      //
      // Uma fonte sem base nao esta "meio pronta": ela quer um addon que o app
      // nao soube apontar. Sem o id nao da para dizer se o addon nao esta
      // instalado, se o manifesto dele falhou, ou se o id mudou dos dois lados
      // — tres causas com o mesmo "fontes-sem-base>0". Um relator do #18 mandou
      // colecoes=137 e fontes-sem-base=360: sem esta linha nao havia como saber
      // QUAIS 360.
      if (v->prov[0])
        printf("[col]   fonte[%s/%s]: prov=%s tmdbTipo=%s tmdbId=%ld lista=%ld midia=%s\n",
               PASTA(i).group, PASTA(i).title, v->prov, v->tmdbTipo,
               v->tmdbId, v->traktLista, v->midia);
      else
        printf("[col]   fonte[%s/%s]: addon=%s base=%s tipo=%s id=%s\n",
               PASTA(i).group, PASTA(i).title,
               v->addonId[0] ? v->addonId : "(sem id)",
               v->base[0] ? rede_url_publica(v->base, seg, sizeof seg)
                          : "(NAO RESOLVIDA)",
               v->type, v->catId);
    }
  }
  pthread_mutex_unlock(&colTrava);
}

// POR QUE ESTA FILEIRA NAO FOI ENGOLIDA. O despejo de fontes nao respondia
// isso: com 137 pastas ele mostra as 6 primeiras, todas da MESMA pasta, e um
// relator do #18 mandou exatamente isso — seis fontes de "Streaming/Netflix"
// que nao tem nada a ver com as fileiras soltas dele. Amostra cega nao serve
// para comparar dois lados.
//
// Aqui a pergunta e feita ao contrario: dada a fileira, ATE ONDE ela chegou
// antes de nao casar. Os niveis sao cumulativos e a ordem e a da comparacao em
// col_por_catalogo:
//
//   0  nenhuma fonte tem esta base       — o addon nao esta em colecao nenhuma
//   1  base casa, `type` nao             — a colecao pede movie e a fileira e series
//   2  base e `type` casam, `catId` nao  — id de catalogo diferente dos dois lados
//   3  os tres casam                     — e ai o motivo NAO e o casamento: o
//                                          grupo esta oculto (ver
//                                          dentroDeColecaoVisivelBase)
//
// Nada de URL sai daqui de proposito. O que o relator precisa mandar e o
// NIVEL, e a base do Xperience leva um JWT no caminho — imprimi-la redigida
// esconderia justamente o trecho que diferencia duas bases, e imprimi-la
// inteira publicaria a credencial dele num relato de defeito.
int col_diagnostico(const char *base, const char *type, const char *id,
                    char *grupo, unsigned n) {
  int i, s, melhor = 0;
  if (grupo && n) grupo[0] = 0;
  if (!base || !base[0] || !type || !id) return 0;
  pthread_mutex_lock(&colTrava);
  for (i = 0; i < count; i++) {
    for (s = 0; s < PASTA(i).nSources; s++) {
      const ColSource *v = &PASTA(i).sources[s];
      int nivel;
      if (v->prov[0]) continue;   // fonte tmdb/trakt nao casa com catalogo de addon
      const char *b = v->base[0] ? v->base : addons_base_por_id(v->addonId);
      if (strcmp(b, base)) continue;
      nivel = 1;
      if (!strcmp(v->type, type)) {
        nivel = 2;
        if (!strcmp(v->catId, id)) nivel = 3;
      }
      if (nivel > melhor) {
        melhor = nivel;
        if (grupo && n) snprintf(grupo, n, "%s", PASTA(i).group);
        if (melhor == 3) goto pronto;
      }
    }
  }
pronto:
  pthread_mutex_unlock(&colTrava);
  return melhor;
}

// A copia entregue a descoberta leva as fontes JUNTO: a pasta so aponta para o
// bloco do conjunto, e o proximo sync o libera.
typedef struct { ColFolder f; ColSource s[COL_SOURCE_MAX]; } ColCopia;
// Per-thread snapshot on the heap (pthread key, freed on thread exit). A
// `static __thread ColCopia` (~52 KB) inflated PT_TLS for every thread, and
// Tizen 4/5's manual ELF loader cannot initialize compiler TLS at all (#317).
static pthread_key_t colCopiaKey;
static pthread_once_t colCopiaOnce = PTHREAD_ONCE_INIT;
static int colCopiaKeyOk;
static void colCopiaCriar(void) { colCopiaKeyOk = pthread_key_create(&colCopiaKey, free) == 0; }
static ColCopia *colCopiaDoFio(void) {
  pthread_once(&colCopiaOnce, colCopiaCriar);
  if (!colCopiaKeyOk) return NULL;
  ColCopia *p = pthread_getspecific(colCopiaKey);
  if (!p) {
    p = calloc(1, sizeof *p);
    if (p && pthread_setspecific(colCopiaKey, p)) { free(p); p = NULL; }
  }
  return p;
}
const ColFolder *col_por_catalogo(const char *base,const char *type,const char *id) {
  // Base vazia nao pergunta nada: sem esta guarda uma consulta sem URL casava
  // com QUALQUER fonte cuja base ainda estivesse vazia — um falso positivo que
  // esconderia a fileira errada.
  if(!base||!base[0]||!type||!id) return NULL;
  // Discovery runs concurrently with main-thread account sync. Never let it
  // observe the cleared/partially parsed builder or keep a pointer that sync
  // can replace after the lock is released.
  ColCopia *copiaP = colCopiaDoFio();
  if (!copiaP) return NULL;
#define copia (*copiaP)
  const ColFolder *resultado = NULL;
  pthread_mutex_lock(&colTrava);
  for(int i=0;i<count;i++) {
    for(int s=0;s<PASTA(i).nSources;s++) {
      const ColSource *v=&PASTA(i).sources[s];
      const char *b = v->base[0] ? v->base : addons_base_por_id(v->addonId);
      if(!strcmp(b,base)&&!strcmp(v->type,type)&&!strcmp(v->catId,id)) {
        int ns = fontesValidas(&PASTA(i));
        copia.f = PASTA(i);
        memcpy(copia.s, PASTA(i).sources, sizeof(ColSource) * (size_t)ns);
        copia.f.sources = copia.s; copia.f.nSources = ns;
        resolverBases(&copia.f); resultado = &copia.f; goto pronto;
      }
    } }
pronto:
  pthread_mutex_unlock(&colTrava);
  return resultado;
#undef copia
}
/* Arte editorial: JPEG primeiro, PNG depois.
 *
 * O gerador escrevia PNG 4K e os heros somavam 142 MB — 45% do pacote inteiro,
 * para imagens SEM canal alfa (colortype 2, conferido nos arquivos), ou seja
 * pagando o preco do PNG sem usar nada do que ele oferece. Em JPEG a mesma arte
 * cabe numa fracao disso e a TV nao ve diferenca.
 *
 * A ordem importa e o PNG FICA como reserva: quem ja tem o pacote antigo
 * instalado, ou quem regerar a arte com a ferramenta antiga, continua com a
 * pagina ilustrada em vez de cair no fundo chapado. */
static int arteEditorial(char *saida,size_t n,const char *dir,const char *sub,
                         const char *id,const char *sufixo) {
  snprintf(saida,n,"%s/%s/%s-%s.jpg",dir,sub,id,sufixo);
  if(!access(saida,R_OK)) return 1;
  snprintf(saida,n,"%s/%s/%s-%s.png",dir,sub,id,sufixo);
  return !access(saida,R_OK);
}

static ColViewMode lerModoPasta(const char *obj, const char *fim) {
  char valor[40] = "";
  if (!js_texto_raiz_em(obj, fim, "viewMode", valor, sizeof valor)) return COL_VIEW_TABBED_GRID;
  char *inicio = valor, *final = valor + strlen(valor);
  while (inicio < final && isspace((unsigned char)*inicio)) inicio++;
  while (final > inicio && isspace((unsigned char)final[-1])) *--final = 0;
  if (!strcasecmp(inicio, "FOLLOW_LAYOUT")) return COL_VIEW_FOLLOW_LAYOUT;
  if (!strcasecmp(inicio, "ROWS")) return COL_VIEW_ROWS;
  return COL_VIEW_TABBED_GRID;
}

static int carregarPacote(const char *dir) {
  revisao++;
  semConta = 0;
  if (dir && dir != dirPacote) snprintf(dirPacote, sizeof dirPacote, "%s", dir);
  char path[700];snprintf(path,sizeof path,"%s/collections.json",dir);
  FILE *f=fopen(path,"rb");if(!f)return 0;
  fseek(f,0,SEEK_END);long size=ftell(f);rewind(f);
  if(size<2||size>4000000){fclose(f);return 0;}
  char *body=malloc((size_t)size+1);if(!body){fclose(f);return 0;}
  size_t got=fread(body,1,(size_t)size,f);body[got]=0;fclose(f);count=0;comecarMontagem();
  for(const char *g=js_array(body,NULL,"groups");g;g=js_prox(js_fim(g))) {
    const char *end=js_fim(g);char group[64],groupId[64]="";js_texto(g,end,"title",group,sizeof group);js_texto(g,end,"id",groupId,sizeof groupId);
    ColViewMode modo = lerModoPasta(g, end);
    for(const char *p=js_array(g,end,"folders");p&&vagaPasta(count);p=js_prox(js_fim(p))) {
      const char *pe=js_fim(p);ColFolder *v=&PASTA(count);memset(v,0,sizeof *v);
      if(!(v->sources=vagaFontes()))break;
      memset(v->sources,0,sizeof(ColSource)*COL_SOURCE_MAX);
      snprintf(v->group,sizeof v->group,"%s",group);snprintf(v->groupId,sizeof v->groupId,"%s",groupId);
      v->viewMode = modo;
      js_texto(p,pe,"id",v->id,sizeof v->id);js_texto(p,pe,"title",v->title,sizeof v->title);
      js_texto(p,pe,"cover",v->cover,sizeof v->cover);js_texto(p,pe,"hero",v->hero,sizeof v->hero);js_texto(p,pe,"logo",v->logo,sizeof v->logo);
      localiza(v->cover,sizeof v->cover,dir);localiza(v->hero,sizeof v->hero,dir);localiza(v->logo,sizeof v->logo,dir);
      v->hideTitle=js_num(p,pe,"hideTitle",0);v->frames=js_num(p,pe,"frames",0);
      js_texto(p,pe,"coverEmoji",v->coverEmoji,sizeof v->coverEmoji);
      js_texto(p,pe,"heroVideoUrl",v->heroVideo,sizeof v->heroVideo);
      v->focusGifOn=1;
      if(v->frames<0||v->frames>90)v->frames=0;
      /* O pacote nao traz tileShape: sem ele fica PAISAGEM (o zero), que e o
         desenho para o qual a arte curada dele foi feita. */
      { char forma[16]=""; if(js_texto(p,pe,"tileShape",forma,sizeof forma)) v->forma=col_forma_texto(forma); }
      snprintf(v->frameDir,sizeof v->frameDir,"%s/collections/%s",dir,v->id);
      /* Local paired artwork survives catalog imports. Activate only a complete pair. */
      char editorial[512];
      if(arteEditorial(editorial,sizeof editorial,dir,"editorial",v->id,"home")&&
         arteEditorial(v->detailHero,sizeof v->detailHero,dir,"editorial",v->id,"detail")) {
        snprintf(v->hero,sizeof v->hero,"%s",editorial);v->editorial=1;
      } else v->detailHero[0]=0;
      char cinematic[512],cinematicDetail[512];
      if(arteEditorial(cinematic,sizeof cinematic,dir,"cinematic",v->id,"home")&&
         arteEditorial(cinematicDetail,sizeof cinematicDetail,dir,"cinematic",v->id,"detail")) {
        snprintf(v->hero,sizeof v->hero,"%s",cinematic);
        snprintf(v->detailHero,sizeof v->detailHero,"%s",cinematicDetail);
        v->editorial=2;
      }
      for(const char *s=js_array(p,pe,"sources");s&&v->nSources<COL_SOURCE_MAX;s=js_prox(js_fim(s))) {
        const char *se=js_fim(s);ColSource *a=&v->sources[v->nSources];
        js_texto(s,se,"title",a->title,sizeof a->title);lerBase(s,se,"base",a,v->title);
        js_texto(s,se,"type",a->type,sizeof a->type);js_texto(s,se,"catId",a->catId,sizeof a->catId);js_texto(s,se,"genre",a->genre,sizeof a->genre);
        if(a->base[0]&&a->type[0]&&a->catId[0])v->nSources++;
      }
      v->local=1;
      if(v->nSources&&v->title[0]){nNovas+=v->nSources;count++;}
    }
  }free(body);fecharMontagem();aplicarExtras();aplicarNomes();aplicarLocal();return count;
}
int col_carregar(const char *dir) {
  pthread_mutex_lock(&colTrava);
  int n = carregarPacote(dir);
  pthread_mutex_unlock(&colTrava);
  return n;
}
static const char *fundoColecao(const ColFolder *f) {
#ifdef NV_TPK_NUVIO_HOME
  if (f->hasLocalGroupBackdrop) return f->localGroupBackdrop;
#endif
  return f->groupBackdrop;
}
const char *col_banner(const ColFolder *f) {
  if (!f) return "";
  if (f->hero[0]) return f->hero;
  if (f->cover[0]) return f->cover;
  return fundoColecao(f);
}
const char *col_capa(const ColFolder *f) {
  if (!f) return "";
  return f->cover[0] ? f->cover : fundoColecao(f);
}
void col_cor(const ColFolder *f,float *r,float *g,float *b) {
  *r=.16f;*g=.23f;*b=.30f;if(!f)return;
  const MarcaStream *m=marca_stream(f->title);
  if(m){*r=m->r;*g=m->g;*b=m->b;}
  else if(strstr(f->title,"Letterboxd")){*r=.07f;*g=.32f;*b=.21f;}
  else if(!strcmp(f->group,"Awards")){*r=.40f;*g=.31f;*b=.095f;}
  else if(!strcmp(f->group,"Directors")){*r=.29f;*g=.24f;*b=.19f;}
}

// ---------------------------------------------------------------- conta

// A base da fonte na MESMA forma de addons_base (nv_addon_base, addonurl.h):
// sem /manifest.json nem barra final, com a query — e o que faz a comparacao
// com a lista de addons e o pedido de catalogo (nv_addon_url) baterem.
static void tirarManifest(char *base) {
  char t[NV_ADDON_URL_MAX];
  nv_addon_base(base, t, sizeof t);
  memcpy(base, t, strlen(t) + 1);   // nunca cresce: so tira
}

// Uma colecao do web -> N pastas em `folders`. Mesma traducao de
// tools/import-collections.mjs, sem baixar arte: cover/hero/logo ficam como URL
// e tex_cache baixa quando desenhar.
// POR QUE UMA PASTA SOME INTEIRA, contado em vez de silencioso.
//
// Uma pasta so entra com pelo menos UMA fonte utilizavel e um titulo. As
// descartadas nao deixavam rastro nenhum: quem instalava uma colecao na conta e
// nao a via na TV nao tinha como saber se ela nao chegou, se chegou vazia, ou se
// foi recusada aqui — e os tres tem conserto diferente. E o issue #13.
static int fPulProvedor, fPulSemFonte, fPulSemTitulo, fPulCheio, fGifCortado;
static char fPrimeiraPulada[128];

// Devolve 0 quando a colecao NAO COUBE (teto de pastas, de fontes ou falta de
// memoria). Quem chama desfaz a colecao inteira: cortar no meio deixava a
// colecao com parte das pastas e o resto das fontes solto na Home (#255).
static int lerColecaoWeb(const char *c, const char *ce) {
  char group[64] = "", groupId[64] = "", fundo[512] = "";   // js_texto nao zera o que nao acha
  js_texto_raiz_em(c, ce, "title", group, sizeof group);
  js_texto_raiz_em(c, ce, "id", groupId, sizeof groupId);
  js_texto_raiz_em(c, ce, "backdropImageUrl", fundo, sizeof fundo);
  if (!group[0]) return 1;
  ColViewMode modo = lerModoPasta(c, ce);
  // A disp da colecao na conta (pin/view/glow/showAll): sem morar em lugar
  // nenhum, o export devolveria os padroes por cima dos valores da conta.
  if (groupId[0]) {
    ColContaDisp *dc = NULL;
    char vm[24] = "", b[8];
    int i;
    for (i = 0; i < nDispsConta; i++)
      if (!strcmp(dispsConta[i].grupoId, groupId)) dc = &dispsConta[i];
    if (!dc && nDispsConta < COL_CONTA_DISP_MAX) {
      dc = &dispsConta[nDispsConta++];
      memset(dc, 0, sizeof *dc);
      snprintf(dc->grupoId, sizeof dc->grupoId, "%s", groupId);
    }
    if (dc) {
      snprintf(dc->backdrop, sizeof dc->backdrop, "%s", fundo);
      dc->pin = js_bruto(c, ce, "pinToTop", b, sizeof b) && strstr(b, "true") ? 1 : 0;
      dc->glow = !(js_bruto(c, ce, "focusGlowEnabled", b, sizeof b) && strstr(b, "false"));
      dc->showAll = !(js_bruto(c, ce, "showAllTab", b, sizeof b) && strstr(b, "false"));
      js_texto_raiz_em(c, ce, "viewMode", vm, sizeof vm);
      dc->view = !strcasecmp(vm, "ROWS") ? 1 : !strcasecmp(vm, "FOLLOW_LAYOUT") ? 2 : 0;
    }
  }
  for (const char *p = js_array(c, ce, "folders"), *pe = NULL; p; p = js_prox(pe)) {
    if (!vagaPasta(count)) return 0;
    pe = js_fim(p); ColFolder *v = &PASTA(count); memset(v, 0, sizeof *v);
    if (!(v->sources = vagaFontes())) return 0;
    snprintf(v->group, sizeof v->group, "%s", group);
    snprintf(v->groupId, sizeof v->groupId, "%s", groupId);
    v->viewMode = modo;
    js_texto_raiz_em(p, pe, "id", v->id, sizeof v->id); js_texto_raiz_em(p, pe, "title", v->title, sizeof v->title);
    js_texto(p, pe, "coverImageUrl", v->cover, sizeof v->cover);
    js_texto(p, pe, "coverEmoji", v->coverEmoji, sizeof v->coverEmoji);
    js_texto(p, pe, "heroBackdropUrl", v->hero, sizeof v->hero);
    js_texto(p, pe, "heroVideoUrl", v->heroVideo, sizeof v->heroVideo);
    snprintf(v->groupBackdrop, sizeof v->groupBackdrop, "%s", fundo);
    js_texto(p, pe, "titleLogoUrl", v->logo, sizeof v->logo);
    // GIF DE FOCO (#29). Fica como URL, igual a cover/hero/logo: quem for
    // anima-lo pede o arquivo ao cache de disco (tex_arquivo) na hora em que o
    // cartaz recebe foco. O campo pode simplesmente nao vir — pasta sem
    // animacao e o caso comum, e ai `focusGif` continua vazio.
    //
    // focusGifEnabled:false DESLIGA a animacao mesmo com a URL presente, que e
    // a mesma regra de tools/import-collections.mjs. Ausente vale como ligado.
    js_texto(p, pe, "focusGifUrl", v->focusGif, sizeof v->focusGif);
    // A URL crua fica no cache da conta: o clear logo abaixo (enabled=false)
    // e so para a Home nao animar; o export devolve URL + flag separados.
    if (v->focusGif[0] && groupId[0] && v->id[0] && nGifsConta < COL_CONTA_GIF_MAX) {
      ColContaGif *gc = &gifsConta[nGifsConta++];
      memset(gc, 0, sizeof *gc);
      snprintf(gc->grupoId, sizeof gc->grupoId, "%s", groupId);
      snprintf(gc->pastaId, sizeof gc->pastaId, "%s", v->id);
      snprintf(gc->url, sizeof gc->url, "%s", v->focusGif);
    }
    // URL QUE NAO COUBE (#141): js_texto corta calado no tamanho do campo, e
    // uma URL cortada nao e URL — baixaria um 404 ou outra coisa, e o cartaz
    // ficaria parado sem dizer nada. Cheia ate o ultimo byte = cortada:
    // descarta e conta (a linha do fim diz quantas).
    if (strlen(v->focusGif) >= sizeof v->focusGif - 1) { v->focusGif[0] = 0; fGifCortado++; }
    if (strlen(v->cover) >= sizeof v->cover - 1) { v->cover[0] = 0; fGifCortado++; }
    { char b[8]; v->hideTitle = js_bruto(p, pe, "hideTitle", b, sizeof b) && strstr(b, "true") ? 1 : 0; }
    // FORMA DO CARTAO: tileShape, e posterShape como o web aceita
    // (homeScreen.js le `item.tileShape || item.posterShape`). Ausente vira
    // quadrado, que e o que o web desenha para a mesma pasta.
    { char forma[16] = "";
      if (!js_texto(p, pe, "tileShape", forma, sizeof forma))
        js_texto(p, pe, "posterShape", forma, sizeof forma);
      v->forma = col_forma_texto(forma); }
    { char b[8]; v->focusGifOn = 1;
      if (js_bruto(p, pe, "focusGifEnabled", b, sizeof b) && strstr(b, "false")) { v->focusGif[0] = 0; v->focusGifOn = 0; } }
    const char *src = js_array(p, pe, "sources");
    if (!src) src = js_array(p, pe, "catalogSources");
    for (const char *s = src, *se = NULL; s && v->nSources < COL_SOURCE_MAX; s = js_prox(se)) {
      se = js_fim(s); ColSource *a = &v->sources[v->nSources]; char prov[16] = "";
      memset(a, 0, sizeof *a);
      js_texto(s, se, "provider", prov, sizeof prov);
      // Fontes nao-addon (issue #44): o editor do site grava provider "tmdb"
      // (listas, colecoes, pessoas/diretores, empresas, redes ou um discover
      // com filtros) e "trakt" (listas publicas). Nao sao catalogos de addon:
      // carregam campos proprios e quem busca os itens e o vertudo, via
      // desc_vertudo_fonte. Antes disto a pasta ficava com nSources==0 e era
      // descartada inteira — era a colecao "instalada no site" que nunca
      // aparecia na TV.
      if (!strcasecmp(prov, "tmdb")) {
        js_texto(s, se, "title", a->title, sizeof a->title);
        js_texto(s, se, "tmdbSourceType", a->tmdbTipo, sizeof a->tmdbTipo);
        a->tmdbId = (long)js_num(s, se, "tmdbId", 0.0);
        js_texto(s, se, "mediaType", a->midia, sizeof a->midia);
        js_texto(s, se, "sortBy", a->ordenar, sizeof a->ordenar);
        js_bruto(s, se, "filters", a->filtros, sizeof a->filtros);
        if (!a->title[0])
          snprintf(a->title, sizeof a->title, "%s", a->tmdbTipo[0] ? a->tmdbTipo : "TMDB");
        snprintf(a->prov, sizeof a->prov, "tmdb"); v->nSources++; continue;
      }
      if (!strcasecmp(prov, "trakt")) {
        js_texto(s, se, "title", a->title, sizeof a->title);
        a->traktLista = (long)js_num(s, se, "traktListId", 0.0);
        js_texto(s, se, "mediaType", a->midia, sizeof a->midia);
        js_texto(s, se, "sortBy", a->ordenar, sizeof a->ordenar);
        js_texto(s, se, "sortHow", a->ordem, sizeof a->ordem);
        if (!a->title[0]) snprintf(a->title, sizeof a->title, "Lista Trakt");
        if (a->traktLista <= 0) { fPulProvedor++; continue; }
        snprintf(a->prov, sizeof a->prov, "trakt"); v->nSources++; continue;
      }
      if (prov[0] && strcasecmp(prov, "addon")) { fPulProvedor++; continue; }
      if (!lerBase(s, se, "addonBaseUrl", a, v->title)) lerBase(s, se, "addon_base_url", a, v->title);
      tirarManifest(a->base);
      js_texto(s, se, "addonId", a->addonId, sizeof a->addonId);
      if (!a->base[0]) baseCabe(a, addons_base_por_id(a->addonId));
      js_texto(s, se, "type", a->type, sizeof a->type);
      if (!js_texto(s, se, "catalogId", a->catId, sizeof a->catId)) js_texto(s, se, "catalog_id", a->catId, sizeof a->catId);
      if (!js_texto(s, se, "title", a->title, sizeof a->title) && !js_texto(s, se, "catalogName", a->title, sizeof a->title))
        snprintf(a->title, sizeof a->title, "%s", a->catId);
      js_texto(s, se, "genre", a->genre, sizeof a->genre);
      if (!strcmp(a->genre, "None")) a->genre[0] = 0;
      // Sem base MAS com addonId entra: a base chega quando a sonda ler o manifesto.
      if ((a->base[0] || a->addonId[0]) && a->type[0] && a->catId[0]) v->nSources++;
    }
    if (v->nSources && v->title[0]) {
      if (nNovas + v->nSources > COL_FONTES_MAX) return 0;
      nNovas += v->nSources; count++;
    } else {
      if (!v->nSources) fPulSemFonte++; else fPulSemTitulo++;
      if (!fPrimeiraPulada[0] && v->title[0])
        snprintf(fPrimeiraPulada, sizeof fPrimeiraPulada, "%s", v->title);
    }
  }
  return 1;
}

// URL de fundo do Xperience com estilo escolhido: covers/<estilo>/ que nao e
// o default. So o host e o sufixo importam; o nome do estilo e do CDN.
static int xperienceEstilo(const char *url) {
  const char *c;
  if (!url || !strstr(url, "cdn.xperience-app.com/")) return 0;
  c = strstr(url, "/covers/");
  if (!c || !strstr(c, ".backdrop.")) return 0;
  return strncmp(c, "/covers/default/", 16) != 0;
}

// "ARTE DAS PASTAS DA CONTA" (Ajustes, desligado de fabrica). Desligado, a
// pasta da conta que casa com uma do pacote fica com a arte curada do pacote
// (a regra de sempre, logo abaixo). Ligado, a capa, o fundo e o logo que a
// conta manda vencem — o que a conta nao tem continua o do pacote.
//
// Trocar o ajuste refaz o casamento na hora (col_arte_conta): folders[] ja tem
// a arte da regra anterior, entao o pacote e relido e a ultima resposta da
// conta, guardada aqui, e aplicada de novo.
static int arteConta;
static char *ultimoJson;
static int ultimoComConta;

// Only a complete array in a recognized response can replace the account
// snapshot. A missing RPC row, null, or a truncated response is not a deletion.
static const char *jsonEspacos(const char *p) {
  while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n') p++;
  return p;
}

static const char *jsonCadeia(const char *p) {
  if (*p++ != '"') return NULL;
  while (*p && *p != '"') {
    if ((unsigned char)*p < 0x20) return NULL;
    if (*p++ != '\\') continue;
    if (!*p) return NULL;
    if (*p == 'u') {
      p++;
      for (int i = 0; i < 4; i++, p++)
        if (!((*p >= '0' && *p <= '9') || (*p >= 'a' && *p <= 'f') ||
              (*p >= 'A' && *p <= 'F'))) return NULL;
    } else {
      if (!strchr("\"\\/bfnrt", *p)) return NULL;
      p++;
    }
  }
  return *p == '"' ? p + 1 : NULL;
}

// js_fim locates a closing delimiter, but does not validate JSON grammar.
// Validate every value, including fields after collections, before accepting
// an authoritative snapshot or admitting it to the last-good sync cache.
static const char *jsonValor(const char *p, unsigned profundidade) {
  p = jsonEspacos(p);
  if (profundidade > 64) return NULL;
  if (*p == '"') return jsonCadeia(p);
  if (*p == '{' || *p == '[') {
    int objeto = *p++ == '{';
    char fecha = objeto ? '}' : ']';
    p = jsonEspacos(p);
    if (*p == fecha) return p + 1;
    for (;;) {
      if (objeto) {
        if (!(p = jsonCadeia(p))) return NULL;
        p = jsonEspacos(p);
        if (*p++ != ':') return NULL;
      }
      if (!(p = jsonValor(p, profundidade + 1))) return NULL;
      p = jsonEspacos(p);
      if (*p == fecha) return p + 1;
      if (*p++ != ',') return NULL;
      p = jsonEspacos(p);
    }
  }
  if (!strncmp(p, "true", 4)) return p + 4;
  if (!strncmp(p, "false", 5)) return p + 5;
  if (!strncmp(p, "null", 4)) return p + 4;
  if (*p == '-') p++;
  if (*p == '0') p++;
  else {
    if (*p < '1' || *p > '9') return NULL;
    do { p++; } while (*p >= '0' && *p <= '9');
  }
  if (*p == '.') {
    p++;
    if (*p < '0' || *p > '9') return NULL;
    do { p++; } while (*p >= '0' && *p <= '9');
  }
  if (*p == 'e' || *p == 'E') {
    p++;
    if (*p == '+' || *p == '-') p++;
    if (*p < '0' || *p > '9') return NULL;
    do { p++; } while (*p >= '0' && *p <= '9');
  }
  return p;
}

static int jsonCompleto(const char *p) {
  const char *fim = p ? jsonValor(p, 0) : NULL;
  return fim && !*jsonEspacos(fim);
}

// The display-text decoder normalizes escaped whitespace. A JSON snapshot
// needs the exact decoded controls, so invalid controls inside strings cannot
// become valid spaces and an embedded NUL cannot hide a malformed suffix.
static int jsonDecodificar(const char *p, char *saida) {
  p++;
  while (*p != '"') {
    if (*p != '\\') { *saida++ = *p++; continue; }
    p++;
    if (*p == 'u') {
      char hex[5], trecho[15], utf8[8];
      memcpy(hex, p + 1, 4); hex[4] = 0;
      unsigned cp = (unsigned)strtoul(hex, NULL, 16);
      int n = 6;
      if (!cp) return 0;
      if (cp >= 0xD800 && cp <= 0xDBFF && !strncmp(p + 5, "\\u", 2)) {
        memcpy(hex, p + 7, 4);
        unsigned lo = (unsigned)strtoul(hex, NULL, 16);
        if (lo >= 0xDC00 && lo <= 0xDFFF) n = 12;
      }
      trecho[0] = '"'; memcpy(trecho + 1, p - 1, (size_t)n);
      trecho[n + 1] = '"'; trecho[n + 2] = 0;
      if (!js_cadeia(trecho, utf8, sizeof utf8)) return 0;
      size_t k = strlen(utf8); memcpy(saida, utf8, k); saida += k;
      p += n - 1;
    } else {
      char c = *p++;
      switch (c) {
        case 'b': c = '\b'; break;
        case 'f': c = '\f'; break;
        case 'n': c = '\n'; break;
        case 'r': c = '\r'; break;
        case 't': c = '\t'; break;
      }
      *saida++ = c;
    }
  }
  *saida = 0;
  return 1;
}

static const char *valorColecoes(const char *p, const char *nome) {
  if (!p || *p++ != '{') return NULL;
  for (;;) {
    const char *k;
    while (*p && (unsigned char)*p <= ' ') p++;
    if (*p != '"') return NULL;
    k = p++;
    while (*p && *p != '"') { if (*p == '\\' && p[1]) p++; p++; }
    if (!*p) return NULL;
    p++;
    int mesma = (size_t)(p - k) == strlen(nome) && !strncmp(k, nome, (size_t)(p - k));
    while (*p && (unsigned char)*p <= ' ') p++;
    if (*p++ != ':') return NULL;
    while (*p && (unsigned char)*p <= ' ') p++;
    if (mesma) return p;
    if (*p == '{' || *p == '[') p = js_fim(p);
    else if (*p == '"') {
      p++;
      while (*p && *p != '"') { if (*p == '\\' && p[1]) p++; p++; }
      if (*p) p++;
    } else while (*p && *p != ',' && *p != '}') p++;
    while (*p && (unsigned char)*p <= ' ') p++;
    if (*p++ != ',') return NULL;
  }
}

static int arrayCompleto(const char *p) {
  const char *f, *v;
  if (!p || *p != '[') return 0;
  f = js_fim(p);
  if (!f || f <= p || f[-1] != ']') return 0;
  v = p + 1;
  while (*v && (unsigned char)*v <= ' ') v++;
  if (*v == ']') return 1;
  for (;;) {
    if (*v != '{') return 0;
    v = js_fim(v);
    if (!v || v >= f || v[-1] != '}') return 0;
    while (*v && (unsigned char)*v <= ' ') v++;
    if (*v == ']') return v == f - 1;
    if (*v++ != ',') return 0;
    while (*v && (unsigned char)*v <= ' ') v++;
  }
}

static int prepararResposta(const char *json, char **solto, const char **arrOut) {
  if (!jsonCompleto(json)) return 0;
  while (*json && (unsigned char)*json <= ' ') json++;
  const char *f = js_fim(json);
  if ((*json != '{' && *json != '[') || !f || f <= json ||
      f[-1] != (*json == '{' ? '}' : ']')) return 0;
  const char *resto = f;
  while (*resto && (unsigned char)*resto <= ' ') resto++;
  if (*resto) return 0;
  const char *linha = *json == '[' ? js_raiz_array(json) : json;
  const char *v = linha ? valorColecoes(linha, "\"collections_json\"") : NULL;
  int embrulhado = v != NULL;
  if (v) {
    if (*v == '"') {
      size_t n = strlen(v);
      *solto = malloc(n + 1);
      if (!*solto || !jsonDecodificar(v, *solto)) return 0;
      json = *solto;
      if (!jsonCompleto(json)) return 0;
    } else json = v;
  }
  while (*json && (unsigned char)*json <= ' ') json++;
  f = js_fim(json);
  if ((*json != '{' && *json != '[') || !f || f <= json ||
      f[-1] != (*json == '{' ? '}' : ']')) return 0;
  if (*solto) {
    resto = f;
    while (*resto && (unsigned char)*resto <= ' ') resto++;
    if (*resto) return 0;
  }
  const char *array = *json == '[' ? json : valorColecoes(json, "\"collections\"");
  // An empty outer RPC result contains no saved snapshot. An explicit
  // collections/collections_json empty array is authoritative.
  int explicito = *json != '[' || embrulhado;
  if (!arrayCompleto(array)) return 0;
  const char *primeiro = array + 1;
  while (*primeiro && (unsigned char)*primeiro <= ' ') primeiro++;
  if (*primeiro == ']' && !explicito) return 0;
  // Validate identities and the folder arrays before mutating anything. A
  // response cut between collections must not publish a partial snapshot.
  //
  // O FIM DE CADA OBJETO E ACHADO UMA VEZ. js_fim varre o objeto inteiro, e esta
  // validacao chamava js_fim(p) tres vezes por colecao e por pasta (mais o
  // valorColecoes repetido): perfil de tests/sync_aplicar_perf.sh, 60% do custo
  // do ciclo de sync era js_fim. Na TV do dono (Mali-G52, A55) o ciclo inteiro
  // pesava 59-95 ms num quadro so, a cada cinco minutos.
  for (const char *p = *primeiro == ']' ? NULL : primeiro, *pFim; p; p = js_prox(pFim)) {
    char id[96] = "", titulo[128] = "";
    pFim = js_fim(p);
    js_texto_raiz_em(p, pFim, "id", id, sizeof id);
    js_texto_raiz_em(p, pFim, "title", titulo, sizeof titulo);
    const char *pastas = valorColecoes(p, "\"folders\"");
    if (!id[0] || !titulo[0] || !arrayCompleto(pastas)) {
      return 0;
    }
    for (const char *pf = js_raiz_array(pastas), *pfFim; pf; pf = js_prox(pfFim)) {
      id[0] = titulo[0] = 0;
      pfFim = js_fim(pf);
      js_texto_raiz_em(pf, pfFim, "id", id, sizeof id);
      js_texto_raiz_em(pf, pfFim, "title", titulo, sizeof titulo);
      const char *fontes = valorColecoes(pf, "\"sources\"");
      if (!fontes) fontes = valorColecoes(pf, "\"catalogSources\"");
      if (!id[0] || !titulo[0] || !arrayCompleto(fontes)) return 0;
    }
  }
  // MEDIDO na conta real: collections_json e o ARRAY direto, nao {collections}.
  // js_raiz_array pula o '[' e para no primeiro elemento, como js_array faz.
  *arrOut = *primeiro == ']' ? NULL : primeiro;
  return 1;
}

int col_resposta_valida(const char *json) {
  char *solto = NULL;
  const char *arr = NULL;
  int ok = prepararResposta(json, &solto, &arr);
  free(solto);
  return ok;
}

static int definirJson(const char *json) {
  char *solto = NULL;
  int fundosXp = 0, arteDaConta = 0;
  const char *arr = NULL;
  int antes, nConta;
  const char *original = json;
  if (!prepararResposta(json, &solto, &arr)) {
    printf("[collections] missing or incomplete account snapshot retained\n");
    free(solto); return 0;
  }
  // O cache de disp/gif DA CONTA nasce deste snapshot (lerColecaoWeb o
  // preenche); um snapshot invalido nao chega aqui e o antigo fica valendo.
  nDispsConta = 0;
  nGifsConta = 0;
  int antesTela = count;
  int recarregou = 0;
  // O QUE ESTA NA TELA, antes de mexer: decide no fim se a Home remonta.
  for (int i = 0; i < count; i++) resolverBases(&PASTA(i));
  unsigned long long assinaturaAntes = assinatura();
  // Depois de uma troca de perfil folders[] esta vazio: recarrega o pacote para
  // o casamento de arte abaixo ter com quem casar. A revisao volta ao que era —
  // quem decide se a home remonta e o resultado, nao esta recarga.
  if (semConta && arr && dirPacote[0]) {
    unsigned rev = revisao;
    carregarPacote(dirPacote);
    revisao = rev;
    recarregou = 1;
  }
  antes = count;
  // A conta manda o CONJUNTO e a ordem. Mas o pacote traz as mesmas pastas
  // (mesmo id: o collections.json e gerado do perfil do dono) com arte editorial,
  // quadros de animacao e ajustes curados que a conta nao tem — a versao local
  // da pasta e a que fica, com grupo e titulo da conta. Sem isto cada pull
  // trocava a arte curada pela capa crua do CDN.
  //
  // So os CABECALHOS (~4 KB cada): as fontes delas nao sao lidas no casamento,
  // a pasta casada leva as fontes da conta. Antes eram 52 KB por pasta, 13 MB
  // alocados e copiados a cada pull com 256 pastas.
  ColFolder *antigas = malloc(sizeof(ColFolder) * (size_t)(antes > 0 ? antes : 1));
  if (!antigas) {
    // semConta: a tela so tinha as extras. Volta a isso.
    if (recarregou) { count = 0; aplicarExtras(); semConta = 1; }
    free(solto); return 0;
  }
  for (int i = 0; i < antes; i++) antigas[i] = PASTA(i);
  count = 0;
  comecarMontagem();
  fPulProvedor = fPulSemFonte = fPulSemTitulo = fPulCheio = fGifCortado = 0;
  fPrimeiraPulada[0] = 0;
  { const char *c = arr, *cFim;
    for (; c && *c == '{'; c = js_prox(cFim)) {
      int c0 = count, f0 = nNovas;
      cFim = js_fim(c);
      if (lerColecaoWeb(c, cFim)) continue;
      // NAO COUBE: sai a colecao inteira, e o log diz qual. As seguintes ainda
      // tentam — uma colecao menor pode caber no que sobrou.
      { char titulo[128] = "";
        int nPastas = 0;
        const char *p;
        count = c0; nNovas = f0;
        js_texto_raiz_em(c, cFim, "title", titulo, sizeof titulo);
        for (p = js_array(c, cFim, "folders"); p; p = js_prox(js_fim(p))) nPastas++;
        fPulCheio++;
        printf("[colecoes] colecao \"%s\" fora: %d pasta(s) nao cabem (teto de %d pastas e "
               "%d fontes; %d pastas e %d fontes ja dentro)\n",
               titulo, nPastas, COL_MAX, COL_FONTES_MAX, count, nNovas); }
    } }
  fecharMontagem();
  nConta = count;
  // UMA LINHA QUE RESPONDE "cade a colecao que eu instalei". Cada contagem e um
  // conserto diferente: provedor sem equivalente e falta de recurso, pasta sem
  // fonte e dado incompleto do lado da conta, e teto cheio e limite nosso.
  if (fPulProvedor || fPulSemFonte || fPulSemTitulo || fPulCheio)
    printf("[colecoes] descartadas: %d fonte(s) de provedor nao-addon, "
           "%d pasta(s) sem fonte utilizavel, %d sem titulo, %d colecao(oes) inteira(s) alem do teto "
           "(%d pastas / %d fontes)%s%s\n",
           fPulProvedor, fPulSemFonte, fPulSemTitulo, fPulCheio, COL_MAX, COL_FONTES_MAX,
           fPrimeiraPulada[0] ? " | primeira: " : "", fPrimeiraPulada);
  if (nConta && antigas) {
    int casadas = 0;
    for (int i = 0; i < count; i++) for (int j = 0; j < antes; j++) {
      if (!antigas[j].local || strcmp(antigas[j].id, PASTA(i).id)) continue;
      ColFolder v = antigas[j];
      snprintf(v.group, sizeof v.group, "%s", PASTA(i).group);
      snprintf(v.groupId, sizeof v.groupId, "%s", PASTA(i).groupId);
      snprintf(v.title, sizeof v.title, "%s", PASTA(i).title);
#ifdef NV_TPK_NUVIO_HOME
      memcpy(v.groupBackdrop, PASTA(i).groupBackdrop, sizeof v.groupBackdrop);
#endif
      // A FORMA E DA CONTA: e escolha feita no editor do web, e o pacote nem
      // tem o campo.
      v.forma = PASTA(i).forma;
      v.viewMode = PASTA(i).viewMode;
      // Preserve artwork, never stale account membership or source ordering.
      v.nSources = PASTA(i).nSources;
      v.sources = PASTA(i).sources;
      // O GIF DA CONTA SO ENTRA ONDE NAO HA SEQUENCIA LOCAL, e isso nao abre
      // excecao na regra acima: a versao local nao tem GIF nenhum para perder.
      // col_carregar nunca preenche focusGif — no pacote o GIF ja virou
      // 001.jpg..090.jpg na importacao e o que resta dele e frames+frameDir.
      //
      // Entao ha dois casos, e so um deles muda de mao:
      //   frames > 0  — a pasta ja anima pela sequencia curada. Fica como esta.
      //   frames == 0 — nao ha animacao nenhuma para preservar (117 das 169
      //                 pastas do collections.json do pacote estao assim, por
      //                 falta de focusGifUrl no perfil na hora da importacao).
      //                 Descartar a URL da conta aqui seria jogar fora a unica
      //                 animacao que existe, sem nada no lugar.
      if (!v.frames) snprintf(v.focusGif, sizeof v.focusGif, "%s", PASTA(i).focusGif);
      // FUNDO ESCOLHIDO NO XPERIENCE (19/09/2026). O CDN passou a ter 17
      // estilos de fundo por marca, em covers/<estilo>/<pasta>.backdrop.webp
      // (3840x2160), e quem escolhe e o dono, no Xperience, por pasta ou por
      // colecao inteira. A escolha chega aqui como heroBackdropUrl. Ate entao
      // a versao do pacote ganhava sempre — e o hero.jpg importado E o fundo
      // "default", o degrade chapado. Estilo escolhido e intencao expressa:
      // vence o pacote, inclusive o par cinematic, e desliga o modo editorial
      // para o heroi desenhar full-bleed com a logo da marca por cima, que e
      // como esses fundos foram feitos para aparecer. "default" nao e escolha:
      // fica o pacote, que nao precisa baixar nada.
      if (xperienceEstilo(PASTA(i).hero)) {
        snprintf(v.hero, sizeof v.hero, "%s", PASTA(i).hero);
        v.editorial = 0;
        v.detailHero[0] = 0;
        fundosXp++;
      }
      // ARTE DA CONTA LIGADA: campo a campo, so o que a conta mandou. A capa
      // da conta leva junto o GIF dela (a sequencia do pacote e da capa do
      // pacote); o fundo da conta desliga o modo editorial, como o Xperience.
      if (arteConta) {
        int trocou = 0;
        if (PASTA(i).cover[0]) {
          snprintf(v.cover, sizeof v.cover, "%s", PASTA(i).cover);
          snprintf(v.focusGif, sizeof v.focusGif, "%s", PASTA(i).focusGif);
          v.frames = 0;
          trocou = 1;
        }
        if (PASTA(i).hero[0]) {
          snprintf(v.hero, sizeof v.hero, "%s", PASTA(i).hero);
          v.editorial = 0;
          v.detailHero[0] = 0;
          trocou = 1;
        }
        if (PASTA(i).logo[0]) {
          snprintf(v.logo, sizeof v.logo, "%s", PASTA(i).logo);
          trocou = 1;
        }
        arteDaConta += trocou;
      }
      PASTA(i) = v; casadas++; break;
    }
    printf("[colecoes] %d pastas da conta casaram com a arte do pacote, %d com fundo escolhido no Xperience, %d com a arte da conta\n",
           casadas, fundosXp, arteDaConta);
  }
  if (nConta) {
    // SO AQUI, e nao na entrada da funcao. Bumpar de saida faria a assinatura
    // da home mudar a CADA ciclo de sync, inclusive quando a conta veio vazia e
    // as pastas locais foram mantidas — uma remontagem por ciclo, de graca, que
    // reinicia animacoes e refaz o foco.
    // QUANTAS TEM GIF (#141): "Netflix anima e Apple TV nao" comeca aqui — se
    // a conta so mandou focusGifUrl para uma pasta, o resto nao e defeito de
    // animacao. Capa .gif na URL e so indicio (a decisao e pelos bytes, ver
    // gifcolecao.h); conta aqui para o log ja responder o caso comum.
    { int comGif = 0, capaGif = 0;
      for (int i = 0; i < count; i++) {
        if (PASTA(i).focusGif[0]) comGif++;
        else if (strstr(PASTA(i).cover, ".gif") || strstr(PASTA(i).cover, "giphy.com/") ||
                 strstr(PASTA(i).cover, "tenor.com/")) capaGif++;
      }
      printf("[colecoes] %d pastas vindas da conta: %d com focusGifUrl, %d sem ele com capa que parece GIF\n",
             nConta, comGif, capaGif);
      if (fGifCortado)
        printf("[colecoes] %d URL(s) de capa/GIF passavam de 511 bytes e foram descartadas\n", fGifCortado); }
  }
  aplicarExtras();
  aplicarNomes();
  aplicarLocal();
  for (int i = 0; i < count; i++) resolverBases(&PASTA(i));
  int mudou = count != antesTela || assinatura() != assinaturaAntes;
  if (mudou) revisao++;
  free(antigas);
  semConta = nConta == 0;
  contaAplicada = 1;
  { char *copia = strdup(original);
    if (copia) { free(ultimoJson); ultimoJson = copia; } }
  ultimoComConta = nConta > 0;
  printf("[collections] account snapshot: %d folders, revision=%u, changed=%d\n",
         nConta, revisao, mudou);
  // MEMORIA DO CONJUNTO (#255): blocos de pastas alocados + bloco de fontes.
  { int nb = 0;
    for (int b = 0; b < COL_MAX / COL_BLOCO; b++) nb += blocos[b] != NULL;
    printf("[colecoes] memoria: %d pasta(s) em %d bloco(s) = %lu KB, %d fonte(s) = %lu KB\n",
           count, nb, (unsigned long)(sizeof(ColFolder) * COL_BLOCO * (size_t)nb / 1024),
           nFontes, (unsigned long)(sizeof(ColSource) * (size_t)(nFontes + COL_SOURCE_MAX) / 1024)); }
  free(solto);
  return nConta;
}
int col_definir_json(const char *json) {
  pthread_mutex_lock(&colTrava);
  int n = definirJson(json);
  pthread_mutex_unlock(&colTrava);
  return n;
}

int col_podar_fontes_addon(int (*ausente)(const char *id, const char *base)) {
  int removidas = 0, w = 0;
  if (!ausente) return 0;
  pthread_mutex_lock(&colTrava);
  for (int i = 0; i < count; i++) {
    ColFolder *f = &PASTA(i);
    if (f->extra) { if (w != i) PASTA(w) = *f; w++; continue; }
    int n = 0, antes = f->nSources;
    for (int j = 0; j < antes; j++) {
      ColSource *s = &f->sources[j];
      if (!s->prov[0] && ausente(s->addonId, s->base)) { removidas++; continue; }
      if (n != j) f->sources[n] = *s;
      n++;
    }
    if (n < antes) memset(f->sources + n, 0, sizeof *f->sources * (size_t)(antes - n));
    f->nSources = n;
    if (antes > 0 && !n) continue;
    if (w != i) PASTA(w) = *f;
    w++;
  }
  if (removidas) { count = w; fecharSobras(); revisao++; }
  pthread_mutex_unlock(&colTrava);
  return removidas;
}

void col_arte_conta(int sim) {
  char *j;
  sim = sim ? 1 : 0;
  if (sim == arteConta) return;
  arteConta = sim;
  // Sem resposta da conta (ou sem pacote) nao ha casamento a refazer: o proximo
  // col_definir_json ja le o valor novo.
  if (!ultimoJson || !ultimoComConta || !dirPacote[0]) return;
  j = strdup(ultimoJson);
  if (!j) return;
  pthread_mutex_lock(&colTrava);
  carregarPacote(dirPacote);
  definirJson(j);
  pthread_mutex_unlock(&colTrava);
  free(j);
}

// ------------------------------------------------- escrita local (25, resto)
// Overlay por perfil reaplicado depois de TODA reconstrucao, no desenho dos
// nomes/formas locais: arquivo proprio (colecoes-local-p<N>.txt) com registro
// de colecao criada aqui, lapides de colecao/pasta, pin local, ordem das
// pastas de cada grupo e as pastas locais com suas fontes. Nada vai para a
// conta (sync_push_collections nao foi portado) nem para outro perfil.
#define COL_LOCAL_MAX 64
#define COL_LOCAL_PASTAS_MAX 128
#define COL_LOCAL_PIN_MAX 64
#define COL_LOCAL_EXCLUIDAS_MAX 64
#define COL_LOCAL_ORDEM_MAX 512
typedef struct { char grupoId[COL_NOME_MAX]; char titulo[COL_NOME_MAX]; } ColLocalColecao;
typedef struct { char grupoId[COL_NOME_MAX]; char pastaId[96]; } ColLocalRef;
typedef struct { char grupoId[COL_NOME_MAX]; int pin; } ColLocalPin;
typedef struct { char chave[COL_NOME_MAX]; int pos; } ColLocalOrdemCol;
typedef struct { char grupoId[COL_NOME_MAX]; char pastaId[96]; int pos; } ColLocalOrdemItem;
// pasta.sources fica NULL no registro: as fontes moram em fonteStore, em
// [fonteOff, fonteOff+nFontes). A injecao em folders[] copia tudo de novo.
typedef struct { ColFolder pasta; int fonteOff, nFontes; } ColLocalPasta;
static ColLocalColecao colsLocais[COL_LOCAL_MAX];
static int nColsLocais;
static char colsExcluidas[COL_LOCAL_EXCLUIDAS_MAX][COL_NOME_MAX];
static int nColsExcluidas;
static ColLocalRef pastasExcluidas[COL_LOCAL_PASTAS_MAX];
static int nPastasExcluidas;
static ColLocalPin pinsLocais[COL_LOCAL_PIN_MAX];
static int nPinsLocais;
static ColLocalOrdemItem ordensLocais[COL_LOCAL_ORDEM_MAX];
static int nOrdensLocais;
#define COL_LOCAL_ORDEMC_MAX 128
static ColLocalOrdemCol ordensCol[COL_LOCAL_ORDEMC_MAX];
static int nOrdensCol;
#define COL_LOCAL_DISP_MAX 64
typedef struct { char grupoId[COL_NOME_MAX]; char backdrop[512]; int glow, view, showAll; } ColLocalDisp;
static ColLocalDisp dispsLocais[COL_LOCAL_DISP_MAX];
static int nDispsLocais;
static ColLocalPasta pastasLocais[COL_LOCAL_PASTAS_MAX];
static int nPastasLocais;
static ColSource *fonteStoreLocais, *blocoInjetadoLocal;
static int nFontesStoreLocais, capFontesStoreLocais;
static ColLocalRef pastasInjetadas[COL_LOCAL_PASTAS_MAX];
static int nPastasInjetadas;
static int locaisLidas, locaisPerfil;

static int acharColecaoLocal(const char *gid) {
  for (int i = 0; i < nColsLocais; i++) if (!strcmp(colsLocais[i].grupoId, gid)) return i;
  return -1;
}
static int acharExcluida(const char *gid) {
  for (int i = 0; i < nColsExcluidas; i++) if (!strcmp(colsExcluidas[i], gid)) return i;
  return -1;
}
static int acharPastaExcluida(const char *gid, const char *fid) {
  for (int i = 0; i < nPastasExcluidas; i++)
    if (!strcmp(pastasExcluidas[i].grupoId, gid) && !strcmp(pastasExcluidas[i].pastaId, fid)) return i;
  return -1;
}
static int acharPastaLocal(const char *gid, const char *fid) {
  for (int i = 0; i < nPastasLocais; i++)
    if (!strcmp(pastasLocais[i].pasta.groupId, gid) && !strcmp(pastasLocais[i].pasta.id, fid)) return i;
  return -1;
}
static int acharPinLocal(const char *gid) {
  for (int i = 0; i < nPinsLocais; i++) if (!strcmp(pinsLocais[i].grupoId, gid)) return i;
  return -1;
}
static int acharDispLocal(const char *gid) {
  for (int i = 0; i < nDispsLocais; i++) if (!strcmp(dispsLocais[i].grupoId, gid)) return i;
  return -1;
}
#ifdef NV_TPK_NUVIO_HOME
static void aplicarFundoLocal(ColFolder *pasta, const ColLocalDisp *disp) {
  pasta->hasLocalGroupBackdrop = disp != NULL;
  memset(pasta->localGroupBackdrop, 0, sizeof pasta->localGroupBackdrop);
  if (disp) snprintf(pasta->localGroupBackdrop, sizeof pasta->localGroupBackdrop, "%s", disp->backdrop);
}
static void aplicarFundoDaPasta(ColFolder *pasta) {
  int j = acharDispLocal(pasta->groupId);
  aplicarFundoLocal(pasta, j < 0 ? NULL : &dispsLocais[j]);
}
#endif
static int acharOrdemCol(const char *chave) {
  for (int i = 0; i < nOrdensCol; i++) if (!strcmp(ordensCol[i].chave, chave)) return i;
  return -1;
}
static int posOrdemLocal(const char *gid, const char *fid) {
  for (int i = 0; i < nOrdensLocais; i++)
    if (!strcmp(ordensLocais[i].grupoId, gid) && !strcmp(ordensLocais[i].pastaId, fid))
      return ordensLocais[i].pos;
  return 1 << 28;   // sem ordem gravada: fica na ordem em que ja estava (estavel)
}
static int foiInjetadaLocal(const ColFolder *f) {
  int i;
  if (!f || !f->extra) return 0;
  for (i = 0; i < nPastasInjetadas; i++)
    if (!strcmp(pastasInjetadas[i].grupoId, f->groupId) && !strcmp(pastasInjetadas[i].pastaId, f->id)) return 1;
  return 0;
}
static void arquivoLocal(char *dst, size_t n) {
  snprintf(dst, n, "colecoes-local-p%d.txt", perfilNomes());
}
// Campo gravavel: TAB/NL sao separadores do arquivo, viram espaco (nomeLimpo).
static void limparCampo(char *dst, size_t n, const char *s) { nomeLimpo(dst, n, s); }
static void limparNoLugar(char *s, size_t n) {
  char tmp[640];
  nomeLimpo(tmp, sizeof tmp, s);
  snprintf(s, n, "%s", tmp);
}
static int dividirLinha(char *linha, char **campos, int max) {
  int n = 0;
  char *p = linha;
  if (max <= 0) return 0;
  campos[n++] = p;
  for (; *p; p++) if (*p == '\t') { *p = 0; if (n < max) campos[n++] = p + 1; }
  return n;
}
static void lerLocal(void) {
  int p = perfilNomes();
  char arq[96];
  if (locaisLidas && locaisPerfil == p) return;
  nColsLocais = nColsExcluidas = nPastasExcluidas = nPinsLocais = nOrdensLocais = nOrdensCol = nDispsLocais = 0;
  nPastasLocais = nPastasInjetadas = 0;
  free(fonteStoreLocais); fonteStoreLocais = NULL;
  nFontesStoreLocais = capFontesStoreLocais = 0;
  locaisPerfil = p;
  locaisLidas = 1;
  if (!dados_ler) return;
  arquivoLocal(arq, sizeof arq);
  { char *b = dados_ler(arq), *linha;
    if (!b) return;
    for (linha = b; *linha; ) {
      char *fim = strchr(linha, '\n'), *campos[20];
      int nf;
      if (fim) *fim++ = 0; else fim = linha + strlen(linha);
      nf = dividirLinha(linha, campos, 20);
      if (nf >= 3 && !strcmp(campos[0], "col") && chaveValida(campos[1]) &&
          nColsLocais < COL_LOCAL_MAX && acharColecaoLocal(campos[1]) < 0) {
        int j = nColsLocais++;
        memset(&colsLocais[j], 0, sizeof colsLocais[j]);
        snprintf(colsLocais[j].grupoId, sizeof colsLocais[j].grupoId, "%s", campos[1]);
        limparCampo(colsLocais[j].titulo, sizeof colsLocais[j].titulo, campos[2]);
      } else if (nf >= 2 && !strcmp(campos[0], "del") && chaveValida(campos[1]) &&
                 nColsExcluidas < COL_LOCAL_EXCLUIDAS_MAX && acharExcluida(campos[1]) < 0) {
        snprintf(colsExcluidas[nColsExcluidas++], COL_NOME_MAX, "%s", campos[1]);
      } else if (nf >= 3 && !strcmp(campos[0], "delf") && chaveValida(campos[1]) && campos[2][0] &&
                 nPastasExcluidas < COL_LOCAL_PASTAS_MAX && acharPastaExcluida(campos[1], campos[2]) < 0) {
        int j = nPastasExcluidas++;
        snprintf(pastasExcluidas[j].grupoId, sizeof pastasExcluidas[j].grupoId, "%s", campos[1]);
        snprintf(pastasExcluidas[j].pastaId, sizeof pastasExcluidas[j].pastaId, "%s", campos[2]);
      } else if (nf >= 3 && !strcmp(campos[0], "pin") && chaveValida(campos[1])) {
        int j = acharPinLocal(campos[1]);
        if (j < 0 && nPinsLocais < COL_LOCAL_PIN_MAX) {
          j = nPinsLocais++;
          memset(&pinsLocais[j], 0, sizeof pinsLocais[j]);
          snprintf(pinsLocais[j].grupoId, sizeof pinsLocais[j].grupoId, "%s", campos[1]);
        }
        if (j >= 0) pinsLocais[j].pin = atoi(campos[2]) ? 1 : 0;
      } else if (nf >= 3 && !strcmp(campos[0], "ordc") && chaveValida(campos[2]) &&
                 nOrdensCol < COL_LOCAL_ORDEMC_MAX && acharOrdemCol(campos[2]) < 0) {
        int j = nOrdensCol++;
        snprintf(ordensCol[j].chave, sizeof ordensCol[j].chave, "%s", campos[2]);
        ordensCol[j].pos = atoi(campos[1]);
      } else if (nf >= 4 && !strcmp(campos[0], "ord") && chaveValida(campos[1]) && campos[3][0] &&
                 nOrdensLocais < COL_LOCAL_ORDEM_MAX) {
        int j = nOrdensLocais++;
        snprintf(ordensLocais[j].grupoId, sizeof ordensLocais[j].grupoId, "%s", campos[1]);
        ordensLocais[j].pos = atoi(campos[2]);
        snprintf(ordensLocais[j].pastaId, sizeof ordensLocais[j].pastaId, "%s", campos[3]);
      } else if (nf >= 6 && !strcmp(campos[0], "disp") && chaveValida(campos[1])) {
        int j = acharDispLocal(campos[1]);
        if (j < 0 && nDispsLocais < COL_LOCAL_DISP_MAX) {
          j = nDispsLocais++;
          memset(&dispsLocais[j], 0, sizeof dispsLocais[j]);
          snprintf(dispsLocais[j].grupoId, sizeof dispsLocais[j].grupoId, "%s", campos[1]);
        }
        if (j >= 0) {
          limparCampo(dispsLocais[j].backdrop, sizeof dispsLocais[j].backdrop, campos[2]);
          dispsLocais[j].glow = atoi(campos[3]) ? 1 : 0;
          dispsLocais[j].view = atoi(campos[4]);
          if (dispsLocais[j].view < 0 || dispsLocais[j].view > 2) dispsLocais[j].view = 0;
          dispsLocais[j].showAll = atoi(campos[5]) ? 1 : 0;
        }
      } else if (nf >= 13 && !strcmp(campos[0], "pasta") && chaveValida(campos[1]) && campos[2][0] &&
                 campos[3][0] && nPastasLocais < COL_LOCAL_PASTAS_MAX &&
                 acharPastaLocal(campos[1], campos[2]) < 0) {
        ColLocalPasta *e = &pastasLocais[nPastasLocais++];
        int j = acharColecaoLocal(campos[1]);
        memset(e, 0, sizeof *e);
        memset(&e->pasta, 0, sizeof e->pasta);
        snprintf(e->pasta.groupId, sizeof e->pasta.groupId, "%s", campos[1]);
        snprintf(e->pasta.group, sizeof e->pasta.group, "%s",
                 j >= 0 && colsLocais[j].titulo[0] ? colsLocais[j].titulo : campos[1]);
        snprintf(e->pasta.id, sizeof e->pasta.id, "%s", campos[2]);
        limparCampo(e->pasta.title, sizeof e->pasta.title, campos[3]);
        limparCampo(e->pasta.cover, sizeof e->pasta.cover, campos[4]);
        limparCampo(e->pasta.hero, sizeof e->pasta.hero, campos[5]);
        limparCampo(e->pasta.logo, sizeof e->pasta.logo, campos[6]);
        limparCampo(e->pasta.groupBackdrop, sizeof e->pasta.groupBackdrop, campos[7]);
        limparCampo(e->pasta.focusGif, sizeof e->pasta.focusGif, campos[8]);
        e->pasta.hideTitle = atoi(campos[9]) ? 1 : 0;
        e->pasta.forma = atoi(campos[10]);
        if (e->pasta.forma < 0 || e->pasta.forma >= COL_FORMA_N) e->pasta.forma = COL_FORMA_QUADRADO;
        e->pasta.frames = atoi(campos[11]);
        if (e->pasta.frames < 0 || e->pasta.frames > 90) e->pasta.frames = 0;
        e->pasta.editorial = atoi(campos[12]);
        e->pasta.focusGifOn = 1;   // arquivo antigo nao tinha o campo: padrao oficial ( !== false)
        if (nf >= 16) {
          limparCampo(e->pasta.coverEmoji, sizeof e->pasta.coverEmoji, campos[13]);
          limparCampo(e->pasta.heroVideo, sizeof e->pasta.heroVideo, campos[14]);
          e->pasta.focusGifOn = atoi(campos[15]) ? 1 : 0;
        }
        e->fonteOff = nFontesStoreLocais;
      } else if (nf >= 17 && !strcmp(campos[0], "fonte")) {
        int j = acharPastaLocal(campos[1], campos[2]);
        if (j >= 0 && pastasLocais[j].nFontes < COL_SOURCE_MAX &&
            nFontesStoreLocais + 1 <= COL_FONTES_MAX) {
          ColSource *a;
          if (nFontesStoreLocais >= capFontesStoreLocais) {
            int cap = capFontesStoreLocais ? capFontesStoreLocais * 2 : 64;
            ColSource *nb = realloc(fonteStoreLocais, sizeof(ColSource) * (size_t)cap);
            if (!nb) { linha = fim; continue; }
            fonteStoreLocais = nb; capFontesStoreLocais = cap;
          }
          a = &fonteStoreLocais[nFontesStoreLocais++];
          memset(a, 0, sizeof *a);
          limparCampo(a->title, sizeof a->title, campos[3]);
          limparCampo(a->base, sizeof a->base, campos[4]);
          limparCampo(a->type, sizeof a->type, campos[5]);
          limparCampo(a->catId, sizeof a->catId, campos[6]);
          limparCampo(a->genre, sizeof a->genre, campos[7]);
          limparCampo(a->addonId, sizeof a->addonId, campos[8]);
          limparCampo(a->prov, sizeof a->prov, campos[9]);
          limparCampo(a->tmdbTipo, sizeof a->tmdbTipo, campos[10]);
          a->tmdbId = atol(campos[11]);
          limparCampo(a->midia, sizeof a->midia, campos[12]);
          limparCampo(a->ordenar, sizeof a->ordenar, campos[13]);
          limparCampo(a->ordem, sizeof a->ordem, campos[14]);
          a->traktLista = atol(campos[15]);
          limparCampo(a->filtros, sizeof a->filtros, campos[16]);
          pastasLocais[j].nFontes++;
        }
      }
      linha = fim;
    }
    free(b); }
}
typedef struct { char *p; size_t n, cap; } ColTxtLocal;
static int txtLocalAdd(ColTxtLocal *t, const char *s) {
  size_t k = strlen(s);
  if (t->n + k + 1 > t->cap) {
    size_t cap = t->cap ? t->cap : 4096;
    char *np;
    while (cap < t->n + k + 1) cap *= 2;
    np = realloc(t->p, cap);
    if (!np) return 0;
    t->p = np; t->cap = cap;
  }
  memcpy(t->p + t->n, s, k + 1);
  t->n += k;
  return 1;
}
static int gravarLocal(void) {
  revLocal++;   // escrita local por perfil: o push para a conta deve a ela
  ColTxtLocal t = {0};
  char arq[96], linha[4096];
  int i, s, ok = 1;
  if (!dados_gravar) return 0;
  arquivoLocal(arq, sizeof arq);
  ok &= txtLocalAdd(&t, "# Escrita local de colecoes neste perfil (nao sincroniza com a conta).\n");
  for (i = 0; i < nColsLocais; i++) {
    snprintf(linha, sizeof linha, "col\t%.63s\t%.63s\n", colsLocais[i].grupoId, colsLocais[i].titulo);
    ok &= txtLocalAdd(&t, linha);
  }
  for (i = 0; i < nColsExcluidas; i++) {
    snprintf(linha, sizeof linha, "del\t%.63s\n", colsExcluidas[i]);
    ok &= txtLocalAdd(&t, linha);
  }
  for (i = 0; i < nPastasExcluidas; i++) {
    snprintf(linha, sizeof linha, "delf\t%.63s\t%.95s\n",
             pastasExcluidas[i].grupoId, pastasExcluidas[i].pastaId);
    ok &= txtLocalAdd(&t, linha);
  }
  for (i = 0; i < nPinsLocais; i++) {
    snprintf(linha, sizeof linha, "pin\t%.63s\t%d\n", pinsLocais[i].grupoId, pinsLocais[i].pin);
    ok &= txtLocalAdd(&t, linha);
  }
  for (i = 0; i < nOrdensLocais; i++) {
    snprintf(linha, sizeof linha, "ord\t%.63s\t%d\t%.95s\n",
             ordensLocais[i].grupoId, ordensLocais[i].pos, ordensLocais[i].pastaId);
    ok &= txtLocalAdd(&t, linha);
  }
  for (i = 0; i < nOrdensCol; i++) {
    snprintf(linha, sizeof linha, "ordc\t%d\t%.63s\n",
             ordensCol[i].pos, ordensCol[i].chave);
    ok &= txtLocalAdd(&t, linha);
  }
  for (i = 0; i < nDispsLocais; i++) {
    snprintf(linha, sizeof linha, "disp\t%.63s\t%.511s\t%d\t%d\t%d\n",
             dispsLocais[i].grupoId, dispsLocais[i].backdrop, dispsLocais[i].glow,
             dispsLocais[i].view, dispsLocais[i].showAll);
    ok &= txtLocalAdd(&t, linha);
  }
  for (i = 0; i < nPastasLocais; i++) {
    ColLocalPasta *e = &pastasLocais[i];
    snprintf(linha, sizeof linha,
             "pasta\t%.63s\t%.95s\t%.127s\t%.511s\t%.511s\t%.511s\t%.511s\t%.511s\t%d\t%d\t%d\t%d\t%.31s\t%.511s\t%d\n",
             e->pasta.groupId, e->pasta.id, e->pasta.title, e->pasta.cover, e->pasta.hero,
             e->pasta.logo, e->pasta.groupBackdrop, e->pasta.focusGif, e->pasta.hideTitle,
             e->pasta.forma, e->pasta.frames, e->pasta.editorial,
             e->pasta.coverEmoji, e->pasta.heroVideo, e->pasta.focusGifOn);
    ok &= txtLocalAdd(&t, linha);
    for (s = 0; s < e->nFontes; s++) {
      const ColSource *a = &fonteStoreLocais[e->fonteOff + s];
      snprintf(linha, sizeof linha,
               "fonte\t%.63s\t%.95s\t%.127s\t%.599s\t%.7s\t%.95s\t%.95s\t%.95s\t%.7s\t%.15s\t%ld\t%.7s\t%.47s\t%.7s\t%ld\t%.383s\n",
               e->pasta.groupId, e->pasta.id, a->title, a->base, a->type, a->catId, a->genre,
               a->addonId, a->prov, a->tmdbTipo, a->tmdbId, a->midia, a->ordenar, a->ordem,
               a->traktLista, a->filtros);
      ok &= txtLocalAdd(&t, linha);
    }
  }
  if (!ok || !t.p) { free(t.p); return 0; }
  ok = dados_gravar(arq, t.p);
  free(t.p);
  return ok;
}
static void aplicarOrdemLocal(void) {
  for (int e = 0; e < nOrdensLocais; e++) {
    const char *gid = ordensLocais[e].grupoId;
    int visto = 0, m = 0, a;
    int *idx;
    ColFolder *tmp;
    for (int k = 0; k < e; k++) if (!strcmp(ordensLocais[k].grupoId, gid)) visto = 1;
    if (visto || !count) continue;
    idx = malloc(sizeof(int) * (size_t)count);
    if (!idx) return;
    for (int i = 0; i < count; i++)
      if (!strcmp(PASTA(i).groupId, gid)) idx[m++] = i;
    if (m < 2) { free(idx); continue; }
    for (a = 1; a < m; a++) {   // insercao estavel pela posicao gravada
      int v = idx[a], b = a, pv = posOrdemLocal(gid, PASTA(v).id);
      while (b > 0 && posOrdemLocal(gid, PASTA(idx[b - 1]).id) > pv) { idx[b] = idx[b - 1]; b--; }
      idx[b] = v;
    }
    tmp = malloc(sizeof(ColFolder) * (size_t)m);
    if (!tmp) { free(idx); continue; }
    for (a = 0; a < m; a++) tmp[a] = PASTA(idx[a]);
    for (a = 0; a < m; a++) PASTA(idx[a]) = tmp[a];
    free(tmp); free(idx);
  }
}
// Chamada com colTrava tomada, depois de aplicarExtras/aplicarNomes em toda
// reconstrucao. Tira as pastas injetadas da vez anterior e as excluidas
// (lapide de colecao ou de pasta), injeta as pastas locais vigentes e
// reaplica a ordem e o fundo gravados de cada grupo.
static void aplicarLocal(void) {
  int w = 0, total = 0, off = 0, i;
  ColSource *bloco;
  lerLocal();
  for (i = 0; i < count; i++) {
    ColFolder *f = &PASTA(i);
    if (foiInjetadaLocal(f) || (f->groupId[0] && acharExcluida(f->groupId) >= 0) ||
        acharPastaExcluida(f->groupId, f->id) >= 0 ||
        acharPastaLocal(f->groupId, f->id) >= 0) continue;   // copia local editada (#25) sombreia a da conta
#ifdef NV_TPK_NUVIO_HOME
    aplicarFundoDaPasta(f);
#endif
    if (w != i) PASTA(w) = *f;
    w++;
  }
  count = w;
  nPastasInjetadas = 0;
  for (i = 0; i < nPastasLocais; i++) {
    ColLocalPasta *e = &pastasLocais[i];
    if (!e->nFontes || acharExcluida(e->pasta.groupId) >= 0 ||
        acharPastaExcluida(e->pasta.groupId, e->pasta.id) >= 0) continue;
    total += e->nFontes;
  }
  bloco = calloc((size_t)(total + COL_SOURCE_MAX), sizeof(ColSource));
  if (!bloco) { fecharSobras(); return; }
  for (i = 0; i < nPastasLocais; i++) {
    ColLocalPasta *e = &pastasLocais[i];
    int j = acharColecaoLocal(e->pasta.groupId);
    if (!e->nFontes || acharExcluida(e->pasta.groupId) >= 0 ||
        acharPastaExcluida(e->pasta.groupId, e->pasta.id) >= 0) continue;
    if (!vagaPasta(count)) break;
    PASTA(count) = e->pasta;
#ifdef NV_TPK_NUVIO_HOME
    aplicarFundoDaPasta(&PASTA(count));
#endif
    PASTA(count).extra = 1;    // acrescentada pelo app, como as de listas.c
    PASTA(count).local = 0;
    if (j >= 0 && colsLocais[j].titulo[0])
      snprintf(PASTA(count).group, sizeof PASTA(count).group, "%s", colsLocais[j].titulo);
    PASTA(count).sources = bloco + off;
    memcpy(bloco + off, fonteStoreLocais + e->fonteOff,
           sizeof(ColSource) * (size_t)e->nFontes);
    PASTA(count).nSources = e->nFontes;
    off += e->nFontes;
    if (nPastasInjetadas < COL_LOCAL_PASTAS_MAX) {
      snprintf(pastasInjetadas[nPastasInjetadas].grupoId,
               sizeof pastasInjetadas[nPastasInjetadas].grupoId, "%.63s", e->pasta.groupId);
      snprintf(pastasInjetadas[nPastasInjetadas].pastaId,
               sizeof pastasInjetadas[nPastasInjetadas].pastaId, "%.95s", e->pasta.id);
      nPastasInjetadas++;
    }
    count++;
  }
  free(blocoInjetadoLocal);
  blocoInjetadoLocal = bloco;
  fecharSobras();
  aplicarOrdemLocal();
}
int col_local_tem(const char *groupId) {
  int tem;
  if (!chaveValida(groupId)) return 0;
  pthread_mutex_lock(&colTrava);
  lerLocal();
  tem = acharColecaoLocal(groupId) >= 0;
  pthread_mutex_unlock(&colTrava);
  return tem;
}
int col_local_apagado(const char *groupId) {
  int tem;
  if (!chaveValida(groupId)) return 0;
  pthread_mutex_lock(&colTrava);
  lerLocal();
  tem = acharExcluida(groupId) >= 0;
  pthread_mutex_unlock(&colTrava);
  return tem;
}
int col_local_pin(const char *groupId) {
  int j, pin = 0;
  if (!chaveValida(groupId)) return 0;
  pthread_mutex_lock(&colTrava);
  lerLocal();
  j = acharPinLocal(groupId);
  if (j >= 0) pin = pinsLocais[j].pin;
  pthread_mutex_unlock(&colTrava);
  return pin;
}
int col_local_ordem_pos(const char *chave) {
  int j, pos = 1 << 28;
  if (!chaveValida(chave)) return pos;
  pthread_mutex_lock(&colTrava);
  lerLocal();
  j = acharOrdemCol(chave);
  if (j >= 0) pos = ordensCol[j].pos;
  pthread_mutex_unlock(&colTrava);
  return pos;
}
void col_local_ordem_definir(const char **chaves, int n) {
  int i, mudou = 0;
  if (!chaves || n <= 0) return;
  pthread_mutex_lock(&colTrava);
  lerLocal();
  if (n > COL_LOCAL_ORDEMC_MAX) n = COL_LOCAL_ORDEMC_MAX;
  if (n != nOrdensCol) mudou = 1;
  nOrdensCol = 0;
  for (i = 0; i < n; i++) {
    if (!chaveValida(chaves[i]) || acharOrdemCol(chaves[i]) >= 0) continue;
    snprintf(ordensCol[nOrdensCol].chave, sizeof ordensCol[nOrdensCol].chave, "%s", chaves[i]);
    ordensCol[nOrdensCol].pos = i;
    nOrdensCol++;
  }
  if (nOrdensCol) mudou = 1;
  pthread_mutex_unlock(&colTrava);
  if (mudou) {
    pthread_mutex_lock(&colTrava);
    revisao++;
    gravarLocal();
    pthread_mutex_unlock(&colTrava);
  }
}
int col_local_disp(const char *groupId, char *backdrop, unsigned n, int *glow, int *view, int *showAll) {
  int j, tem = 0;
  if (!chaveValida(groupId)) return 0;
  pthread_mutex_lock(&colTrava);
  lerLocal();
  j = acharDispLocal(groupId);
  if (j >= 0) {
    tem = 1;
    if (backdrop && n) snprintf(backdrop, n, "%s", dispsLocais[j].backdrop);
    if (glow) *glow = dispsLocais[j].glow;
    if (view) *view = dispsLocais[j].view;
    if (showAll) *showAll = dispsLocais[j].showAll;
  }
  pthread_mutex_unlock(&colTrava);
  return tem;
}
int col_local_disp_definir(const char *groupId, const char *backdrop, int glow, int view, int showAll) {
  int j;
#ifdef NV_TPK_NUVIO_HOME
  int nAnterior;
  ColLocalDisp anterior;
#endif
  if (!chaveValida(groupId)) return 0;
  if (view < 0 || view > 2) view = 0;
  pthread_mutex_lock(&colTrava);
  lerLocal();
#ifdef NV_TPK_NUVIO_HOME
  nAnterior = nDispsLocais;
#endif
  j = acharDispLocal(groupId);
  if (j < 0) {
    if (nDispsLocais >= COL_LOCAL_DISP_MAX) { pthread_mutex_unlock(&colTrava); return 0; }
    j = nDispsLocais++;
    memset(&dispsLocais[j], 0, sizeof dispsLocais[j]);
    snprintf(dispsLocais[j].grupoId, sizeof dispsLocais[j].grupoId, "%s", groupId);
  }
#ifdef NV_TPK_NUVIO_HOME
  anterior = dispsLocais[j];
#endif
  limparCampo(dispsLocais[j].backdrop, sizeof dispsLocais[j].backdrop, backdrop ? backdrop : "");
  dispsLocais[j].glow = glow ? 1 : 0;
  dispsLocais[j].view = view;
  dispsLocais[j].showAll = showAll ? 1 : 0;
#ifdef NV_TPK_NUVIO_HOME
  if (dados_gravar && !gravarLocal()) {
    dispsLocais[j] = anterior;
    nDispsLocais = nAnterior;
    pthread_mutex_unlock(&colTrava);
    return 0;
  }
  for (int i = 0; i < count; i++)
    if (!strcmp(PASTA(i).groupId, groupId)) aplicarFundoLocal(&PASTA(i), &dispsLocais[j]);
#endif
  revisao++;
#ifndef NV_TPK_NUVIO_HOME
  gravarLocal();
#endif
  pthread_mutex_unlock(&colTrava);
  return 1;
}
// ------------------------------------------------------- export p/ a conta
// O push que faltava (checkpoint 25): sync_push_collections com o MESMO
// formato normalizado do exportCurrentProfileJson oficial (collectionsStore
// normalizeCollection/normalizeFolder/normalizeCollectionSource), montado do
// estado EFETIVO: o snapshot da conta/pacote ja com o overlay local reaplicado
// (lapides fora, sombras de pasta dentro), os overrides locais de
// nome/disp/pin/forma por cima, e os campos de disp da conta preservados pelo
// cache dispsConta. Pastas `extra` (acrescentadas pelo app: listas fixadas da
// Biblioteca) NAO saem: sao deste aparelho, nao colecoes do usuario.
static void colCampoStr(Jsw *w, const char *chave, const char *valor) {
  jsw_cs(w, chave, (valor && valor[0]) ? valor : NULL);
}
static void colExportarFonte(Jsw *w, const ColSource *s, int catalogoSo) {
  if (!strcasecmp(s->prov, "tmdb")) {
    char titulo[160];
    if (catalogoSo) return;
    if (!s->title[0]) {
      if (s->tmdbTipo[0]) snprintf(titulo, sizeof titulo, "%s", s->tmdbTipo);
      else snprintf(titulo, sizeof titulo, "Discover");
    } else snprintf(titulo, sizeof titulo, "%s", s->title);
    jsw_obj_ini(w);
    jsw_cs(w, "provider", "tmdb");
    jsw_cs(w, "tmdbSourceType", s->tmdbTipo[0] ? s->tmdbTipo : "DISCOVER");
    jsw_cs(w, "title", titulo);
    if (s->tmdbId) jsw_ci(w, "tmdbId", (long long)s->tmdbId);
    else jsw_cs(w, "tmdbId", NULL);
    jsw_cs(w, "mediaType", s->midia[0] ? s->midia : "MOVIE");
    jsw_cs(w, "sortBy", s->ordenar[0] ? s->ordenar : "popularity.desc");
    jsw_chave(w, "filters");
    if (s->filtros[0] == '{') jsw_bruto(w, s->filtros);
    else { jsw_obj_ini(w); jsw_obj_fim(w); }
    jsw_obj_fim(w);
    return;
  }
  if (!strcasecmp(s->prov, "trakt")) {
    char titulo[160];
    if (catalogoSo) return;
    if (!s->title[0]) snprintf(titulo, sizeof titulo, "List %ld", s->traktLista);
    else snprintf(titulo, sizeof titulo, "%s", s->title);
    jsw_obj_ini(w);
    jsw_cs(w, "provider", "trakt");
    jsw_cs(w, "title", titulo);
    jsw_ci(w, "traktListId", (long long)s->traktLista);
    jsw_cs(w, "mediaType", s->midia[0] ? s->midia : "MOVIE");
    jsw_cs(w, "sortBy", s->ordenar[0] ? s->ordenar : "rank");
    jsw_cs(w, "sortHow", s->ordem[0] ? s->ordem : "asc");
    jsw_obj_fim(w);
    return;
  }
  jsw_obj_ini(w);
  if (!catalogoSo) jsw_cs(w, "provider", "addon");
  jsw_cs(w, "addonId", s->addonId[0] ? s->addonId : s->base);
  colCampoStr(w, "addonBaseUrl", s->base);
  jsw_cs(w, "addonName", NULL);
  jsw_cs(w, "type", s->type);
  jsw_cs(w, "catalogId", s->catId);
  colCampoStr(w, "catalogName", s->title);
  colCampoStr(w, "title", s->title);
  colCampoStr(w, "genre", s->genre);
  jsw_obj_fim(w);
}
static void colExportarPasta(Jsw *w, const ColFolder *f, int formaGrupo) {
  static const char *const FORMAS[COL_FORMA_N] = { "LANDSCAPE", "SQUARE", "POSTER" };
  static const char *const VIEWS[3] = { "TABBED_GRID", "ROWS", "FOLLOW_LAYOUT" };
  (void)VIEWS;
  jsw_obj_ini(w);
  jsw_cs(w, "id", f->id);
  jsw_cs(w, "title", f->title);
  colCampoStr(w, "coverImageUrl", f->cover);
  colCampoStr(w, "focusGifUrl",
              f->focusGif[0] ? f->focusGif : acharGifConta(f->groupId, f->id));
  jsw_cb(w, "focusGifEnabled", f->focusGifOn);
  colCampoStr(w, "coverEmoji", f->coverEmoji);
  jsw_cs(w, "tileShape",
         FORMAS[formaGrupo >= 0 && formaGrupo < COL_FORMA_N ? formaGrupo
                : (f->forma >= 0 && f->forma < COL_FORMA_N ? f->forma
                                                           : COL_FORMA_QUADRADO)]);
  jsw_cb(w, "hideTitle", f->hideTitle);
  jsw_chave(w, "sources");
  jsw_arr_ini(w);
  if (f->sources)
    for (int i = 0; i < f->nSources; i++) colExportarFonte(w, &f->sources[i], 0);
  jsw_arr_fim(w);
  jsw_chave(w, "catalogSources");
  jsw_arr_ini(w);
  if (f->sources)
    for (int i = 0; i < f->nSources; i++)
      if (!strcasecmp(f->sources[i].prov, "tmdb") ||
          !strcasecmp(f->sources[i].prov, "trakt")) continue;
      else colExportarFonte(w, &f->sources[i], 1);
  jsw_arr_fim(w);
  colCampoStr(w, "heroBackdropUrl", f->hero);
  colCampoStr(w, "heroVideoUrl", f->heroVideo);
  colCampoStr(w, "titleLogoUrl", f->logo);
  jsw_obj_fim(w);
}

char *col_exportar_json(unsigned *revLocalOut) {
  static const char *const VIEWS[3] = { "TABBED_GRID", "ROWS", "FOLLOW_LAYOUT" };
  char grupos[160][64];
  int nGrupos = 0, i, j;
  Jsw w;
  char *saida = NULL;
  pthread_mutex_lock(&colTrava);
  lerLocal();
  lerNomes();
  lerFormas();
  for (i = 0; i < count; i++) {
    const ColFolder *f = &PASTA(i);
    if (f->extra || !f->groupId[0]) continue;
    for (j = 0; j < nGrupos; j++)
      if (!strcmp(grupos[j], f->groupId)) break;
    if (j == nGrupos && nGrupos < 160) {
      memset(grupos[nGrupos], 0, sizeof grupos[0]);
      snprintf(grupos[nGrupos], sizeof grupos[0], "%s", f->groupId);
      nGrupos++;
    }
  }
  // Colecao local sem pasta em cena nao existe no snapshot, mas existe no
  // store oficial (normalizeCollection aceita folders vazio): entra no fim.
  for (i = 0; i < nColsLocais; i++) {
    if (acharExcluida(colsLocais[i].grupoId) >= 0) continue;
    for (j = 0; j < nGrupos; j++)
      if (!strcmp(grupos[j], colsLocais[i].grupoId)) break;
    if (j == nGrupos && nGrupos < 160) {
      memset(grupos[nGrupos], 0, sizeof grupos[0]);
      snprintf(grupos[nGrupos], sizeof grupos[0], "%s", colsLocais[i].grupoId);
      nGrupos++;
    }
  }
  jsw_iniciar(&w);
  jsw_arr_ini(&w);
  for (j = 0; j < nGrupos; j++) {
    const char *gid = grupos[j];
    const ColContaDisp *dc = acharDispConta(gid);
    int jd = acharDispLocal(gid);
    int jp = acharPinLocal(gid);
    int jf = acharFormaLocal(gid);
    const ColFolder *primeira = NULL;
    const char *backdrop;
    int glow, view, showAll, pin;
    jsw_obj_ini(&w);
    jsw_cs(&w, "id", gid);
    for (i = 0; i < count; i++)
      if (!strcmp(PASTA(i).groupId, gid) && !PASTA(i).extra) { primeira = &PASTA(i); break; }
    if (primeira && primeira->group[0]) jsw_cs(&w, "title", primeira->group);
    else {
      int jc = acharColecaoLocal(gid);
      jsw_cs(&w, "title", jc >= 0 ? colsLocais[jc].titulo : gid);
    }
    backdrop = jd >= 0 && dispsLocais[jd].backdrop[0] ? dispsLocais[jd].backdrop
               : dc && dc->backdrop[0] ? dc->backdrop
               : primeira ? primeira->groupBackdrop : "";
    colCampoStr(&w, "backdropImageUrl", backdrop);
    pin = jp >= 0 ? pinsLocais[jp].pin : (dc ? dc->pin : 0);
    jsw_cb(&w, "pinToTop", pin);
    glow = jd >= 0 ? dispsLocais[jd].glow : (dc ? dc->glow : 1);
    jsw_cb(&w, "focusGlowEnabled", glow);
    view = jd >= 0 ? dispsLocais[jd].view : (dc ? dc->view : 0);
    if (view < 0 || view > 2) view = 0;
    jsw_cs(&w, "viewMode", VIEWS[view]);
    showAll = jd >= 0 ? dispsLocais[jd].showAll : (dc ? dc->showAll : 1);
    jsw_cb(&w, "showAllTab", showAll);
    jsw_chave(&w, "folders");
    jsw_arr_ini(&w);
    for (i = 0; i < count; i++) {
      const ColFolder *f = &PASTA(i);
      if (f->extra || strcmp(f->groupId, gid)) continue;
      colExportarPasta(&w, f, jf >= 0 ? formasLocais[jf].forma : -1);
    }
    jsw_arr_fim(&w);
    jsw_obj_fim(&w);
  }
  jsw_arr_fim(&w);
  { const char *txt = jsw_texto_final(&w);
    if (txt) saida = strdup(txt); }
  jsw_livre(&w);
  if (revLocalOut) *revLocalOut = revLocal;
  pthread_mutex_unlock(&colTrava);
  return saida;
}

int col_local_n(void) {
  int n;
  pthread_mutex_lock(&colTrava);
  lerLocal();
  n = nColsLocais;
  pthread_mutex_unlock(&colTrava);
  return n;
}
const char *col_local_id(int i) {
  pthread_mutex_lock(&colTrava);
  lerLocal();
  if (i < 0 || i >= nColsLocais) { pthread_mutex_unlock(&colTrava); return NULL; }
  pthread_mutex_unlock(&colTrava);
  return colsLocais[i].grupoId;
}
const char *col_local_titulo(int i) {
  pthread_mutex_lock(&colTrava);
  lerLocal();
  if (i < 0 || i >= nColsLocais) { pthread_mutex_unlock(&colTrava); return NULL; }
  pthread_mutex_unlock(&colTrava);
  return colsLocais[i].titulo;
}
int col_local_criar(const char *groupId, const char *titulo) {
  char nome[COL_NOME_MAX];
  int j;
  if (!chaveValida(groupId)) return 0;
  nomeLimpo(nome, sizeof nome, titulo);
  if (!nome[0]) return 0;
  pthread_mutex_lock(&colTrava);
  lerLocal();
  if (acharColecaoLocal(groupId) >= 0 || acharExcluida(groupId) >= 0 ||
      nColsLocais >= COL_LOCAL_MAX) { pthread_mutex_unlock(&colTrava); return 0; }
  j = nColsLocais++;
  memset(&colsLocais[j], 0, sizeof colsLocais[j]);
  snprintf(colsLocais[j].grupoId, sizeof colsLocais[j].grupoId, "%s", groupId);
  snprintf(colsLocais[j].titulo, sizeof colsLocais[j].titulo, "%s", nome);
  revisao++;   // a enumeracao local mudou: quem lista por col_local_n remonta
  gravarLocal();
  pthread_mutex_unlock(&colTrava);
  return 1;
}
int col_local_renomear(const char *groupId, const char *titulo) {
  char nome[COL_NOME_MAX];
  int j, mudou = 0, i;
  if (!chaveValida(groupId)) return 0;
  nomeLimpo(nome, sizeof nome, titulo);
  if (!nome[0]) return 0;
  pthread_mutex_lock(&colTrava);
  lerLocal();
  j = acharColecaoLocal(groupId);
  pthread_mutex_unlock(&colTrava);
  if (j < 0) return col_nome_editar(groupId, titulo);  // colecao da conta: nome local
  col_nome_restaurar(groupId);   // o registro local e quem manda daqui em diante
  pthread_mutex_lock(&colTrava);
  lerLocal();
  j = acharColecaoLocal(groupId);
  if (j < 0) { pthread_mutex_unlock(&colTrava); return 0; }
  if (strcmp(colsLocais[j].titulo, nome)) {
    snprintf(colsLocais[j].titulo, sizeof colsLocais[j].titulo, "%s", nome);
    mudou = 1;
  }
  for (i = 0; i < nPastasLocais; i++)
    if (!strcmp(pastasLocais[i].pasta.groupId, groupId))
      snprintf(pastasLocais[i].pasta.group, sizeof pastasLocais[i].pasta.group, "%s", nome);
  for (i = 0; i < count; i++)
    if (!strcmp(PASTA(i).groupId, groupId) &&
        strcmp(PASTA(i).group, nome)) {
      snprintf(PASTA(i).group, sizeof PASTA(i).group, "%s", nome);
      mudou = 1;
    }
  if (mudou) { revisao++; gravarLocal(); }
  pthread_mutex_unlock(&colTrava);
  return 1;
}
int col_local_pin_definir(const char *groupId, int pin) {
  int j;
  if (!chaveValida(groupId)) return 0;
  pin = pin ? 1 : 0;
  pthread_mutex_lock(&colTrava);
  lerLocal();
  j = acharPinLocal(groupId);
  if (j >= 0) {
    if (pinsLocais[j].pin == pin) { pthread_mutex_unlock(&colTrava); return 1; }
    pinsLocais[j].pin = pin;
  } else {
    if (nPinsLocais >= COL_LOCAL_PIN_MAX) { pthread_mutex_unlock(&colTrava); return 0; }
    j = nPinsLocais++;
    memset(&pinsLocais[j], 0, sizeof pinsLocais[j]);
    snprintf(pinsLocais[j].grupoId, sizeof pinsLocais[j].grupoId, "%s", groupId);
    pinsLocais[j].pin = pin;
  }
  revisao++;
  gravarLocal();
  pthread_mutex_unlock(&colTrava);
  return 1;
}
int col_local_apagar(const char *groupId) {
  int i, existe = 0;
  if (!chaveValida(groupId)) return 0;
  pthread_mutex_lock(&colTrava);
  lerLocal();
  if (acharExcluida(groupId) >= 0) { pthread_mutex_unlock(&colTrava); return 0; }
  if (nColsExcluidas >= COL_LOCAL_EXCLUIDAS_MAX) { pthread_mutex_unlock(&colTrava); return 0; }
  if (acharColecaoLocal(groupId) >= 0) existe = 1;  // colecao local vazia (#23)
  for (i = 0; i < nPastasLocais && !existe; i++)
    if (!strcmp(pastasLocais[i].pasta.groupId, groupId)) existe = 1;
  for (i = 0; i < count && !existe; i++)
    if (!strcmp(PASTA(i).groupId, groupId)) existe = 1;
  if (!existe) { pthread_mutex_unlock(&colTrava); return 0; }
  snprintf(colsExcluidas[nColsExcluidas++], COL_NOME_MAX, "%s", groupId);
  aplicarLocal();
  revisao++;
  gravarLocal();
  pthread_mutex_unlock(&colTrava);
  return 1;
}
int col_local_restaurar(const char *groupId) {
  int j;
  if (!chaveValida(groupId)) return 0;
  pthread_mutex_lock(&colTrava);
  lerLocal();
  j = acharExcluida(groupId);
  if (j < 0) { pthread_mutex_unlock(&colTrava); return 0; }
  memmove(&colsExcluidas[j], &colsExcluidas[j + 1],
          sizeof colsExcluidas[0] * (size_t)(nColsExcluidas - j - 1));
  nColsExcluidas--;
  gravarLocal();
  // As pastas da conta so voltam reconstruindo o snapshot guardado (o pacote
  // quando nao ha conta); as locais voltam pela injecao, nos dois casos.
  if (ultimoJson) {
    char *copia = strdup(ultimoJson);
    if (copia) { definirJson(copia); free(copia); } else aplicarLocal();
  } else if (dirPacote[0]) carregarPacote(dirPacote);
  else aplicarLocal();
  revisao++;
  pthread_mutex_unlock(&colTrava);
  return 1;
}
/* Acrescenta o registro local (cria a colecao local se preciso) SEM
   publicar: quem chama roda aplicarLocal/revisao/gravar. Trava tomada e
   lerLocal feito; tetos de pastas/fontes ja conferidos por quem chama. */
static int pastaLocalAcrescentar(const ColFolder *pasta, const char *tituloColecao, int ns) {
  ColLocalPasta *e;
  ColSource *nb;
  int j, i, cap;
  j = acharColecaoLocal(pasta->groupId);
  if (j < 0) {
    if (nColsLocais >= COL_LOCAL_MAX) return 0;
    j = nColsLocais++;
    memset(&colsLocais[j], 0, sizeof colsLocais[j]);
    snprintf(colsLocais[j].grupoId, sizeof colsLocais[j].grupoId, "%s", pasta->groupId);
    snprintf(colsLocais[j].titulo, sizeof colsLocais[j].titulo, "%s",
             tituloColecao[0] ? tituloColecao : pasta->groupId);
  }
  if (nFontesStoreLocais + ns > capFontesStoreLocais) {
    cap = capFontesStoreLocais ? capFontesStoreLocais * 2 : 64;
    while (cap < nFontesStoreLocais + ns) cap *= 2;
    nb = realloc(fonteStoreLocais, sizeof(ColSource) * (size_t)cap);
    if (!nb) return 0;
    fonteStoreLocais = nb; capFontesStoreLocais = cap;
  }
  e = &pastasLocais[nPastasLocais++];
  memset(e, 0, sizeof *e);
  e->pasta = *pasta;
#ifdef NV_TPK_NUVIO_HOME
  aplicarFundoLocal(&e->pasta, NULL);
#endif
  e->pasta.sources = NULL;
  e->pasta.extra = 0;
  e->pasta.local = 0;
  limparNoLugar(e->pasta.id, sizeof e->pasta.id);
  limparNoLugar(e->pasta.title, sizeof e->pasta.title);
  limparNoLugar(e->pasta.groupId, sizeof e->pasta.groupId);
  limparNoLugar(e->pasta.cover, sizeof e->pasta.cover);
  limparNoLugar(e->pasta.coverEmoji, sizeof e->pasta.coverEmoji);
  limparNoLugar(e->pasta.hero, sizeof e->pasta.hero);
  limparNoLugar(e->pasta.heroVideo, sizeof e->pasta.heroVideo);
  limparNoLugar(e->pasta.logo, sizeof e->pasta.logo);
  limparNoLugar(e->pasta.groupBackdrop, sizeof e->pasta.groupBackdrop);
  limparNoLugar(e->pasta.focusGif, sizeof e->pasta.focusGif);
  limparNoLugar(e->pasta.detailHero, sizeof e->pasta.detailHero);
  limparNoLugar(e->pasta.frameDir, sizeof e->pasta.frameDir);
  snprintf(e->pasta.group, sizeof e->pasta.group, "%s", colsLocais[j].titulo);
  e->fonteOff = nFontesStoreLocais;
  e->nFontes = ns;
  memcpy(fonteStoreLocais + nFontesStoreLocais, pasta->sources,
         sizeof(ColSource) * (size_t)ns);
  for (i = 0; i < ns; i++) {
    ColSource *a = &fonteStoreLocais[nFontesStoreLocais + i];
    limparNoLugar(a->title, sizeof a->title);
    limparNoLugar(a->base, sizeof a->base);
    limparNoLugar(a->type, sizeof a->type);
    limparNoLugar(a->catId, sizeof a->catId);
    limparNoLugar(a->genre, sizeof a->genre);
    limparNoLugar(a->addonId, sizeof a->addonId);
    limparNoLugar(a->prov, sizeof a->prov);
    limparNoLugar(a->tmdbTipo, sizeof a->tmdbTipo);
    limparNoLugar(a->midia, sizeof a->midia);
    limparNoLugar(a->ordenar, sizeof a->ordenar);
    limparNoLugar(a->ordem, sizeof a->ordem);
    limparNoLugar(a->filtros, sizeof a->filtros);
  }
  nFontesStoreLocais += ns;
  return 1;
}
/* Apaga o registro local j e compacta o bloco de fontes. Trava ja tomada. */
static int pastaLocalApagarIndice(int j) {
  int i, total = 0, off = 0;
  ColSource *novo;
  if (j < 0 || j >= nPastasLocais) return 0;
  for (i = 0; i < nPastasLocais; i++) if (i != j) total += pastasLocais[i].nFontes;
  novo = total ? calloc((size_t)(total + COL_SOURCE_MAX), sizeof(ColSource)) : NULL;
  if (total && !novo) return 0;
  memmove(&pastasLocais[j], &pastasLocais[j + 1],
          sizeof pastasLocais[0] * (size_t)(nPastasLocais - j - 1));
  nPastasLocais--;
  for (i = 0; i < nPastasLocais; i++) {
    ColLocalPasta *e = &pastasLocais[i];
    if (e->nFontes && novo)
      memcpy(novo + off, fonteStoreLocais + e->fonteOff,
             sizeof(ColSource) * (size_t)e->nFontes);
    e->fonteOff = off;
    off += e->nFontes;
  }
  free(fonteStoreLocais);
  fonteStoreLocais = novo;
  nFontesStoreLocais = capFontesStoreLocais = total;
  return 1;
}
int col_local_pasta_adicionar(const ColFolder *pasta) {
  char tituloColecao[COL_NOME_MAX];
  int ns, i;
  if (!pasta || !chaveValida(pasta->groupId) || !pasta->id[0] || !pasta->title[0]) return 0;
  ns = fontesValidas(pasta);
  if (ns < 1 || !pasta->sources) return 0;
  tituloColecao[0] = 0;
  limparCampo(tituloColecao, sizeof tituloColecao, pasta->group);
  pthread_mutex_lock(&colTrava);
  lerLocal();
  if (acharExcluida(pasta->groupId) >= 0 || acharPastaLocal(pasta->groupId, pasta->id) >= 0 ||
      nPastasLocais >= COL_LOCAL_PASTAS_MAX || nFontesStoreLocais + ns > COL_FONTES_MAX) {
    pthread_mutex_unlock(&colTrava); return 0;
  }
  for (i = 0; i < count; i++)
    if (!strcmp(PASTA(i).groupId, pasta->groupId) && !strcmp(PASTA(i).id, pasta->id)) {
      pthread_mutex_unlock(&colTrava); return 0;   // ja esta na tela (conta ou local)
    }
  if (!pastaLocalAcrescentar(pasta, tituloColecao, ns)) { pthread_mutex_unlock(&colTrava); return 0; }
  aplicarLocal();
  revisao++;
  gravarLocal();
  pthread_mutex_unlock(&colTrava);
  return 1;
}
int col_local_pasta_substituir(const char *groupId, const char *origemId,
                               const ColFolder *pasta) {
  ColFolder copia;
  char tituloColecao[COL_NOME_MAX];
  int ns, j, i, existe = 0, precisaLapide, effPastas, effFontes;
  if (!groupId || !chaveValida(groupId) || !origemId || !origemId[0] ||
      strlen(origemId) >= 96 || !pasta || !pasta->id[0] || !pasta->title[0]) return 0;
  ns = fontesValidas(pasta);
  if (ns < 1 || !pasta->sources) return 0;
  copia = *pasta;
  snprintf(copia.groupId, sizeof copia.groupId, "%s", groupId);
  tituloColecao[0] = 0;
  limparCampo(tituloColecao, sizeof tituloColecao, copia.group);
  pthread_mutex_lock(&colTrava);
  lerLocal();
  if (acharExcluida(groupId) >= 0) { pthread_mutex_unlock(&colTrava); return 0; }
  j = acharPastaLocal(groupId, origemId);
  if (j < 0) {
    for (i = 0; i < count; i++)
      if (!strcmp(PASTA(i).groupId, groupId) && !strcmp(PASTA(i).id, origemId) &&
          !foiInjetadaLocal(&PASTA(i))) { existe = 1; break; }
    if (!existe) { pthread_mutex_unlock(&colTrava); return 0; }
  }
  /* Tetos conferidos ANTES de apagar a origem: falhar depois perderia o
     registro atual sem gravar o novo. */
  effPastas = nPastasLocais - (j >= 0 ? 1 : 0);
  effFontes = nFontesStoreLocais - (j >= 0 ? pastasLocais[j].nFontes : 0);
  precisaLapide = j < 0 && strcmp(copia.id, origemId) != 0;
  if (effPastas >= COL_LOCAL_PASTAS_MAX || effFontes + ns > COL_FONTES_MAX ||
      (acharColecaoLocal(groupId) < 0 && nColsLocais >= COL_LOCAL_MAX) ||
      (precisaLapide && acharPastaExcluida(groupId, origemId) < 0 &&
       nPastasExcluidas >= COL_LOCAL_PASTAS_MAX)) {
    pthread_mutex_unlock(&colTrava); return 0;
  }
  if (j >= 0 && !pastaLocalApagarIndice(j)) { pthread_mutex_unlock(&colTrava); return 0; }
  if (precisaLapide && acharPastaExcluida(groupId, origemId) < 0) {
    int t = nPastasExcluidas++;
    snprintf(pastasExcluidas[t].grupoId, sizeof pastasExcluidas[t].grupoId, "%s", groupId);
    snprintf(pastasExcluidas[t].pastaId, sizeof pastasExcluidas[t].pastaId, "%s", origemId);
  }
  { int t = acharPastaExcluida(groupId, copia.id);
    if (t >= 0) {
      memmove(&pastasExcluidas[t], &pastasExcluidas[t + 1],
              sizeof pastasExcluidas[0] * (size_t)(nPastasExcluidas - t - 1));
      nPastasExcluidas--;
    } }
  if (!pastaLocalAcrescentar(&copia, tituloColecao, ns)) {
    pthread_mutex_unlock(&colTrava); return 0;
  }
  aplicarLocal();
  revisao++;
  gravarLocal();
  pthread_mutex_unlock(&colTrava);
  return 1;
}
int col_local_pasta_remover(const char *groupId, const char *folderId) {
  int j, i;
  if (!chaveValida(groupId) || !folderId || !folderId[0] || strlen(folderId) >= 96) return 0;
  pthread_mutex_lock(&colTrava);
  lerLocal();
  j = acharPastaLocal(groupId, folderId);
  if (j >= 0) {
    if (!pastaLocalApagarIndice(j)) { pthread_mutex_unlock(&colTrava); return 0; }
    aplicarLocal();
    revisao++;
    gravarLocal();
    pthread_mutex_unlock(&colTrava);
    return 1;
  }
  // Pasta da conta/pacote: lapide, para o proximo pull nao revive-la.
  if (acharPastaExcluida(groupId, folderId) >= 0 ||
      nPastasExcluidas >= COL_LOCAL_PASTAS_MAX) { pthread_mutex_unlock(&colTrava); return 0; }
  for (i = 0; i < count; i++)
    if (!strcmp(PASTA(i).groupId, groupId) && !strcmp(PASTA(i).id, folderId) &&
        !foiInjetadaLocal(&PASTA(i))) {
      j = nPastasExcluidas++;
      snprintf(pastasExcluidas[j].grupoId, sizeof pastasExcluidas[j].grupoId, "%s", groupId);
      snprintf(pastasExcluidas[j].pastaId, sizeof pastasExcluidas[j].pastaId, "%s", folderId);
      aplicarLocal();
      revisao++;
      gravarLocal();
      pthread_mutex_unlock(&colTrava);
      return 1;
    }
  pthread_mutex_unlock(&colTrava);
  return 0;
}
int col_local_mover_pasta(const char *groupId, const char *folderId, int direcao) {
  int *idx, m = 0, pos = -1, alvo, i, guardadas = 0, w;
  ColFolder tmp;
  if (!chaveValida(groupId) || !folderId || !folderId[0] || !direcao) return 0;
  pthread_mutex_lock(&colTrava);
  lerLocal();
  idx = malloc(sizeof(int) * (size_t)(count > 0 ? count : 1));
  if (!idx) { pthread_mutex_unlock(&colTrava); return 0; }
  for (i = 0; i < count; i++)
    if (!strcmp(PASTA(i).groupId, groupId)) {
      if (!strcmp(PASTA(i).id, folderId)) pos = m;
      idx[m++] = i;
    }
  alvo = pos < 0 ? -1 : pos + (direcao < 0 ? -1 : 1);
  if (pos < 0 || alvo < 0 || alvo >= m) { free(idx); pthread_mutex_unlock(&colTrava); return 0; }
  for (i = 0; i < nOrdensLocais; i++) if (!strcmp(ordensLocais[i].grupoId, groupId)) guardadas++;
  if (nOrdensLocais - guardadas + m > COL_LOCAL_ORDEM_MAX) {
    free(idx); pthread_mutex_unlock(&colTrava); return 0;
  }
  tmp = PASTA(idx[pos]);
  PASTA(idx[pos]) = PASTA(idx[alvo]);
  PASTA(idx[alvo]) = tmp;
  w = 0;
  for (i = 0; i < nOrdensLocais; i++)
    if (strcmp(ordensLocais[i].grupoId, groupId)) ordensLocais[w++] = ordensLocais[i];
  nOrdensLocais = w;
  for (i = 0; i < m; i++) {
    int j = nOrdensLocais++;
    snprintf(ordensLocais[j].grupoId, sizeof ordensLocais[j].grupoId, "%s", groupId);
    ordensLocais[j].pos = i;
    snprintf(ordensLocais[j].pastaId, sizeof ordensLocais[j].pastaId, "%s", PASTA(idx[i]).id);
  }
  free(idx);
  revisao++;
  gravarLocal();
  pthread_mutex_unlock(&colTrava);
  return 1;
}

void col_esquecer_perfil(void) {
  pthread_mutex_lock(&colTrava);
  free(ultimoJson);
  ultimoJson = NULL;
  ultimoComConta = 0;
  contaAplicada = 0;
  count = 0;
  semConta = 1;
  // Os nomes locais sao DO PERFIL. A proxima montagem os le do perfil novo;
  // aqui so soltamos a tabela do anterior (nada e apagado do disco).
  nNomesLocais = 0;
  nomesLidos = 0;
  nomesPerfil = 0;
  // A escrita local tambem e DO PERFIL: solta a tabela e o bloco injetado; o
  // arquivo do perfil novo e lido na proxima montagem (lerLocal).
  locaisLidas = 0;
  locaisPerfil = 0;
  nPastasInjetadas = 0;
  free(blocoInjetadoLocal); blocoInjetadoLocal = NULL;
  aplicarExtras();
  // Nenhuma pasta aponta mais para o bloco da conta (so as extras ficaram).
  free(fontesConta); fontesConta = NULL; nFontes = 0;
  revisao++;
  pthread_mutex_unlock(&colTrava);
  printf("[colecoes] troca de perfil: colecoes do perfil anterior fora da tela\n");
}

void col_chave_grupo(const char *group, char *dst, unsigned n) {
  for (int i = 0; i < count; i++)
    if (!strcasecmp(PASTA(i).group, group) && PASTA(i).groupId[0]) {
      snprintf(dst, n, "collection_%s", PASTA(i).groupId); return; }
  snprintf(dst, n, "collection_%s", group);
}

void col_chave_pasta(const ColFolder *f, char *dst, unsigned n) {
  if (!dst || !n) return;
  snprintf(dst, n, "collection_%s", f ? (f->groupId[0] ? f->groupId : f->group) : "");
}

int col_grupo_chave(const char *chave, int *indices, int max) {
  int n = 0;
  for (int i = 0; i < count && n < max; i++) {
    char k[192]; col_chave_pasta(&PASTA(i), k, sizeof k);
    if (!strcmp(k, chave)) indices[n++] = i;
  }
  return n;
}

int col_grupo_forma_chave(const char *chave) {
  int conta[COL_FORMA_N] = {0}, primeiro = -1, melhor;
  /* Override local (25): so vale para a colecao dona da chave (groupId bate
     com o sufixo collection_<id>), nunca para chave por titulo. Sem a guarda
     de modo: dado local e independente do modo, como o nome local — era ela
     que fazia tests/colecoes.sh falhar no modo legado. */
  if (chave && !strncmp(chave, "collection_", 11)) {
    const char *id = chave + 11;
    int i;
    for (i = 0; i < count; i++) {
      char k[192]; col_chave_pasta(&PASTA(i), k, sizeof k);
      if (!strcmp(k, chave) && PASTA(i).groupId[0] && !strcmp(PASTA(i).groupId, id)) {
        int f = col_forma_local(id);
        if (f >= 0) return f;
        break;
      }
    }
  }
  for (int i = 0; i < count; i++) {
    char k[192]; col_chave_pasta(&PASTA(i), k, sizeof k);
    int f = PASTA(i).forma;
    if (strcmp(k, chave) || f < 0 || f >= COL_FORMA_N) continue;
    if (primeiro < 0) primeiro = f;
    conta[f]++;
  }
  if (primeiro < 0) return COL_FORMA_PAISAGEM;
  melhor = primeiro;
  for (int i = 0; i < COL_FORMA_N; i++) if (conta[i] > conta[melhor]) melhor = i;
  return melhor;
}

// Ver colecoes.h. "Cara de id": tem '_' e nenhum espaco — o id cru do
// catalogo que a aba mostrava ("streaming_netflix_movies · Movies", pasta
// Netflix, 01/10). Nome de verdade com underscore e sem espaco nao foi visto.
static int caraDeId(const char *s, const char *catId) {
  if (!s || !s[0]) return 1;
  if (catId && !strcmp(s, catId)) return 1;
  return strchr(s, '_') && !strchr(s, ' ');
}
void col_nome_fonte(const ColSource *s, const char *manifesto, char *dst, unsigned n) {
  const char *nome = "";
  if (!dst || !n) return;
  if (s && !caraDeId(s->title, s->catId)) nome = s->title;
  else if (s && !caraDeId(manifesto, s->catId)) nome = manifesto;
  snprintf(dst, n, "%s", nome);
}

// A ORDEM DAS PASTAS DA FILEIRA DE COLECAO (2.0.5: "alem do estilo da fileira,
// ordenar elas por ano, ordem alfabetica, ordem da lista ou aleatorio").
//
// Recebe os indices como col_grupo_chave os devolve e os ordena NO LUGAR. E
// pura de proposito: a montagem da home (home.c) e o unico chamador de verdade
// e o teste chama direto — a semente entra como parametro para o embaralhado
// ser ESTAVEL na tela (uma vez por montagem, nunca por quadro) e deterministico
// no teste. Nao toma a trava das colecoes pelo mesmo motivo de col_grupo_chave:
// roda no fio de desenho, no passo da montagem que ja leu o conjunto.
//
// O ANO da pasta e o que o TITULO dela carrega (nv_ano_meta): a pasta nao tem
// campo de data — colecoes de anos e premios nomeiam as pastas com ele ("Anos
// 2000", "Oscar 1998"). Sem ano no fim, na ordem em que ja estavam.
static int colAnoPasta(int idx) {
  int a;
  if (idx < 0 || idx >= count) return 0;
  a = nv_ano_meta(PASTA(idx).title);
  // 0 = sem ano: o mais baixo de todos, o que o ordena DESCENDENTE deixa no
  // fim (a cronologica da pagina de colecao usa 9999 porque sobe).
  return a ? a : 0;
}

void col_ordenar_pastas(int *indices, int n, int ordem, unsigned semente) {
  if (!indices || n < 2) return;
  if (ordem == FIL_ORD_ANO) {
    // Insercao estavel DESCENDENTE (mais novo primeiro; 9999, sem ano, no
    // fim) — o mesmo criterio da Linha do tempo (home.c) e da ordenacao
    // cronologica da pagina de colecao (vertudo.c): dois do mesmo ano ficam
    // na ordem que a colecao deu.
    for (int i = 1; i < n; i++) {
      int v = indices[i], j = i;
      while (j > 0 && colAnoPasta(indices[j - 1]) < colAnoPasta(v)) {
        indices[j] = indices[j - 1];
        j--;
      }
      indices[j] = v;
    }
    return;
  }
  if (ordem == FIL_ORD_AZ) {
    // strcasecmp e como os titulos sao comparados em todo o app (a lista
    // alfabetica de Ajustes, filCmpFora); insercao estavel nele.
    for (int i = 1; i < n; i++) {
      int v = indices[i], j = i;
      while (j > 0 && strcasecmp(PASTA(indices[j - 1]).title, PASTA(v).title) > 0) {
        indices[j] = indices[j - 1];
        j--;
      }
      indices[j] = v;
    }
    return;
  }
  if (ordem == FIL_ORD_ALEATORIA) {
    // Fisher-Yates com um LCG de semente fixa: o embaralhado da montagem nao
    // muda de um quadro para o outro e o teste reproduz o mesmo baralho.
    // ponytail: LCG de 32 bits basta para <2048 pastas; trocar por algo melhor
    // so se um dia a conta reclamar de embaralhado "viciado".
    unsigned r = semente ? semente : 1;
    for (int i = n - 1; i > 0; i--) {
      r = r * 1664525u + 1013904223u;
      int j = (int)((r >> 16) % (unsigned)(i + 1));
      int t = indices[i]; indices[i] = indices[j]; indices[j] = t;
    }
  }
}
