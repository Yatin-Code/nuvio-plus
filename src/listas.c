// Ver listas.h para o que cada fonte entrega de verdade. Aqui fica o COMO.
#include "listas.h"
#include "trakt.h"
#include "simklauth.h"
#include "nuvem.h"
#include "descoberta.h"
#include "colecoes.h"
#include "addons.h"
#include "fileiras.h"
#include "dados.h"
#include "perfis.h"
#include "perfisessao.h"
#include "rede.h"
#include "js.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <pthread.h>
#include <time.h>

#ifndef LST_SO_ITENS
// A TABELA E COMPARTILHADA COM UM FIO DE REDE, entao tudo que a tela le passa
// por esta trava. E a mesma disciplina de vtTrava em descoberta.c: o fio
// escreve o lote inteiro de uma vez e a tela nunca ve meia lista.
static pthread_mutex_t trava = PTHREAD_MUTEX_INITIALIZER;
static LstLista  tabela[LST_MAX];
static int       nTabela;
static char      aviso[160];
static int       fioVivo;
static unsigned  geracao;          // invalida o resultado de um pedido trocado

// O QUE ESTE FIO FOI PEDIR. Copiado sob trava antes de sair, para o fio nunca
// ler um pedido que a pessoa ja trocou.
enum { PED_NADA = 0, PED_TRAKT_MINHAS, PED_TRAKT_BUSCA, PED_SIMKL_ITENS };
static char termoBusca[96];

// --------------------------------------------------------------- fixadas

typedef struct {
  int  fonte;
  char id[96];       // traktId em texto, colId, ou o estado do Simkl
  char midia[8];
  int  naHome;
  char titulo[128];
  char autor[64];
} LstFixa;
static LstFixa fixas[LST_FIX_MAX];
static int     nFixas;
static int     fixasLidas;
static int     perfilLido = -1;

const char *lst_arquivo(void) {
  static char nome[64];
  int p = perfis_ativo();
  if (p <= 0) { snprintf(nome, sizeof nome, "listas.txt"); return nome; }
  snprintf(nome, sizeof nome, "listas-p%d.txt", p);
  return nome;
}

// Campo de TSV: tabulacao e quebra viram espaco. Um titulo de lista com
// tabulacao dentro parte a linha em duas e a leitura seguinte pega lixo — a
// mesma guarda que agenda.c ja tem.
static void limpo(char *dst, size_t tam, const char *s) {
  size_t i = 0;
  if (!tam) return;
  if (!s) { dst[0] = 0; return; }
  for (; s[i] && i + 1 < tam; i++)
    dst[i] = (s[i] == '\t' || s[i] == '\n' || s[i] == '\r') ? ' ' : s[i];
  dst[i] = 0;
}

// A CHAVE de uma lista, que e o que sobrevive no arquivo. O id do Trakt e
// numerico, o da colecao e texto e o do Simkl e o nome do estado: um so campo
// cobre os tres porque eles nunca se misturam (a fonte vai na mesma linha).
static void chaveDe(const LstLista *l, char *dst, size_t n) {
  if (!l) { if (n) dst[0] = 0; return; }
  if (l->fonte == LST_TRAKT)      snprintf(dst, n, "%ld", l->traktId);
  else if (l->fonte == LST_NUVIO) snprintf(dst, n, "%s", l->colId);
  else                            snprintf(dst, n, "%s", l->estado);
}

// ---------------------------------------------- copia guardada (T149) ----
// AS LISTAS PESSOAIS GUARDADAS POR CONTA + PERFIL. O web (traktLibraryActivity-
// Refresh) guarda o estado sob a chave dono:perfil (resolveRemoteStoreKey) e so
// re-le a biblioteca quando a ATIVIDADE do Trakt mudou; uma leitura que falhou
// preserva copia E marcadores. Aqui a aba "Minhas listas" guardava NADA: cada
// entrada na tela refazia /users/me/lists, e a resposta falha apagava a fila
// inteira diante do usuario. Tudo aqui passa pela `trava` da tabela (quem le e
// quem publica e o mesmo fio de rede + a tela).
#define LST_REMOTAS_ARQ "listas-remotas"
#define LST_MEMBRO_MAX 120          // retrato de membros por lista (teto do menu)
#define LST_MEMBRO_ID 13            // "tt1234567" + nulo
#define LST_MEMBRO_PAGINA 100       // limit do Trakt (TRAKT_PAGE_LIMIT do web)
#define LST_MEMBRO_PAGINAS 3        // teto de paginas por tipo (o cap larga antes)
#define LST_MEMBRO_FIOS 3           // TRAKT_LIST_FETCH_CONCURRENCY do web
typedef struct {
  LstLista lista;             // definicao guardada (com atualizadaEm)
  char membro[LST_MEMBRO_MAX][LST_MEMBRO_ID];  // imdb dentro desta lista
  int nMembro;
  int incompleto;             // 1: o Trakt tinha mais itens do que o teto guardou
  int pendente;               // 1: definicao nova na tela, retrato em renovacao
} LstRemota;
static LstRemota remotas[LST_MAX];
static int nRemotas;
static TraktBiblEstado remotoEstado;
static int remotasLidas, remotasPerfil = -1;
// A ligacao da copia carregada: impressao digital da credencial que a escreveu.
static unsigned long long remotaLigacao;
static char arquivoLido[208];
// VERSAO DE MUTACAO (traktMutationVersion do web): sobe a cada escrita de
// membro; uma renovacao que começou antes dela se descarta em vez de regravar
// por cima do que o usuario acabou de mudar.
static unsigned long long membroVersao;
// Tentativa atual de renovacao "Minhas listas" (uma por lst_pedir deste aba).
static unsigned tentativaMinhas;

static void lerRemotas(void);
static void gravarRemotas(void);

// Relogio da copia. O teste congela (lst_teste_hora) para provar a renovacao
// diaria sem esperar um dia.
static long long horaTeste;
long long lst_hora_ms(void) {
  return horaTeste ? horaTeste : (long long)time(NULL) * 1000LL;
}
void lst_teste_hora(long long ms) { horaTeste = ms; }

// O DONO da copia: CONTA Nuvio no nome do arquivo (paridade do storeKey do
// web: "trakt-library:ownerId:profileId") + impressao digital da CREDENCIAL
// Trakt no cabecalho gravado. Sair da conta, entrar em outra, desconectar o
// Trakt ou trocar o token muda um dos dois — e nada da copia de um dono
// aparece para o proximo.
extern const char *sessao_usuario(void) NV_PERFIL_OPCIONAL;
// Chamado sob trava. Codificar o identificador inteiro, sem colisoes
// por truncamento, caracteres especiais ou a conta local.
static const char *lst_arquivo_remota(void) {
  static char nome[208];
  char conta[162] = "local";
  const char *s = sessao_usuario ? sessao_usuario() : NULL;
  if (s && *s) {
    conta[0] = 'u';
    for (size_t i = 0; s[i] && i < 80; i++)
      snprintf(conta + 1 + 2*i, 3, "%02x", (unsigned char)s[i]);
  }
  snprintf(nome, sizeof nome, LST_REMOTAS_ARQ "-%s-p%d.txt", conta, perfis_ativo());
  return nome;
}

static const char *nomeFonte(int f) {
  return f == LST_TRAKT ? "trakt" : f == LST_SIMKL ? "simkl" : "nuvio";
}
static int fonteDeNome(const char *s) {
  if (!strcmp(s, "trakt")) return LST_TRAKT;
  if (!strcmp(s, "simkl")) return LST_SIMKL;
  return LST_NUVIO;
}

static void aplicarHome(void);

static void gravarFixas(void) {
  char txt[LST_FIX_MAX * 320 + 256];
  size_t k = 0;
  int i;
  // O comentario vai NO ARQUIVO, pelo mesmo motivo de fileiras.c: quem o
  // encontrar primeiro sera alguem depurando a TV de outra pessoa.
  k += (size_t)snprintf(txt + k, sizeof txt - k,
      "# Listas fixadas na Biblioteca deste perfil.\n"
      "# fonte\\tid\\tmidia\\tnaHome\\ttitulo\\tautor\n");
  for (i = 0; i < nFixas && k + 320 < sizeof txt; i++)
    k += (size_t)snprintf(txt + k, sizeof txt - k, "%s\t%s\t%s\t%d\t%s\t%s\n",
                          nomeFonte(fixas[i].fonte), fixas[i].id,
                          fixas[i].midia[0] ? fixas[i].midia : "-",
                          fixas[i].naHome, fixas[i].titulo, fixas[i].autor);
  dados_gravar(lst_arquivo(), txt);
}

static void lerFixas(void) {
  char *b, *linha, *fim;
  int p = perfis_ativo();
  if (fixasLidas && p == perfilLido) return;
  nFixas = 0; fixasLidas = 1; perfilLido = p;
  b = dados_ler(lst_arquivo());
  if (!b) { aplicarHome(); return; }
  for (linha = b; *linha; linha = fim) {
    char *campo[6]; int c = 0; char *s;
    fim = strchr(linha, '\n');
    if (fim) *fim++ = 0; else fim = linha + strlen(linha);
    if (linha[0] == '#' || !linha[0]) continue;
    campo[c++] = linha;
    for (s = linha; *s && c < 6; s++) if (*s == '\t') { *s = 0; campo[c++] = s + 1; }
    if (c < 5 || nFixas >= LST_FIX_MAX) continue;
    { LstFixa *f = &fixas[nFixas];
      memset(f, 0, sizeof *f);
      f->fonte = fonteDeNome(campo[0]);
      snprintf(f->id, sizeof f->id, "%s", campo[1]);
      if (strcmp(campo[2], "-")) snprintf(f->midia, sizeof f->midia, "%s", campo[2]);
      f->naHome = atoi(campo[3]) ? 1 : 0;
      snprintf(f->titulo, sizeof f->titulo, "%s", campo[4]);
      if (c > 5) snprintf(f->autor, sizeof f->autor, "%s", campo[5]);
      if (f->id[0] && f->titulo[0]) nFixas++; }
  }
  free(b);
  // TROCA DE PERFIL: as pastas que a Home recebe sao as do perfil ATIVO. Sem
  // reaplicar aqui, quem trocasse de perfil continuaria com as fileiras do
  // perfil anterior ate reabrir a Biblioteca.
  aplicarHome();
}

static int acharFixa(const LstLista *l) {
  char ch[96];
  int i;
  if (!l) return -1;
  chaveDe(l, ch, sizeof ch);
  for (i = 0; i < nFixas; i++)
    if (fixas[i].fonte == l->fonte && !strcmp(fixas[i].id, ch)) return i;
  return -1;
}

int lst_fixada(const LstLista *l) { lerFixas(); return acharFixa(l) >= 0; }
int lst_na_home(const LstLista *l) {
  int i;
  lerFixas();
  i = acharFixa(l);
  return i >= 0 && fixas[i].naHome;
}

int lst_alternar_fixada(const LstLista *l) {
  int i;
  lerFixas();
  i = acharFixa(l);
  if (i >= 0) {
    // Desfixar tambem tira da Home: a fileira existia porque a lista estava
    // fixada aqui. Deixar a fileira orfa daria uma linha na home que nenhuma
    // tela sabe mais desligar.
    memmove(&fixas[i], &fixas[i + 1], sizeof fixas[0] * (size_t)(nFixas - i - 1));
    nFixas--;
    gravarFixas();
    aplicarHome();
    return 0;
  }
  if (nFixas >= LST_FIX_MAX) return 0;
  { LstFixa *f = &fixas[nFixas];
    memset(f, 0, sizeof *f);
    f->fonte = l->fonte;
    chaveDe(l, f->id, sizeof f->id);
    snprintf(f->midia, sizeof f->midia, "%s", l->midia);
    limpo(f->titulo, sizeof f->titulo, l->titulo);
    limpo(f->autor, sizeof f->autor, l->autor);
    nFixas++; }
  gravarFixas();
  return 1;
}

int lst_aceita_home(const LstLista *l, const char **porque) {
  if (porque) *porque = "";
  if (!l) return 0;
  if (l->fonte == LST_SIMKL) {
    // Ver listas.h: a fileira de colecao sabe pedir catalogo de addon, TMDB e
    // Trakt. Nao ha provedor Simkl em descoberta.c, e inventar um aqui seria
    // um segundo mecanismo de fileira para manter.
    if (porque) *porque = "A Home ainda não busca listas do Simkl";
    return 0;
  }
  if (l->fonte == LST_TRAKT && l->traktId <= 0) {
    if (porque) *porque = "Esta lista não tem id no Trakt";
    return 0;
  }
  if (l->fonte == LST_TRAKT && !nuvem_trakt_cliente()[0]) {
    if (porque) *porque = "Este pacote não tem a chave do Trakt";
    return 0;
  }
  return 1;
}

// A LISTA VIRA PASTA DE COLECAO. Nao ha formato novo: e o mesmo ColSource que
// colecoes.c monta quando o editor do site grava provider "trakt", e por isso
// desc_vertudo_fonte busca os itens sem uma linha de codigo nova.
#define LST_GRUPO_HOME "Minhas listas"

static void aplicarHome(void) {
  // static: eram LST_FIX_MAX pastas de 52 KB NA PILHA (1,2 MB). Com as fontes
  // fora da pasta (#255) cada uma tem ~4 KB, e col_extra_definir copia a fonte.
  static ColFolder pastas[LST_FIX_MAX];
  static ColSource fontes[LST_FIX_MAX];
  int n = 0, i;
  for (i = 0; i < nFixas && n < LST_FIX_MAX; i++) {
    ColFolder *v;
    if (!fixas[i].naHome || fixas[i].fonte != LST_TRAKT) continue;
    v = &pastas[n];
    memset(v, 0, sizeof *v);
    memset(&fontes[n], 0, sizeof fontes[n]);
    v->sources = &fontes[n];
    snprintf(v->group, sizeof v->group, "%s", LST_GRUPO_HOME);
    snprintf(v->groupId, sizeof v->groupId, "%s", "listas_fixadas");
    snprintf(v->id, sizeof v->id, "lista_trakt_%s", fixas[i].id);
    snprintf(v->title, sizeof v->title, "%s", fixas[i].titulo);
    { ColSource *s = &v->sources[0];
      snprintf(s->prov, sizeof s->prov, "trakt");
      s->traktLista = atol(fixas[i].id);
      snprintf(s->title, sizeof s->title, "%s", fixas[i].titulo);
      snprintf(s->midia, sizeof s->midia, "%s",
               fixas[i].midia[0] ? fixas[i].midia : "MOVIE");
      snprintf(s->ordenar, sizeof s->ordenar, "rank");
      snprintf(s->ordem, sizeof s->ordem, "asc");
      v->nSources = 1; }
    n++;
  }
  col_extra_definir(pastas, n);
}

int lst_alternar_home(const LstLista *l) {
  int i;
  const char *porque;
  if (!lst_aceita_home(l, &porque)) return 0;
  lerFixas();
  // Levar para a Home IMPLICA fixar: a pasta que a Home desenha e montada a
  // partir da linha do arquivo, e sem a linha nao ha o que montar.
  i = acharFixa(l);
  if (i < 0) { if (!lst_alternar_fixada(l)) return 0; i = acharFixa(l); }
  if (i < 0) return 0;
  fixas[i].naHome = !fixas[i].naHome;
  gravarFixas();
  if (l->fonte == LST_NUVIO) {
    // A pasta Nuvio JA e uma colecao e ja tem fileira propria na Home — a do
    // GRUPO dela. O que muda e o liga/desliga dessa fileira em fileiras.c, que
    // e onde essa escolha mora para todas as outras fileiras da home. Criar uma
    // segunda fileira para a mesma pasta a mostraria duas vezes.
    char chave[192] = "";
    int j, k;
    for (j = 0; j < col_n(); j++) {
      const ColFolder *f = col_folder(j);
      if (f && !strcmp(f->id, l->colId)) {
        col_chave_grupo(f->group, chave, sizeof chave); break; }
    }
    for (k = 0; chave[0] && k < fil_n(); k++) {
      if (strcmp(fil_chave(k), chave)) continue;
      if (fixas[i].naHome) { int e = 0; fil_adicionar(k, &e); }
      else                   fil_remover(k);
      break;
    }
  } else aplicarHome();
  return fixas[i].naHome;
}

void lst_iniciar(void) {
  fixasLidas = 0;
  lerFixas();
  aplicarHome();
}

void lst_esquecer(void) {
  pthread_mutex_lock(&trava);
  nTabela = 0; aviso[0] = 0; geracao++;
  // A copia guardada volta a ser lida do disco na proxima consulta: troca de
  // perfil e saida de sessao nao podem herdar o retrato do anterior.
  tentativaMinhas++;
  nRemotas = 0; remotasLidas = 0; remotasPerfil = -1;
  memset(&remotoEstado, 0, sizeof remotoEstado);
  pthread_mutex_unlock(&trava);
  nFixas = 0; fixasLidas = 0; perfilLido = -1;
  col_extra_definir(NULL, 0);
}

void lst_esquecer_conta(void) {
  // Apaga ANTES de soltar a memoria: lst_arquivo() depende de perfis_ativo(),
  // que continua valendo aqui, e nao do que ficou em `perfilLido`. A copia
  // guardada (T149) e dado da conta: sai junto com ela, so do perfil ativo.
  dados_apagar(lst_arquivo());
  pthread_mutex_lock(&trava);
  tentativaMinhas++;
  dados_apagar(lst_arquivo_remota());
  pthread_mutex_unlock(&trava);
  lst_esquecer();
}

// ------------------------------------------------------------ leitura JSON

// VALOR CRU DE UMA CHAVE DE PROFUNDIDADE 1, e nao js_bruto.
//
// js_bruto casa a PRIMEIRA ocorrencia do nome no texto, o que e certo nos
// documentos rasos para os quais ele nasceu e errado aqui: o objeto de lista do
// Trakt tem "ids" na raiz e OUTRO "ids" dentro de "user", e a ordem dos campos
// na resposta nao e contrato de API nenhum. Trocada a ordem, o id da lista
// viraria o slug do dono — em silencio, porque o sintoma seria uma lista que
// abre vazia. E o mesmo motivo por que js_texto_raiz_em existe.
//
// Exige ':' depois do nome: sem isso `{"type":"list","list":{...}}` casaria com
// o VALOR "list" antes de chegar na chave.
static int brutoRaiz(const char *ini, const char *fim, const char *chave,
                     char *dst, size_t tam) {
  const char *p;
  size_t nChave;
  int prof = 0;
  if (!ini || !chave || !dst || !tam) return 0;
  dst[0] = 0;
  nChave = strlen(chave);
  p = strchr(ini, '{');
  if (!p || (fim && p >= fim)) return 0;
  for (; *p && (!fim || p < fim); p++) {
    if (*p == '"') {
      const char *i2 = p + 1, *q = i2, *v, *f;
      size_t n;
      while (*q && *q != '"') q += (*q == '\\' && q[1]) ? 2 : 1;
      if (prof != 1 || (size_t)(q - i2) != nChave || strncmp(i2, chave, nChave)) {
        p = *q ? q : q - 1;
        continue;
      }
      v = q + 1;
      while (*v == ' ' || *v == '\n' || *v == '\t' || *v == '\r') v++;
      if (*v != ':') { p = *q ? q : q - 1; continue; }
      for (v++; *v == ' ' || *v == '\n' || *v == '\t' || *v == '\r'; v++) ;
      if (*v == '{' || *v == '[') f = js_fim(v);
      else if (*v == '"') {
        const char *r = v + 1;
        while (*r && *r != '"') r += (*r == '\\' && r[1]) ? 2 : 1;
        f = *r ? r + 1 : r;
      } else { const char *r = v;
        while (*r && *r != ',' && *r != '}' && *r != ']') r++; f = r; }
      n = (size_t)(f - v);
      if (n + 1 > tam) return 0;
      memcpy(dst, v, n);
      dst[n] = 0;
      return 1;
    }
    if (*p == '{' || *p == '[') prof++;
    else if (*p == '}' || *p == ']') { if (--prof <= 0) break; }
  }
  return 0;
}

// UM OBJETO DE LISTA DO TRAKT -> LstLista. Serve aos tres formatos porque os
// tres carregam o MESMO objeto; o que muda e o envelope em volta.
static int lerListaTrakt(const char *p, const char *f, LstLista *d) {
  memset(d, 0, sizeof *d);
  d->fonte = LST_TRAKT;
  d->curtidas = -1;
  d->itens = -1;
  js_texto_raiz_em(p, f, "name", d->titulo, sizeof d->titulo);
  if (!d->titulo[0]) return 0;
  js_texto_raiz_em(p, f, "description", d->descricao, sizeof d->descricao);
  // `ids` E `user` sao objetos irmaos e os dois tem "slug". O id numerico vive
  // em ids.trakt; o apelido do dono vive em user.username. Ler com js_num/
  // js_texto crus casaria o primeiro que aparecesse no texto, entao cada um e
  // lido DENTRO do seu objeto.
  { char ids[256] = "";
    if (brutoRaiz(p, f, "ids", ids, sizeof ids))
      d->traktId = (long)js_num(ids, ids + strlen(ids), "trakt", 0.0); }
  { char usr[400] = "";
    if (brutoRaiz(p, f, "user", usr, sizeof usr)) {
      const char *uf = usr + strlen(usr);
      if (!js_texto_raiz_em(usr, uf, "username", d->autor, sizeof d->autor))
        js_texto(usr, uf, "slug", d->autor, sizeof d->autor); } }
  d->itens    = (int)js_num(p, f, "item_count", -1.0);
  d->curtidas = (int)js_num(p, f, "likes", -1.0);
  if (d->curtidas < 0) d->curtidas = (int)js_num(p, f, "like_count", -1.0);
  // QUANDO O TRAKT TOCOU A LISTA. E a marca da copia guardada (T149): com ela,
  // uma releitura reaproveita a definicao intocada em vez de trocar a fila
  // inteira, e a copia sabe se a atividade que viu ja e esta.
  js_texto_raiz_em(p, f, "updated_at", d->atualizadaEm, sizeof d->atualizadaEm);
  // TIPO DE MIDIA: a lista do Trakt mistura filme e serie, e /lists/<id>/items
  // pede UM tipo por vez (e assim que descoberta.c ja monta a URL). O padrao e
  // filme e a tela oferece a troca — inventar "ambos" aqui seria prometer o que
  // o caminho de busca nao faz.
  snprintf(d->midia, sizeof d->midia, "MOVIE");
  return 1;
}

int lst_ler_trakt(const char *json, int envelope) {
  const char *p;
  int n = 0;
  if (!json) return 0;
  p = *json == '[' ? js_raiz_array(json) : NULL;
  for (; p && *p == '{' && n < LST_MAX; p = js_prox(js_fim(p))) {
    const char *f = js_fim(p);
    if (envelope) {
      char dentro[1600];
      if (!brutoRaiz(p, f, "list", dentro, sizeof dentro)) continue;
      if (lerListaTrakt(dentro, dentro + strlen(dentro), &tabela[n])) n++;
    } else if (lerListaTrakt(p, f, &tabela[n])) n++;
  }
  nTabela = n;
  return n;
}

// ITENS DO SIMKL. O envelope e {"movies":[{"movie":{...}}]} ou
// {"shows":[{"show":{...}}]}; o que interessa do item e o titulo, o ano e o
// ids.imdb — com o imdb, trakt_enfeitar_lote resolve arte e sinopse pelo
// Cinemeta sem credencial nenhuma, que e o mesmo caminho da fileira "Continuar
// assistindo".
int lst_ler_simkl_itens(const char *json, int serie, CatItem *dst, int max) {
  // Anime e um TERCEIRO tipo no Simkl (raiz "anime", objeto interno "anime")
  // e vem do endpoint /sync/all-items/anime/<estado>: vai para o lado das
  // series, junto com o que ja veio de shows.
  static const char *vetores[] = { "movies", "shows", "anime" };
  static const char *chaves[]  = { "movie", "show", "anime" };
  const char *p;
  int n = 0, k;
  if (!json || !dst) return 0;
  for (k = serie ? 1 : 0; k < (serie ? 3 : 1) && n < max; k++)
  for (p = js_array(json, NULL, vetores[k]); p && *p == '{' && n < max;
       p = js_prox(js_fim(p))) {
    const char *f = js_fim(p);
    char obj[900] = "";
    const char *oi = p, *of = f;
    CatItem *d = &dst[n];
    char imdb[32] = "";
    if (brutoRaiz(p, f, chaves[k], obj, sizeof obj) ||
        (k == 2 && brutoRaiz(p, f, "show", obj, sizeof obj))) {
      oi = obj; of = obj + strlen(obj);
    }
    memset(d, 0, sizeof *d);
    js_texto_raiz_em(oi, of, "title", d->titulo, sizeof d->titulo);
    { char ids[300] = "";
      if (brutoRaiz(oi, of, "ids", ids, sizeof ids)) {
        js_texto(ids, ids + strlen(ids), "imdb", imdb, sizeof imdb);
        d->tmdb = (long)js_num(ids, NULL, "tmdb", 0);
        if (!imdb[0] && d->tmdb > 0)
          snprintf(imdb, sizeof imdb, "tmdb:%ld", d->tmdb);
        if (!imdb[0]) {
          long id = (long)js_num(ids, NULL, "simkl", 0);
          if (id > 0) snprintf(imdb, sizeof imdb, "simkl:%ld", id);
        }
      } }
    if (!d->titulo[0]) continue;
    snprintf(d->imdb, sizeof d->imdb, "%s", imdb);
    snprintf(d->tipo, sizeof d->tipo, "%s", serie ? "series" : "movie");
    { int ano = (int)js_num(oi, of, "year", 0.0);
      if (ano > 1800) snprintf(d->meta, sizeof d->meta, "%d", ano); }
    n++;
  }
  return n;
}

// ------------------------------------------------------------ fontes locais

// NUVIO: as pastas de colecao da conta. Zero pedidos — ja estao em memoria
// (sync_pull_collections -> col_definir_json). Uma pasta por lista, com o GRUPO
// como autor: e assim que a pessoa reconhece de onde ela veio na conta.
static int montarNuvio(void) {
  int i, n = 0;
  for (i = 0; i < col_n() && n < LST_MAX; i++) {
    const ColFolder *f = col_folder(i);
    LstLista *d;
    if (!f || !f->title[0] || !f->nSources) continue;
    // A pasta que ESTA TELA criou para a Home nao volta como "lista do Nuvio":
    // ela e uma lista do Trakt fixada aqui, e apareceria duas vezes.
    if (!strcmp(f->group, LST_GRUPO_HOME)) continue;
    d = &tabela[n];
    memset(d, 0, sizeof *d);
    d->fonte = LST_NUVIO;
    d->itens = -1;
    d->curtidas = -1;
    snprintf(d->titulo, sizeof d->titulo, "%s", f->title);
    snprintf(d->autor, sizeof d->autor, "%s", f->group);
    snprintf(d->colId, sizeof d->colId, "%s", f->id);
    n++;
  }
  nTabela = n;
  if (!n) snprintf(aviso, sizeof aviso,
                   "Nenhuma coleção na sua conta Nuvio ainda");
  return n;
}

// SIMKL: os cinco estados de acompanhamento. Nao ha pedido para LISTAR — os
// estados sao fixos na API; so o que a pessoa abrir e baixado.
static const struct { const char *estado; const char *rotulo; } SMK[] = {
  { "watching",    "Assistindo" },
  { "plantowatch", "Quero assistir" },
  { "completed",   "Concluídos" },
  { "hold",        "Em pausa" },
  { "dropped",     "Abandonados" },
};
static int montarSimkl(void) {
  int i, n = 0;
  if (!simklauth_token()[0]) {
    nTabela = 0;
    snprintf(aviso, sizeof aviso,
             "Conecte sua conta do Simkl em Ajustes para ver estas listas");
    return 0;
  }
  for (i = 0; i < (int)(sizeof SMK / sizeof SMK[0]); i++) {
    LstLista *d = &tabela[n++];
    memset(d, 0, sizeof *d);
    d->fonte = LST_SIMKL;
    d->itens = -1;
    d->curtidas = -1;
    snprintf(d->titulo, sizeof d->titulo, "%s", SMK[i].rotulo);
    snprintf(d->estado, sizeof d->estado, "%s", SMK[i].estado);
    snprintf(d->midia, sizeof d->midia, "MOVIE");
  }
  nTabela = n;
  return n;
}

static int montarFixadas(void) {
  int i, n = 0;
  lerFixas();
  for (i = 0; i < nFixas && n < LST_MAX; i++) {
    LstLista *d = &tabela[n++];
    memset(d, 0, sizeof *d);
    d->fonte = fixas[i].fonte;
    d->itens = -1;
    d->curtidas = -1;
    snprintf(d->titulo, sizeof d->titulo, "%s", fixas[i].titulo);
    snprintf(d->autor, sizeof d->autor, "%s", fixas[i].autor);
    snprintf(d->midia, sizeof d->midia, "%s", fixas[i].midia);
    if (fixas[i].fonte == LST_TRAKT)      d->traktId = atol(fixas[i].id);
    else if (fixas[i].fonte == LST_NUVIO) snprintf(d->colId, sizeof d->colId, "%s", fixas[i].id);
    else                                  snprintf(d->estado, sizeof d->estado, "%s", fixas[i].id);
  }
  nTabela = n;
  if (!n) snprintf(aviso, sizeof aviso,
                   "Nada fixado ainda. Abra uma lista e escolha Fixar na Biblioteca.");
  return n;
}

// ---------------------------------------------- copia guardada (T149) ----
// A copia so vale para a credencial que a escreveu. Desconectar o Trakt,
// trocar de conta ou renovar o token muda a impressao digital: a copia em
// memoria sai inteira — o disco fica (o proximo estado bom o regrava com a
// ligacao nova). Roda ANTES de qualquer uso, inclusive do early-return.
static void copiaConferirLigacao(void) {
  unsigned long long atual;
  if (!remotasLidas) return;
  atual = trakt_cache_marca();
  if (atual && remotaLigacao == atual) return;
  memset(remotas, 0, sizeof remotas); nRemotas = 0;
  memset(&remotoEstado, 0, sizeof remotoEstado);
  remotaLigacao = atual;
}

// LE a copia do disco da CONTA + perfil ATIVOS. Como lerFixas: uma leitura por
// dono, e a troca abandona o que veio do anterior. Primeira linha util =
// marcadores (com a ligacao da credencial); as demais, listas.
static void lerRemotas(void) {
  char *b, *linha, *fim;
  int p = perfis_ativo();
  int marcadoresVistos = 0;
  copiaConferirLigacao();
  const char *arquivo = lst_arquivo_remota();
  if (remotasLidas && p == remotasPerfil && !strcmp(arquivoLido, arquivo)) return;
  snprintf(arquivoLido, sizeof arquivoLido, "%s", arquivo);
  memset(remotas, 0, sizeof remotas); nRemotas = 0; remotasLidas = 1; remotasPerfil = p;
  memset(&remotoEstado, 0, sizeof remotoEstado);
  remotaLigacao = trakt_cache_marca();
  if (!remotaLigacao) return;
  b = dados_ler(arquivoLido);
  if (!b) return;
  for (linha = b; *linha; linha = fim) {
    char *campo[8]; int c = 0; char *s;
    fim = strchr(linha, '\n');
    if (fim) *fim++ = 0; else fim = linha + strlen(linha);
    if (linha[0] == '#' || !linha[0]) continue;
    campo[c++] = linha;
    for (s = linha; *s && c < 8; s++) if (*s == '\t') { *s = 0; campo[c++] = s + 1; }
    if (!marcadoresVistos) {
      marcadoresVistos = 1;
      if (c >= 4) {
        snprintf(remotoEstado.listasAtiv, sizeof remotoEstado.listasAtiv, "%s", campo[0]);
        snprintf(remotoEstado.watchlistAtiv, sizeof remotoEstado.watchlistAtiv, "%s", campo[1]);
        remotoEstado.sincronizadoEm = atoll(campo[2]);
        remotoEstado.renovacaoCompletaEm = atoll(campo[3]);
      }
      // Ligacao gravada: sem ela (arquivo antigo) a copia nao prova dono.
      remotaLigacao = c >= 5 ? strtoull(campo[4], NULL, 16) : 0;
      continue;
    }
    if (c != 7 && c != 8) continue;
    if (nRemotas >= LST_MAX) continue;
    { LstRemota *r = &remotas[nRemotas];
      LstLista *d = &r->lista;
      memset(d, 0, sizeof *d);
      memset(r->membro, 0, sizeof r->membro);
      d->fonte = LST_TRAKT;
      d->itens = -1; d->curtidas = -1;
      r->pendente = 0;              // no disco nao existe retrato "em renovacao"
      // Arquivo sem a coluna de incompleto: conservador — a ausencia vira
      // "desconhecido", nunca um falso negativo.
      r->incompleto = c < 8 ? 1 : (campo[7][0] == '1');
      d->traktId = atol(campo[0]);
      snprintf(d->titulo, sizeof d->titulo, "%s", campo[1]);
      snprintf(d->atualizadaEm, sizeof d->atualizadaEm, "%s", campo[2]);
      if (c > 3) snprintf(d->autor, sizeof d->autor, "%s", campo[3]);
      if (c > 4) { d->itens = atoi(campo[4]);
                   if (d->itens <= 0) d->itens = -1; }
      if (c > 5) { d->curtidas = atoi(campo[5]);
                   if (d->curtidas <= 0) d->curtidas = -1; }
      if (c > 6) {   // membros guardados: imdb separado por virgula
        const char *m = campo[6];
        while (*m && r->nMembro < LST_MEMBRO_MAX) {
          size_t n = strcspn(m, ",");
          if (n && n < LST_MEMBRO_ID) {
            memcpy(r->membro[r->nMembro], m, n);
            r->membro[r->nMembro][n] = 0;
            r->nMembro++;
          }
          m += n + (m[n] ? 1 : 0);
        }
      }
      if (d->traktId > 0 && d->titulo[0]) nRemotas++; }
  }
  free(b);
  // O arquivo pode ter nascido de OUTRA credencial (troca de conta no mesmo
  // conta+perfil): a ligacao veio do disco, entao a conferencia roda de novo —
  // a copia nunca chega a quem le com a ligacao errada.
  copiaConferirLigacao();
}

// GRAVA a copia da CONTA + perfil ativos. Mesmo formato TSV comentado das
// fixadas: quem abrir o arquivo primeiro sera alguem depurando a TV de outra
// pessoa. A segunda linha leva a ligacao (impressao digital da credencial,
// marca para invalidar o cache) — NENHUM material de credencial vai para o disco. static: a
// copia inteira com retratos de membros passa de 100 KB — nada disso na pilha
// de TV.
static void gravarRemotas(void) {
  static char txt[LST_MAX * 1900 + 512];
  size_t k = 0;
  int i;
  k += (size_t)snprintf(txt + k, sizeof txt - k,
      "# Copia das listas pessoais do Trakt desta conta e perfil (T149).\n"
      "# A marca serve apenas para invalidar o cache.\n");
  k += (size_t)snprintf(txt + k, sizeof txt - k, "%s\t%s\t%lld\t%lld\t%016llx\n",
                        remotoEstado.listasAtiv, remotoEstado.watchlistAtiv,
                        remotoEstado.sincronizadoEm, remotoEstado.renovacaoCompletaEm,
                        remotaLigacao);
  for (i = 0; i < nRemotas && k + 1900 < sizeof txt; i++) {
    const LstLista *d = &remotas[i].lista;
    char titulo[128], autor[64];
    limpo(titulo, sizeof titulo, d->titulo);
    limpo(autor, sizeof autor, d->autor);
    k += (size_t)snprintf(txt + k, sizeof txt - k, "%ld\t%s\t%s\t%s\t%d\t%d\t",
                          d->traktId, titulo, d->atualizadaEm, autor,
                          d->itens, d->curtidas);
    for (int m = 0; m < remotas[i].nMembro && k + 24 < sizeof txt; m++)
      k += (size_t)snprintf(txt + k, sizeof txt - k, "%s%s",
                            m ? "," : "", remotas[i].membro[m]);
    k += (size_t)snprintf(txt + k, sizeof txt - k, "\t%d\n", remotas[i].incompleto ? 1 : 0);
  }
  if (remotaLigacao && remotaLigacao == trakt_cache_marca() && !strcmp(arquivoLido, lst_arquivo_remota()))
    dados_gravar(arquivoLido, txt);
}

// A COPIA VIRA TABELA DA TELA. Mesmo contrato do fio: substitui o lote inteiro.
static void publicarRemotas(void) {
  nTabela = 0;
  for (int i = 0; i < nRemotas && nTabela < LST_MAX; i++)
    tabela[nTabela++] = remotas[i].lista;
}

int lst_remotas_n(void) {
  int v;
  pthread_mutex_lock(&trava);
  lerRemotas();
  v = nRemotas;
  pthread_mutex_unlock(&trava);
  return v;
}

// O MESMO LOOP de lst_ler_trakt, para um destino LOCAL do fio: a fusao T149
// precisa das definicoes ANTES de decidir que itens baixar, e rede sob a
// trava da tabela e proibido aqui dentro.
static int lerListasLocal(const char *json, LstLista *dst, int max) {
  const char *p;
  int n = 0;
  if (!json) return 0;
  p = *json == '[' ? js_raiz_array(json) : NULL;
  for (; p && *p == '{' && n < max; p = js_prox(js_fim(p))) {
    const char *f = js_fim(p);
    if (lerListaTrakt(p, f, &dst[n])) n++;
  }
  return n;
}

// MEMBROS DE UMA LISTA PESSOAL (/users/me/lists/<id>/items/movie e show).
// Devolve quantas ENTRADAS o corpo traz (contadas mesmo acima do teto) — e a
// pagina curta que diz ao chamador que o tipo acabou. Membro que o Trakt
// confirmou mas o teto nao guardou marca `incompleto`: ausencia deixara de ser
// "fora da lista" e passara a "desconhecido" (nunca um falso negativo).
static int lerMembrosCorpo(const char *corpo, LstRemota *r) {
  const char *p;
  int entradas = 0;
  if (!corpo) return 0;
  p = *corpo == '[' ? js_raiz_array(corpo) : NULL;
  for (; p && *p == '{'; p = js_prox(js_fim(p))) {
    const char *f = js_fim(p), *obj = NULL;
    char dentro[900] = "", ids[300] = "", imdb[32] = "";
    const char *oi, *of;
    entradas++;
    if (r->nMembro >= LST_MEMBRO_MAX) { r->incompleto = 1; continue; }
    if (brutoRaiz(p, f, "movie", dentro, sizeof dentro)) obj = "movie";
    else if (brutoRaiz(p, f, "show", dentro, sizeof dentro)) obj = "show";
    if (!obj) { r->incompleto = 1; continue; }
    oi = dentro; of = dentro + strlen(dentro);
    (void)obj;
    if (!brutoRaiz(oi, of, "ids", ids, sizeof ids)) { r->incompleto = 1; continue; }
    js_texto(ids, ids + strlen(ids), "imdb", imdb, sizeof imdb);
    if (strncmp(imdb, "tt", 2) || !imdb[2] || imdb[2 + strspn(imdb + 2, "0123456789")]) { r->incompleto = 1; continue; }
    { int dupla = 0;
      for (int k = 0; k < r->nMembro; k++)
        if (!strcmp(r->membro[k], imdb)) { dupla = 1; break; }
      if (dupla) continue;
      if (strlen(imdb) >= LST_MEMBRO_ID) { r->incompleto = 1; continue; }
      memcpy(r->membro[r->nMembro], imdb, strlen(imdb) + 1);
      r->nMembro++;
    }
  }
  return entradas;
}

static int respostaLista(const char *corpo) {
  if (!corpo) return 0;
  corpo += strspn(corpo, " \t\r\n");
  if (*corpo != '[') return 0;
  const char *fim = js_fim(corpo);
  if (fim <= corpo || fim[-1] != ']' || fim[strspn(fim, " \t\r\n")]) return 0;
  const char *p = corpo + 1;
  p += strspn(p, " \t\r\n");
  while (p < fim - 1) {
    if (*p != '{') return 0;
    p = js_fim(p);
    if (p >= fim || p[-1] != '}') return 0;
    p += strspn(p, " \t\r\n");
    if (p == fim - 1) return 1;
    if (*p++ != ',') return 0;
    p += strspn(p, " \t\r\n");
    if (p >= fim - 1) return 0;
  }
  return p == fim - 1;
}

// Array valido e VAZIO ("[]"): indice sem listas e real, nao e falha de parse.
static int corpoSoVazio(const char *corpo) {
  if (!corpo) return 0;
  corpo += strspn(corpo, " \t\r\n");
  if (corpo[0] != '[' || corpo[1] != ']') return 0;
  return corpo[2 + strspn(corpo + 2, " \t\r\n")] == 0;
}

// PAGINAS DE MEMBROS de uma lista (movie e show). O web pagina ate o fim
// (fetchAllTraktPages); aqui o teto e o retrato do escolhedor (120), entao a
// leitura para no teto — e o que ficou de fora vira `incompleto`. Falha em
// qualquer pagina e renovacao FALHA inteira — paridade do fetchTraktPersonal-
// State do web, que deixa a copia guardada de pe em vez de gravar metade.
static int baixarMembros(const char *const *cab, long traktId, LstRemota *r) {
  static const char *tipos[] = { "movie", "show" };
  char url[160];
  r->nMembro = 0; r->incompleto = 0; r->pendente = 0;
  for (unsigned k = 0; k < sizeof tipos / sizeof tipos[0]; k++) {
    int pagina = 1;
    for (;;) {
      char *corpo;
      int entradas;
      snprintf(url, sizeof url,
               "https://api.trakt.tv/users/me/lists/%ld/items/%s?limit=%d&page=%d",
               traktId, tipos[k], LST_MEMBRO_PAGINA, pagina);
      corpo = rede_baixar_com(url, 15, cab);
      if (!respostaLista(corpo)) { free(corpo); return 0; }
      entradas = lerMembrosCorpo(corpo + strspn(corpo, " \t\r\n"), r);
      free(corpo);
      if (entradas < LST_MEMBRO_PAGINA) break;   // pagina curta: fim deste tipo
      if (r->nMembro >= LST_MEMBRO_MAX || pagina >= LST_MEMBRO_PAGINAS) {
        r->incompleto = 1;                       // teto atingido: valido, mas parcial
        return 1;
      }
      pagina++;
    }
  }
  return 1;
}

// ------------------------------------------------------------ fio de rede

static void escapar(const char *s, char *dst, size_t n) {
  size_t k = 0;
  for (; *s && k + 4 < n; s++) {
    unsigned char c = (unsigned char)*s;
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
        (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.') dst[k++] = (char)c;
    else { snprintf(dst + k, n - k, "%%%02X", c); k += 3; }
  }
  dst[k] = 0;
}

typedef struct {
  unsigned geracao;
  unsigned long long credencial;
  char arquivo[208];
  unsigned tentativa;    // tentativa da renovacao "Minhas listas"
  uint64_t sessao;
  int qual;
  char termo[96], aut[200], chave[200];
} ListaTarefa;

// RESULTADO VENCIDO (paridade dos dois guardas do web: storeKey + traktMutation-
// Version, fetchTraktLibrary). Chamado sob `trava`. A leitura descartada nao
// toca copia nem marcadores: a proxima checada repete o que faltou. Troca de
// perfil ou de credencial (logout, outra conta, 401 confirmado), escrita de
// membro no meio da leitura ou pedido novo da mesma aba: nada do que veio
// antes publica.
static int resultadoVencido(const ListaTarefa *t, unsigned long long credCap,
                            unsigned long long membroCap) {
  return t->geracao != geracao || t->tentativa != tentativaMinhas ||
         trakt_credencial_geracao() != credCap || membroVersao != membroCap ||
         trakt_sessao_e_morta();
}

// O DONO da copia (conta + perfil) mudou no meio da leitura? O storeKey do web
// e re-resolvido DEPOIS da rede e a leitura descartada se mudou; aqui o nome
// do arquivo da copia e a mesma prova. Chamado sob `trava`.
static int donoMudou(const char *dono) {
  return strcmp(dono, lst_arquivo_remota()) != 0;
}

// FASE B DA RENOVACAO: membros das listas mudadas em LST_MEMBRO_FIOS fios
// (mapWithConcurrency(3) do web). Cada fio so escreve no slot que pegou; a
// rede nunca segura a `trava` da tabela. Sem fios, em serie, mesmo resultado.
typedef struct {
  const char *const *cab;
  LstRemota **pend;
  int n, proxima, falha;
  pthread_mutex_t m;
} MembrosFila;

static void *fioMembros(void *u) {
  MembrosFila *f = u;
  for (;;) {
    int i;
    pthread_mutex_lock(&f->m);
    i = f->proxima++;
    pthread_mutex_unlock(&f->m);
    if (i >= f->n) return NULL;
    if (!baixarMembros(f->cab, f->pend[i]->lista.traktId, f->pend[i])) {
      pthread_mutex_lock(&f->m);
      f->falha = 1;
      pthread_mutex_unlock(&f->m);
    }
  }
}

static int baixarPendentes(const char *const *cab, LstRemota *fusao, int nFusao) {
  LstRemota *pend[LST_MAX];
  pthread_t fios[LST_MEMBRO_FIOS];
  MembrosFila fila;
  int nPend = 0, criados = 0;
  for (int i = 0; i < nFusao && nPend < LST_MAX; i++)
    if (fusao[i].pendente) pend[nPend++] = &fusao[i];
  if (!nPend) return 1;
  fila.cab = cab; fila.pend = pend; fila.n = nPend;
  fila.proxima = 0; fila.falha = 0;
  pthread_mutex_init(&fila.m, NULL);
  for (int q = 0; q < LST_MEMBRO_FIOS; q++)
    if (pthread_create(&fios[criados], NULL, fioMembros, &fila) == 0) criados++;
  if (!criados) fioMembros(&fila);
  for (int q = 0; q < criados; q++) pthread_join(fios[q], NULL);
  pthread_mutex_destroy(&fila.m);
  return !fila.falha;
}

static void *fioListas(void *u) {
  ListaTarefa *t = u;
  char url[300], termo[300], *corpo = NULL;
  int qual = t->qual;
  escapar(t->termo, termo, sizeof termo);
  // CICLO T149 PARA "MINHAS LISTAS": atividade primeiro, so o que mudou e
  // re-lido, e a copia guardada responde quando nada mudou ou tudo falhou.
  // A rede roda FORA da trava; a publicacao vem depois, com geracao nova.
  char ativListas[40] = "", ativWatch[40] = "";
  TraktBiblEstado estadoLocal;
  TraktBiblPlano plano;
  int minhas = 0, copiaDisponivel = 0, pendentes = 0;
  LstRemota *fusaoLocal = NULL;   // resultado da fusao (heap, liberado abaixo)
  LstRemota *copiaLocal = NULL;   // retrato guardado, lido sob trava
  int nFusaoLocal = 0, nCopia = 0, itensOkLocal = 1;
  // CREDENCIAL capturada antes de qualquer rede: o que vier dela so publica
  // se ela continuar a mesma no fim (logout no meio descarta, nao regrava).
  unsigned long long credCap = t->credencial;
  unsigned long long membroCap = 0;
  const char *cabMinhas[4];       // vive ate o fim do fio: as fases A e B usam
  char dono[208];                  // dono da copia na hora da leitura
  dono[0] = 0;
  if (qual == PED_TRAKT_MINHAS) copiaLocal = malloc(sizeof *copiaLocal * LST_MAX);
  if (perfis_sessao_atual(t->sessao)) {
    if (qual == PED_TRAKT_MINHAS && t->aut[0]) {
      char *corpoAtiv, obj[240];
      minhas = 1;
      cabMinhas[0] = t->aut; cabMinhas[1] = "trakt-api-version: 2";
      cabMinhas[2] = t->chave; cabMinhas[3] = NULL;
      corpoAtiv = rede_baixar_com("https://api.trakt.tv/sync/last_activities", 15, cabMinhas);
      if (corpoAtiv) {
        // Ilegivel fica "": a decisao trata "" como atividade que nao conta.
        if (brutoRaiz(corpoAtiv, NULL, "lists", obj, sizeof obj))
          js_texto_raiz_em(obj, obj + strlen(obj), "updated_at", ativListas, sizeof ativListas);
        if (brutoRaiz(corpoAtiv, NULL, "watchlist", obj, sizeof obj))
          js_texto_raiz_em(obj, obj + strlen(obj), "updated_at", ativWatch, sizeof ativWatch);
        free(corpoAtiv);
      }
      pthread_mutex_lock(&trava);
      membroCap = membroVersao;
      lerRemotas();
      snprintf(dono, sizeof dono, "%s", t->arquivo);
      estadoLocal = remotoEstado;
      copiaDisponivel = nRemotas > 0;
      nCopia = 0;
      if (copiaLocal)
        for (int i = 0; i < nRemotas && nCopia < LST_MAX; i++) copiaLocal[nCopia++] = remotas[i];
      pthread_mutex_unlock(&trava);
      // Decisao PURA (trakt.h): completa diaria + o que a atividade mudou.
      trakt_biblioteca_decidir(&estadoLocal,
                               &(TraktBiblAtividade){ ativWatch, ativListas },
                               lst_hora_ms(), &plano);
      if (plano.listas) {
        corpo = rede_baixar_com("https://api.trakt.tv/users/me/lists", 15, cabMinhas);
        if (corpo && !respostaLista(corpo)) {
          free(corpo); corpo = NULL;   // nao-array nao e "lista vazia": e falha
        }
        if (corpo) {
          LstRemota *fusao = calloc(LST_MAX, sizeof *fusao);
          int nFusao = 0;
          if (fusao) {
            LstLista novo[LST_MAX];
            int nNovo = lerListasLocal(corpo + strspn(corpo, " \t\r\n"), novo, LST_MAX);
            // Array com objetos que nao viraram lista nao e "sem listas": e
            // falha de leitura (a copia guardada fica de pe, marcadores tambem).
            if (!nNovo && !corpoSoVazio(corpo)) itensOkLocal = 0;
            for (int i = 0; i < nNovo; i++) {
              int k;
              fusao[nFusao].lista = novo[i];
              fusao[nFusao].pendente = 1;   // ate provar que o retrato guardado vale
              for (k = 0; k < nCopia; k++)
                if (copiaLocal[k].lista.traktId == novo[i].traktId) break;
              // Na RENOVACAO COMPLETA o web le os itens sem copia anterior
              // (fetchTraktPersonalState(null)): nada e "intocado". Retrato
              // PENDENTE (renovacao anterior nao terminou) tambem nao se
              // reusa: nao se sabe o que o Trakt tem la dentro.
              if (!plano.completa && k < nCopia && !copiaLocal[k].pendente &&
                  trakt_lista_nao_mudada(novo[i].atualizadaEm,
                                         copiaLocal[k].lista.atualizadaEm, 1)) {
                // INTOCADA: definicao fresca, retrato de membros guardado.
                fusao[nFusao].nMembro = copiaLocal[k].nMembro;
                fusao[nFusao].incompleto = copiaLocal[k].incompleto;
                memcpy(fusao[nFusao].membro, copiaLocal[k].membro,
                       sizeof fusao[0].membro);
                fusao[nFusao].pendente = 0;
              } else {
                pendentes++;   // fase B baixa; o indice nao espera por isso
              }
              nFusao++;
            }
            nFusaoLocal = nFusao;
            fusaoLocal = fusao;
          } else itensOkLocal = 0;
        }
      }
    } else if (qual != PED_TRAKT_MINHAS && t->chave[0]) {
      const char *cab[] = { "trakt-api-version: 2", t->chave, NULL };
      if (termo[0])
        snprintf(url, sizeof url, "https://api.trakt.tv/search/list?query=%s&limit=%d", termo, LST_MAX);
      else snprintf(url, sizeof url, "https://api.trakt.tv/lists/trending?limit=%d", LST_MAX);
      corpo = rede_baixar_com(url, 15, cab);
    }
  }
  // FASE A: o INDICE vai para a tela antes de qualquer pagina de membros. O
  // web le a copia guardada enquanto a renovacao roda (getMembershipSnapshot
  // com wait=false); aqui a tela nem espera — "Carregando listas" acaba no
  // indice, os retratos das listas mudadas chegam na fase B.
  if (minhas && fusaoLocal && itensOkLocal && pendentes > 0) {
    int publicado = 0;
    if (perfis_sessao_travar(t->sessao)) {
      pthread_mutex_lock(&trava);
      if (t->geracao == geracao) fioVivo = 0;
      if (!resultadoVencido(t, credCap, membroCap) && !donoMudou(dono)) {
        nTabela = 0;
        for (int i = 0; i < nFusaoLocal && nTabela < LST_MAX; i++)
          tabela[nTabela++] = fusaoLocal[i].lista;
        aviso[0] = 0;
        // O RETRATO ANTIGO das listas que o Trakt tocou nao pode mais alimentar
        // o escolhedor: pendente na copia em memoria ate a fase B. O disco
        // continua com o ultimo estado bom — marcadores so avancam com tudo ok.
        for (int i = 0; i < nFusaoLocal; i++)
          if (fusaoLocal[i].pendente)
            for (int k = 0; k < nRemotas; k++)
              if (remotas[k].lista.traktId == fusaoLocal[i].lista.traktId) {
                remotas[k].pendente = 1;
                break;
              }
        fioVivo = 0;
        publicado = 1;
      }
      pthread_mutex_unlock(&trava);
      perfis_sessao_destravar();
    }
    if (publicado) {
      // FASE B: so agora os membros saem, em LST_MEMBRO_FIOS fios — um pedido
      // de pagina nunca prende o indice (e um Trakt lento nao segura a tela).
      int itensOk = baixarPendentes(cabMinhas, fusaoLocal, nFusaoLocal);
      if (perfis_sessao_travar(t->sessao)) {
        pthread_mutex_lock(&trava);
        // Sem `t->geracao == geracao` de proposito: a copia guardada e dado da
        // CONTA, nao da aba — outra aba na tela nao descarta a renovacao. O
        // que descarta: tentativa nova, credencial nova (logout, troca de
        // conta, 401 confirmado), escrita de membro no meio da leitura ou o
        // dono (conta + perfil) que mudou depois da leitura.
        if (t->tentativa == tentativaMinhas &&
            trakt_credencial_geracao() == credCap && membroVersao == membroCap &&
            !trakt_sessao_e_morta() && !donoMudou(dono)) {
          if (itensOk) {
            nRemotas = 0;
            for (int i = 0; i < nFusaoLocal && nRemotas < LST_MAX; i++) {
              fusaoLocal[i].pendente = 0;
              remotas[nRemotas++] = fusaoLocal[i];
            }
            trakt_biblioteca_aplicar(&estadoLocal,
                                     &(TraktBiblAtividade){ ativWatch, ativListas },
                                     lst_hora_ms(), plano.completa, 1);
            remotoEstado = estadoLocal;
            gravarRemotas();
          } else {
            snprintf(aviso, sizeof aviso,
                     "Sem resposta do Trakt agora: as listas podem estar desatualizadas");
          }
        }
        // VENCIDO (sessao/credencial/membro mudou): descarta calado. A checada
        // seguinte repete a leitura; nada do resultado antigo toca a copia.
        pthread_mutex_unlock(&trava);
        perfis_sessao_destravar();
      }
    }
    free(corpo); free(fusaoLocal); free(copiaLocal);
    memset(t, 0, sizeof *t); free(t);
    return NULL;
  }

  // Publicacao e troca de sessao se excluem; a rede nunca segura essa trava.
  if (perfis_sessao_travar(t->sessao)) {
    pthread_mutex_lock(&trava);
    if (t->geracao == geracao) fioVivo = 0;
    if (t->geracao == geracao &&
        (!minhas || (!resultadoVencido(t, credCap, membroCap) && !donoMudou(dono)))) {
      if (minhas) {
        long long agora = lst_hora_ms();
        if (plano.listas && corpo && fusaoLocal && itensOkLocal) {
          // LEITURA BOA: definicoes frescas + retratos (reusados ou baixados).
          // Lista apagada no Trakt sai; marcadores avancam; copia gravada.
          nTabela = 0;
          for (int i = 0; i < nFusaoLocal && nTabela < LST_MAX; i++)
            tabela[nTabela++] = fusaoLocal[i].lista;
          nRemotas = 0;
          for (int i = 0; i < nFusaoLocal && nRemotas < LST_MAX; i++)
            remotas[nRemotas++] = fusaoLocal[i];
          trakt_biblioteca_aplicar(&estadoLocal,
                                   &(TraktBiblAtividade){ ativWatch, ativListas },
                                   agora, plano.completa, 1);
          remotoEstado = estadoLocal;
          gravarRemotas();
        } else if (plano.listas && corpo && !itensOkLocal) {
          // ITENS FALHARAM: renovacao inteira falha (paridade do web) — copia
          // E marcadores de pe, tela segue com o que ja tinha.
          if (copiaDisponivel) publicarRemotas();
          snprintf(aviso, sizeof aviso,
                   "Sem resposta do Trakt agora: mostrando a cópia guardada");
        } else if (!plano.listas) {
          // ATIVIDADE PARADA: a copia guardada responde, zero releitura.
          publicarRemotas();
          trakt_biblioteca_aplicar(&estadoLocal,
                                   &(TraktBiblAtividade){ ativWatch, ativListas },
                                   agora, plano.completa, 1);
          remotoEstado = estadoLocal;
          gravarRemotas();   // so a hora da checada avancou
        } else if (copiaDisponivel) {
          // LEITURA FALHA: copia E marcadores ficam como estao (a proxima
          // checada repete o que faltou) e a tela nao fica vazia.
          publicarRemotas();
          snprintf(aviso, sizeof aviso,
                   "Sem resposta do Trakt agora: mostrando a cópia guardada");
        } else {
          snprintf(aviso, sizeof aviso,
                   "Não foi possível carregar suas listas do Trakt agora");
        }
        if (!nTabela && !copiaDisponivel && (!plano.listas || corpo))
          snprintf(aviso, sizeof aviso, "%s", t->aut[0]
            ? "Você ainda não criou listas no Trakt"
            : "Conecte sua conta do Trakt em Ajustes para ver suas listas");
      } else {
        nTabela = 0;
        if (corpo) lst_ler_trakt(corpo, 1);
        if (!nTabela) {
          if (qual == PED_TRAKT_MINHAS)
            snprintf(aviso, sizeof aviso,
                     "Conecte sua conta do Trakt em Ajustes para ver suas listas");
          else snprintf(aviso, sizeof aviso, "%s", t->chave[0]
              ? "Nenhuma lista pública para este termo" : "Este pacote não tem a chave do Trakt");
        }
      }
      fioVivo = 0;
    }
    pthread_mutex_unlock(&trava);
    perfis_sessao_destravar();
  }
  free(corpo); free(fusaoLocal); free(copiaLocal);
  memset(t, 0, sizeof *t); free(t);
  return NULL;
}

static void disparar(int qual) {
  pthread_t fio;
  ListaTarefa *t = calloc(1, sizeof *t);
  uint64_t sessao = perfis_sessao_geracao();
  if (!t || !perfis_sessao_travar(sessao)) { free(t); return; }
  t->qual = qual; t->sessao = sessao;
  // Capturar identidade e pedido ANTES de criar o fio. Um fio atrasado nao
  // pode ler as credenciais nem a geracao do pedido seguinte.
  if (qual == PED_TRAKT_MINHAS) {
    const char *cab[4];
    t->credencial = trakt_credencial_geracao();
    trakt_cabecalhos(cab, t->aut, sizeof t->aut, t->chave, sizeof t->chave);
  } else if (nuvem_trakt_cliente()[0]) {
    snprintf(t->chave, sizeof t->chave, "trakt-api-key: %s", nuvem_trakt_cliente());
  }
  pthread_mutex_lock(&trava);
  t->geracao = ++geracao;
  if (qual == PED_TRAKT_MINHAS) {
    t->tentativa = ++tentativaMinhas;
    snprintf(t->arquivo, sizeof t->arquivo, "%s", lst_arquivo_remota());
  }
  snprintf(t->termo, sizeof t->termo, "%s", termoBusca);
  nTabela = 0; aviso[0] = 0; fioVivo = 1;
  if (pthread_create(&fio, NULL, fioListas, t) != 0) {
    fioVivo = 0; memset(t, 0, sizeof *t); free(t);
  } else pthread_detach(fio);
  pthread_mutex_unlock(&trava);
  perfis_sessao_destravar();
}

void lst_pedir(int fonte) {
  pthread_mutex_lock(&trava);
  aviso[0] = 0; nTabela = 0; geracao++;
  pthread_mutex_unlock(&trava);
  if (fonte == LST_NUVIO)      { montarNuvio(); return; }
  if (fonte == LST_SIMKL)      { montarSimkl(); return; }
  disparar(PED_TRAKT_MINHAS);
}

void lst_buscar(const char *termo) {
  pthread_mutex_lock(&trava);
  snprintf(termoBusca, sizeof termoBusca, "%s", termo ? termo : "");
  pthread_mutex_unlock(&trava);
  disparar(PED_TRAKT_BUSCA);
}

void lst_pedir_fixadas(void) {
  pthread_mutex_lock(&trava);
  aviso[0] = 0; geracao++;
  pthread_mutex_unlock(&trava);
  montarFixadas();
}

int lst_carregando(void) {
  int v;
  pthread_mutex_lock(&trava); v = fioVivo; pthread_mutex_unlock(&trava);
  return v;
}
int lst_n(void) {
  int v;
  pthread_mutex_lock(&trava); v = nTabela; pthread_mutex_unlock(&trava);
  return v;
}
// COPIA, e nao ponteiro para a tabela: o fio de rede troca `tabela` inteira sob
// trava, e um ponteiro cru viveria ate o proximo lote chegar no meio de um
// quadro. O anel de quatro existe porque `lst_lista(0)` e `lst_lista(1)` na
// MESMA expressao sao normais em quem desenha e comparam duas listas — com um
// slot so, os dois ponteiros apontariam para a segunda. Nao e teoria: foi o que
// o teste apanhou. O valor vale ate a QUINTA chamada seguinte.
const LstLista *lst_lista(int i) {
  static LstLista anel[4];
  static int vez;
  const LstLista *r = NULL;
  pthread_mutex_lock(&trava);
  if (i >= 0 && i < nTabela) {
    anel[vez] = tabela[i];
    r = &anel[vez];
    vez = (vez + 1) & 3;
  }
  pthread_mutex_unlock(&trava);
  return r;
}
const char *lst_aviso(void) {
  static char copia[160];
  pthread_mutex_lock(&trava);
  snprintf(copia, sizeof copia, "%s", aviso);
  pthread_mutex_unlock(&trava);
  return copia;
}

#endif
// ------------------------------------------------------------ itens da lista

static pthread_mutex_t itTrava = PTHREAD_MUTEX_INITIALIZER;
static CatItem *itens;
static int      nItens, itFioVivo, itSimkl;
static unsigned itGeracao;
static int      itInjetado;   // so os testes (lst_teste_itens)
static char     itEstado[16], itMidia[8];

#ifndef LST_SO_ITENS
typedef struct {
  unsigned geracao;
  uint64_t sessao;
  char estado[16], midia[8], cid[200], nome[120], token[400];
} SimklTarefa;

static char *fioSimklBaixar(const char *caminho, const SimklTarefa *t,
                            const char *const *cab) {
  char url[500];
  snprintf(url, sizeof url,
           "https://api.simkl.com%s?client_id=%s&app-name=%s"
           "&app-version=1.0.1&extended=full",
           caminho, t->cid, t->nome);
  return rede_baixar_com(url, 20, cab);
}

static void *fioSimkl(void *u) {
  SimklTarefa *t = u;
  char url[40], aut[430];
  const char *cab[3];
  CatItem *lote = NULL;
  int n = 0, serie = !strcasecmp(t->midia, "TV");
  snprintf(url, sizeof url, "/sync/all-items/%s/%s", serie ? "shows" : "movies",
           t->estado);
  snprintf(aut, sizeof aut, "Authorization: Bearer %s", t->token);
  cab[0] = aut; cab[1] = "Accept: application/json"; cab[2] = NULL;
  // All-items returns a complete snapshot. Size storage from the response,
  // including anime's usual "show" envelope, rather than truncating at 120.
  for (int part = 0; part < (serie ? 2 : 1); part++) {
    if (part) snprintf(url, sizeof url, "/sync/all-items/anime/%s", t->estado);
    char *corpo = perfis_sessao_atual(t->sessao) ? fioSimklBaixar(url, t, cab) : NULL;
    if (!corpo) { free(lote); lote = NULL; n = 0; break; }
    int count = 0;
    static const char *keys[] = {"movies", "shows", "anime"};
    for (int k = serie ? 1 : 0; k < (serie ? 3 : 1); k++)
      for (const char *p = js_array(corpo, NULL, keys[k]); p && *p == '{'; p = js_prox(js_fim(p))) count++;
    CatItem *grown = count ? realloc(lote, sizeof *lote * (size_t)(n + count)) : lote;
    if (count && !grown) { free(corpo); free(lote); lote = NULL; n = 0; break; }
    lote = grown;
    if (count) n += lst_ler_simkl_itens(corpo, serie, lote + n, count);
    free(corpo);
  }
  // Enrichment may compact unsupported IDs. Enrich copies so metadata failure
  // cannot remove account entries or merge distinct Simkl titles by IMDb.
  CatItem *enriched = malloc(sizeof *enriched * 32);
  for (int i = 0; enriched && i < n && perfis_sessao_atual(t->sessao); i += 32) {
    int end = n - i < 32 ? n - i : 32, count = 0;
    for (int j = 0; j < end; j++)
      if (!strncmp(lote[i + j].imdb, "tt", 2)) enriched[count++] = lote[i + j];
    if (count) count = trakt_enfeitar_lote_sessao(enriched, count, t->sessao);
    for (int j = 0; j < end; j++)
      for (int k = 0; k < count; k++)
        if (!strcmp(lote[i + j].imdb, enriched[k].imdb)) { lote[i + j] = enriched[k]; break; }
  }
  free(enriched);
  if (perfis_sessao_travar(t->sessao)) {
    pthread_mutex_lock(&itTrava);
    if (t->geracao == itGeracao) {
      free(itens); itens = lote; lote = NULL;
      nItens = n; itFioVivo = 0;
    }
    pthread_mutex_unlock(&itTrava);
    perfis_sessao_destravar();
  }
  free(lote); memset(t, 0, sizeof *t); free(t);
  return NULL;
}
#endif

void lst_abrir(const LstLista *l, const char *midia) {
  ColSource s;
  if (!l || itInjetado) return;
  pthread_mutex_lock(&itTrava);
  nItens = 0; itGeracao++;
  itSimkl = (l->fonte == LST_SIMKL);
  snprintf(itEstado, sizeof itEstado, "%s", l->estado);
  snprintf(itMidia, sizeof itMidia, "%s", midia && midia[0] ? midia : l->midia);
  pthread_mutex_unlock(&itTrava);

  if (l->fonte == LST_SIMKL) {
#ifndef LST_SO_ITENS
    pthread_t fio;
    SimklTarefa *t = calloc(1, sizeof *t);
    uint64_t sessao = perfis_sessao_geracao();
    if (!t || !perfis_sessao_travar(sessao)) { free(t); return; }
    t->sessao = sessao;
    nuvem_url_escapar(nuvem_simkl_cliente(), t->cid, sizeof t->cid);
    nuvem_url_escapar(nuvem_simkl_app()[0] ? nuvem_simkl_app() : "nuvio",
                      t->nome, sizeof t->nome);
    snprintf(t->token, sizeof t->token, "%s", simklauth_token());
    pthread_mutex_lock(&itTrava);
    t->geracao = itGeracao;
    snprintf(t->estado, sizeof t->estado, "%s", itEstado);
    snprintf(t->midia, sizeof t->midia, "%s", itMidia);
    itFioVivo = 1;
    if (pthread_create(&fio, NULL, fioSimkl, t) != 0) {
      itFioVivo = 0; memset(t, 0, sizeof *t); free(t);
    } else pthread_detach(fio);
    pthread_mutex_unlock(&itTrava);
    perfis_sessao_destravar();
#endif
    return;
  }

  memset(&s, 0, sizeof s);
  if (l->fonte == LST_TRAKT) {
    snprintf(s.prov, sizeof s.prov, "trakt");
    s.traktLista = l->traktId;
    snprintf(s.title, sizeof s.title, "%s", l->titulo);
    snprintf(s.midia, sizeof s.midia, "%s", midia && midia[0] ? midia : l->midia);
    snprintf(s.ordenar, sizeof s.ordenar, "rank");
    snprintf(s.ordem, sizeof s.ordem, "asc");
    desc_vertudo_fonte(&s);
    return;
  }
  // NUVIO: a pasta ja tem as fontes dela. A primeira e a que a tela de colecao
  // (vertudo.c) tambem abriria — mesma regra, mesmo resultado.
  { int i;
    for (i = 0; i < col_n(); i++) {
      const ColFolder *f = col_folder(i);
      if (!f || strcmp(f->id, l->colId) || !f->nSources) continue;
      if (f->sources[0].prov[0]) desc_vertudo_fonte(&f->sources[0]);
      // Base vazia = nao coube no atalho da fonte (colecoes.c): a inteira esta
      // na tabela de addons.
      else desc_vertudo_filtro(f->sources[0].base[0] ? f->sources[0].base
                               : addons_base_por_id(f->sources[0].addonId), f->sources[0].type,
                               f->sources[0].catId, f->sources[0].genre);
      return;
    } }
}

// GANCHO DE TESTE/CAPTURA: poe `n` itens como se a lista aberta os tivesse
// baixado, e faz lst_abrir deixa-los em paz. Sem rede nenhuma lista tem item, e
// o resumo do menu de contexto (ctxmenu.c) so se julga com eles na tela.
void lst_teste_itens(const CatItem *v, int n) {
  CatItem *copy = n > 0 ? malloc(sizeof *copy * (size_t)n) : NULL;
  if (n > 0 && !copy) return;
  if (n > 0) memcpy(copy, v, sizeof *copy * (size_t)n);
  pthread_mutex_lock(&itTrava);
  free(itens); itens = copy;
  nItens = n; itSimkl = 1; itInjetado = n > 0; itGeracao++;
  pthread_mutex_unlock(&itTrava);
}

int lst_itens_n(void) {
  int v;
  pthread_mutex_lock(&itTrava);
  v = itSimkl ? nItens : -1;
  pthread_mutex_unlock(&itTrava);
  // #366: a Biblioteca mostra a lista recebida, nao a projecao da descoberta.
  return v >= 0 ? v : desc_vertudo_n_bruto();
}

int lst_item(int i, CatItem *dst) {
  int simkl, ok = 0;
  pthread_mutex_lock(&itTrava);
  simkl = itSimkl;
  if (simkl && dst && i >= 0 && i < nItens) { *dst = itens[i]; ok = 1; }
  pthread_mutex_unlock(&itTrava);
  if (simkl) return ok;
  return desc_vertudo_item_bruto(i, dst);
}

int lst_itens_carregando(void) {
  int v;
  pthread_mutex_lock(&itTrava);
  v = itSimkl ? itFioVivo : -1;
  pthread_mutex_unlock(&itTrava);
  return v >= 0 ? v : desc_vertudo_carregando();
}

void lst_itens_mais(void) {
  int simkl;
  pthread_mutex_lock(&itTrava);
  simkl = itSimkl;
  pthread_mutex_unlock(&itTrava);
  if (!simkl) desc_vertudo_mais();
}

#ifndef LST_SO_ITENS
void lst_abrir_sessao(void) {
  lst_esquecer();
  pthread_mutex_lock(&trava);
  termoBusca[0] = 0; fioVivo = 0;
  pthread_mutex_unlock(&trava);
  pthread_mutex_lock(&itTrava);
  free(itens); itens = NULL;
  itGeracao++; nItens = itFioVivo = itSimkl = itInjetado = 0;
  itEstado[0] = itMidia[0] = 0;
  pthread_mutex_unlock(&itTrava);
  lst_iniciar();
}

// ------------------------------------------------------ membro de listas ----
// ESCRITA SO DA DIFERENCA (T149 upstream, applyMembershipChanges). O usuario
// decide membros contra o retrato que a tela mostrou; outro aparelho pode ter
// mexido na copia guardada no meio — a conta continua sendo contra o retrato
// INICIAL, e nao contra a copia de agora, ou o app regravaria o que o usuario
// nao pediu.
//
// GUARDAS DE ESCRITA VENCIDA (upstream: traktMutationVersion + storeKey):
//  - a lista precisa existir na copia da CREDENCIAL ATUAL — escolhedor aberto
//    antes de desconectar/trocar conta nao escreve na conta nova;
//  - `inicial < 0` (retrato desconhecido ou incompleto) nao sai em pedido;
//  - credencial que muda NO MEIO dos POSTs para tudo na hora.
// A copia local reflete o que o Trakt aceitou (copiaMembroAjustar) e
// membroVersao sobe na entrada, para renovacao em voo se descartar.
static int lstListaAchar(long traktId) {
  for (int k = 0; k < nRemotas; k++)
    if (remotas[k].lista.traktId == traktId) return k;
  return -1;
}

// Chamado com as travas da sessao e das listas.
static void copiaMembroAjustar(long traktId, const char *imdb, int entrar) {
  int k = lstListaAchar(traktId);
  if (k >= 0 && !remotas[k].pendente && remotaLigacao == trakt_cache_marca()) {
    int pos = -1;
    for (int m = 0; m < remotas[k].nMembro; m++)
      if (!strcmp(remotas[k].membro[m], imdb)) { pos = m; break; }
    if (entrar && pos < 0 && strlen(imdb) < LST_MEMBRO_ID) {
      if (remotas[k].nMembro < LST_MEMBRO_MAX) {
        memcpy(remotas[k].membro[remotas[k].nMembro], imdb, strlen(imdb) + 1);
        remotas[k].nMembro++;
      } else remotas[k].incompleto = 1;   // teto cheio: deixa de ser completo
    } else if (!entrar && pos >= 0) {
      memmove(&remotas[k].membro[pos], &remotas[k].membro[pos + 1],
              sizeof remotas[k].membro[0] * (size_t)(remotas[k].nMembro - pos - 1));
      remotas[k].nMembro--;
      memset(remotas[k].membro[remotas[k].nMembro], 0, LST_MEMBRO_ID);
    }
    gravarRemotas();
  }
}

int lst_membro_aplicar_escopo(const char *imdb, const char *tipo, const LstMembro *v, int n,
                               uint64_t sessao, unsigned long long credCap) {
  const char *cab[4];
  char aut[200], chave[140], corpo[220], url[160], id[24];
  int i, pedidos = 0, diffs = 0;
  if (!imdb || strncmp(imdb, "tt", 2) || !imdb[2] ||
      imdb[2 + strspn(imdb + 2, "0123456789")] || !v || n < 1 ||
      !tipo || (strcmp(tipo, "movie") && strcmp(tipo, "series")) ||
      strlen(imdb) >= sizeof id) return -1;
  char dono[208];
  if (!perfis_sessao_atual(sessao) || trakt_credencial_geracao() != credCap) return -1;
  snprintf(id, sizeof id, "%s", imdb);
  if (!trakt_cabecalhos(cab, aut, sizeof aut, chave, sizeof chave)) return -1;
  if (trakt_sessao_e_morta()) return -1;
  pthread_mutex_lock(&trava);
  lerRemotas();
  snprintf(dono, sizeof dono, "%s", arquivoLido);
  membroVersao++;   // paridade do traktMutationVersion: renovacao em voo descarta
  pthread_mutex_unlock(&trava);
  const char *vetor = (tipo && !strcmp(tipo, "series")) ? "shows" : "movies";
  snprintf(corpo, sizeof corpo, "{\"%s\":[{\"ids\":{\"imdb\":\"%s\"}}]}", vetor, id);
  for (i = 0; i < n; i++) {
    int st = 0;
    char *r;
    if (v[i].traktId <= 0 || v[i].inicial == v[i].desejada) continue;
    if (v[i].inicial < 0) continue;          // retrato desconhecido: sem chute
    pthread_mutex_lock(&trava);
    int conhecida = !donoMudou(dono) && !strcmp(arquivoLido, dono) && lstListaAchar(v[i].traktId) >= 0;
    pthread_mutex_unlock(&trava);
    if (!conhecida) return -1;              // selecao vencida nao pode parecer salva
    // Outra tela pode ter chegado ao estado desejado desde que o seletor abriu.
    // Assim como o web, nao envie uma escrita redundante nesse caso.
    int antes = lst_membro_inicial(v[i].traktId, id);
    if (antes < 0) return -1;
    if (antes == !!v[i].desejada) continue;
    diffs++;
    // PARIDADE DO WEB (applyMembershipChangesInternal): ADD e POST /items,
    // REMOVE e POST /items/remove — nao existe "items/add" no Trakt.
    snprintf(url, sizeof url, "https://api.trakt.tv/users/me/lists/%ld/items%s",
             v[i].traktId, v[i].desejada ? "" : "/remove");
    if (!perfis_sessao_atual(sessao) || trakt_credencial_geracao() != credCap || trakt_sessao_e_morta()) return -1;
    r = rede_postar_st(url, 20, cab, corpo, &st);
    free(r);
    // A sessao ou o dono podem ter mudado enquanto o servidor respondia.
    if (!perfis_sessao_travar(sessao)) return -1;
    pthread_mutex_lock(&trava);
    int atual = !donoMudou(dono) && !strcmp(arquivoLido, dono) &&
                trakt_credencial_geracao() == credCap && !trakt_sessao_e_morta();
    if (atual && st >= 200 && st < 300) {
      pedidos++;
      copiaMembroAjustar(v[i].traktId, id, v[i].desejada);
    }
    pthread_mutex_unlock(&trava);
    perfis_sessao_destravar();
    // Como no await do web, qualquer falha interrompe os proximos pedidos e
    // avisa o chamador. O cache conserva apenas os POSTs ja confirmados.
    if (!atual || st < 200 || st >= 300) return -1;
  }
  if (diffs && !pedidos) return -1;   // havia diferenca e nada pôde sair
  return pedidos;
}

int lst_membro_aplicar(const char *imdb, const char *tipo, const LstMembro *v, int n) {
  uint64_t sessao = perfis_sessao_geracao();
  unsigned long long cred = trakt_credencial_geracao();
  return lst_membro_aplicar_escopo(imdb, tipo, v, n, sessao, cred);
}

// O RETRATO INICIAL que a copia guardada conhece. 1 = na lista; 0 = fora DE
// UM RETRATO COMPLETO; -1 = a copia nao sabe: lista ausente, retrato em
// renovacao (pendente) ou incompleto (o teto guardou menos do que o Trakt
// tem). A ausencia em retrato incompleto nunca e "fora da lista".
int lst_membro_inicial(long traktId, const char *imdb) {
  int r = -1;
  if (traktId <= 0 || !imdb || strncmp(imdb, "tt", 2)) return -1;
  pthread_mutex_lock(&trava);
  lerRemotas();
  int k = lstListaAchar(traktId);
  if (k >= 0 && !remotas[k].pendente) {
    r = 0;
    for (int m = 0; m < remotas[k].nMembro; m++)
      if (!strcmp(remotas[k].membro[m], imdb)) { r = 1; break; }
    if (r == 0 && remotas[k].incompleto) r = -1;
  }
  pthread_mutex_unlock(&trava);
  return r;
}

// O RETRATO desta lista ja e final na copia? 1 sim; 0 renovando agora (fase
// B); -1 lista que a copia nao conhece. O escolhedor espera 1 antes de
// oferecer escrita (upstream: getMembershipSnapshot espera a renovacao).
int lst_membro_pronto(long traktId) {
  int r = -1;
  if (traktId <= 0) return -1;
  pthread_mutex_lock(&trava);
  lerRemotas();
  int k = lstListaAchar(traktId);
  if (k >= 0) r = remotas[k].pendente ? 0 : 1;
  pthread_mutex_unlock(&trava);
  return r;
}

int lst_membros_copiar(const char *imdb, LstMembroRetrato *out, int max) {
  int n = 0;
  if (!imdb || strncmp(imdb, "tt", 2) || !imdb[2] ||
      imdb[2 + strspn(imdb + 2, "0123456789")] || !out || max < 0) return -1;
  pthread_mutex_lock(&trava);
  lerRemotas();
  for (int i = 0; i < nRemotas && n < max; i++) {
    int membro = -1;
    if (!remotas[i].pendente) {
      membro = 0;
      for (int j = 0; j < remotas[i].nMembro; j++)
        if (!strcmp(remotas[i].membro[j], imdb)) { membro = 1; break; }
      if (membro == 0 && remotas[i].incompleto) membro = -1;
    }
    out[n].lista = remotas[i].lista;
    out[n++].membro = membro;
  }
  pthread_mutex_unlock(&trava);
  return n;
}
#endif
