// Rota oficial `plugins` (checkpoint 29). Ver pluginsrota.h.
// A vista segue pluginsScreen.js: aviso de runtime, adicionar repositorio,
// os dois cartoes globais, Repositorios (N) com cartoes por repositorio e
// os provedores do repositorio expandido. O grafo de foco achata os botoes
// de acao do cartao do repositorio em Left/Right sobre o cabecalho (o mesmo
// padrao de acoes de cartao do colecoesui.c), porque o controle nativo e
// uma lista de paradas, nao botoes 2D. O teste por provedor (29) roda UM
// scraper via plugins_testar_scraper (TMDB 603, diagnostico do resultado);
// o diagnostico de linha segue mostrando os dados locais do manifesto.
#ifdef NV_TPK_NUVIO_HOME
#include "pluginsrota.h"
#include "plugins.h"
#include "teclado.h"
#include "registro.h"
#include "idioma.h"
#include "gfx.h"
#include "text.h"
#include "layout.h"
#include <string.h>
#include <stdio.h>
#include <strings.h>
#include <stdlib.h>
#include <pthread.h>
#include <stdatomic.h>

#define PR_X       96.0f
#define PR_W       (NV_TELA_W - 192.0f)
#define PR_TOPO    168.0f
#define PR_CARD    .133f
#define PR_FOCO    .188f
#define PR_FUNDO   .051f
#define PR_ALT_ADD 150.0f
#define PR_ALT_TOG 118.0f
#define PR_ALT_REPO 156.0f
#define PR_ALT_PROV 112.0f
#define PR_ALT_DIAG 118.0f

enum { PR_ACAO_ABRIR = 0, PR_ACAO_TODOS, PR_ACAO_ATUALIZAR, PR_ACAO_REMOVER, PR_ACAO_N };
// Acoes da linha do provedor: toggle (padrao), diagnostico do manifesto,
// teste e — so com resultado em cena — o diagnostico do teste. A ordem
// mantem o Diagnostico a um Right do toggle, como a rota sempre foi.
enum { PR_P_ACAO_TOGGLE = 0, PR_P_ACAO_DIAG, PR_P_ACAO_TESTE, PR_P_ACAO_TESTEDIAG, PR_P_ACAO_N };

static int aberto, sair, foco, expandido, acaoRepo, acaoProv;
static int confirmando;          // 0 = nao; senao repo+1 aguardando confirmacao
static int confirmarFoco;        // 0 = Nao (padrao oficial), 1 = Sim
static int diagRepo, diagProv;   // provedor com diagnostico aberto (-1 = nenhum)
// Teste por provedor (29): o resultado em cena pertence a UM provedor
// (testeRepo/testeProv, -1 = nenhum — o mount oficial limpa o testResult) e
// o diagnostico dele abre/recolhe como o toggle oficial sob a linha.
static PlugTeste testeAtual;
static int testeRepo = -1, testeProv = -1, testeDiagAberto;
static int testeRodando, testeAlvoRepo = -1, testeAlvoProv = -1;
static _Atomic unsigned testeGeracao;
static _Atomic int resultadoTeste;   // 0 = nada; senao estado+10 do PlugTeste
static PlugTeste testeCaixa;
static pthread_mutex_t testeTrava = PTHREAD_MUTEX_INITIALIZER;
static pthread_t fioTesteT;
static char status[192];
static int statusClasse;         // 0 neutro, 1 sucesso, 2 erro (pluginsScreen.js)
static float statusTtl;
static char rascunho[600];
static int pediuRelogio, estavaAtualizando;
static float rolagem;

static const char *ALFA_URL_PR =
  "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789:/.-_?=&%#+~@";

static void definirStatus(const char *msg, int classe) {
  snprintf(status, sizeof status, "%s", msg ? msg : "");
  statusClasse = classe;
  statusTtl = classe == 1 ? 3.0f : classe == 2 ? 5.0f : 0.0f;  // setStatus oficial
}

int pluginsrota_runtime(void) { return plugins_disponivel() ? 0 : 2; }

// strcasestr e extensao GNU que a toolchain webOS/Tizen nao declara (app.c:3137).
static int contemSemCaixa(const char *s, const char *busca) {
  size_t n = strlen(busca), i;
  if (!s || !*s || !n) return 0;
  for (; *s; s++) {
    for (i = 0; i < n && s[i]; i++) {
      char a = s[i], b = busca[i];
      if (a >= 'a' && a <= 'z') a = (char)(a - 'a' + 'A');
      if (b >= 'a' && b <= 'z') b = (char)(b - 'a' + 'A');
      if (a != b) break;
    }
    if (i == n) return 1;
  }
  return 0;
}

const char *pluginsrota_tipo_repo(const char *tipo) {
  if (!tipo || !*tipo || !strcasecmp(tipo, "NUVIO_JS") || !strcasecmp(tipo, "JS"))
    return i18n("Nuvio JS · executável");
  if (contemSemCaixa(tipo, "DEX")) return i18n("CloudStream DEX · apenas metadados");
  if (contemSemCaixa(tipo, "LEGAC") || contemSemCaixa(tipo, "URL"))
    return i18n("Modelo de URL legado · apenas preservado");
  return i18n("Tipo desconhecido · desativado");
}

static int provedoresDoRepo(int repo) {
  int n = plugins_repo_scrapers(repo, NULL);
  return n > 0 ? n : 0;
}

// O resultado do teste em cena pertence a este provedor?
static int testeVisivel(int repo, int prov) {
  return testeRepo == repo && testeProv == prov;
}
// testable oficial (methods-02): executavel, ligado, codigo disponivel e
// ninguem testando agora. O codigo em si o backend resolve ao rodar.
static int testePermitido(int repo, int prov) {
  PlugScraper sc;
  if (testeRodando || !plugins_disponivel()) return 0;
  if (!plugins_scraper(repo, prov, &sc) || !sc.ativo) return 0;
  return plugins_repo_estado(repo) == 1;
}
// Quantas acoes a linha do provedor cicla hoje (o diagnostico do teste so
// existe com um resultado em cena para ele).
static int acaoProvMax(int repo, int prov) {
  // Contagem de acoes (maior indice + 1): sem resultado sao toggle,
  // diagnostico e teste; com resultado em cena entra o diagnostico dele.
  return (testeVisivel(repo, prov) && testeAtual.nPassos > 0)
           ? PR_P_ACAO_N : PR_P_ACAO_TESTEDIAG;
}
static float testePainelH(void) {
  int linhas = testeAtual.n > 0
                 ? (testeAtual.n > PLUG_TESTE_LINHAS ? PLUG_TESTE_LINHAS : testeAtual.n)
                 : 1;
  float h = 34.0f + (float)linhas * 32.0f
          + (testeAtual.n > PLUG_TESTE_LINHAS ? 32.0f : 0.0f);
  if (testeAtual.nPassos > 0) {
    h += 36.0f;
    if (testeDiagAberto) h += (float)testeAtual.nPassos * 26.0f + 8.0f;
  }
  return h + 12.0f;
}

// Descreve a parada `stop`: tipo 0 add, 1 global, 2 agrupar, 3 repo, 4 provedor.
static void paradaInfo(int stop, int *tipo, int *repo, int *prov) {
  int i, n;
  *repo = -1; *prov = -1;
  if (stop < 3) { *tipo = stop; return; }
  stop -= 3;
  n = plugins_n_repos();
  for (i = 0; i < n; i++) {
    if (stop == 0) { *tipo = 3; *repo = i; return; }
    stop--;
    if (expandido == i) {
      int m = provedoresDoRepo(i);
      if (stop < m) { *tipo = 4; *repo = i; *prov = stop; return; }
      stop -= m;
    }
  }
  *tipo = -1;
}

int pluginsrota_paradas(void) {
  int i, n = plugins_disponivel() ? 3 : 1;
  if (!plugins_disponivel()) return 1;
  for (i = 0; i < plugins_n_repos(); i++) {
    n += 1;
    if (expandido == i) n += provedoresDoRepo(i);
  }
  return n;
}

int pluginsrota_foco(void) { return foco; }
int pluginsrota_expandido(void) { return expandido; }
int pluginsrota_acao(void) { return acaoRepo; }
int pluginsrota_confirmando(void) { return confirmando != 0; }
int pluginsrota_confirmar_foco(void) { return confirmarFoco; }
int pluginsrota_diag_foco(void) {
  int tipo, repo, prov;
  paradaInfo(foco, &tipo, &repo, &prov);
  return tipo == 4 && diagRepo == repo && diagProv == prov;
}
int pluginsrota_teste_rodando(void) { return testeRodando; }
int pluginsrota_teste_diag_foco(void) {
  int tipo, repo, prov;
  paradaInfo(foco, &tipo, &repo, &prov);
  return tipo == 4 && testeVisivel(repo, prov) && testeDiagAberto;
}
int pluginsrota_teste_estado(void) {
  int tipo, repo, prov;
  paradaInfo(foco, &tipo, &repo, &prov);
  return (tipo == 4 && testeVisivel(repo, prov)) ? testeAtual.estado : -99;
}
const char *pluginsrota_status(void) { return status; }
int pluginsrota_status_classe(void) { return statusClasse; }
int pluginsrota_pediu_relogio(void) { int v = pediuRelogio; pediuRelogio = 0; return v; }

// Y/altura da parada no desenho (mesmas constantes do desenhar, para a
// rolagem manter a parada focada visivel como no colecoesui).
static void paradaLayout(int stop, float *yy, float *hh) {
  int tipo, repo, prov, i;
  float y = PR_TOPO;
  *yy = y; *hh = PR_ALT_ADD;
  if (pluginsrota_runtime() == 2) y += 132.0f;
  if (!plugins_disponivel()) { *yy = y; *hh = 132.0f; return; }
  paradaInfo(stop, &tipo, &repo, &prov);
  if (tipo == 0) { *yy = y; *hh = PR_ALT_ADD; return; }
  y += PR_ALT_ADD + 20.0f;
  if (tipo == 1) { *yy = y; *hh = PR_ALT_TOG; return; }
  y += PR_ALT_TOG + 20.0f;
  if (tipo == 2) { *yy = y; *hh = PR_ALT_TOG; return; }
  y += PR_ALT_TOG + 44.0f;   // titulo "Repositorios (N)"
  if (!plugins_n_repos()) y += 104.0f;
  for (i = 0; i < plugins_n_repos(); i++) {
    if (i == repo && tipo == 3) { *yy = y; *hh = PR_ALT_REPO; return; }
    y += PR_ALT_REPO + 16.0f;
    if (expandido == i) {
      if (i == repo && tipo == 4) {
        y += prov * (PR_ALT_PROV + 12.0f);
        *yy = y;
        *hh = PR_ALT_PROV + (diagRepo == i && diagProv == prov ? PR_ALT_DIAG : 0.0f)
                          + (testeVisivel(i, prov) ? testePainelH() : 0.0f);
        return;
      }
      y += provedoresDoRepo(i) * (PR_ALT_PROV + 12.0f);
    }
  }
  *yy = y; *hh = PR_ALT_REPO;
}

static void manterVisivel(void) {
  float y, h, base = PR_TOPO, fim = NV_TELA_H - 48.0f;
  paradaLayout(foco, &y, &h);
  if (y - rolagem < base) rolagem = y - base;
  else if (y + h - rolagem > fim) rolagem = y + h - fim;
  if (rolagem < 0) rolagem = 0;
}

static void limitarFoco(void) {
  int n = pluginsrota_paradas();
  if (foco >= n) foco = n - 1;
  if (foco < 0) foco = 0;
  if (expandido >= plugins_n_repos()) { expandido = -1; diagRepo = -1; }
  if (confirmando && confirmando - 1 >= plugins_n_repos()) confirmando = 0;
}

static void alternarTodos(int repo) {
  int lig = 0, tot = provedoresDoRepo(repo), j, alvo;
  plugins_repo_scrapers(repo, &lig);
  alvo = lig < tot ? 1 : 0;
  for (j = 0; j < tot; j++) {
    PlugScraper sc;
    if (plugins_scraper(repo, j, &sc) && sc.ativo != alvo)
      plugins_alternar_scraper(repo, j);
  }
}

static void abrirTecladoAdd(void) {
  if (plugins_atualizando()) return;
  teclado_contexto("Plugins");
  teclado_abrir_com(i18n("Adicionar repositório"), i18n("URL ou código curto"),
                    TECLADO_LONGO, ALFA_URL_PR, rascunho);
  teclado_tipo(TECLADO_TIPO_TEXTO);
}

typedef struct { unsigned geracao; char id[64]; } TesteTarefa;
static void *fioTestar(void *u) {
  TesteTarefa *t = u;
  PlugTeste r;
  plugins_testar_scraper(t->id, &r);
  if (t->geracao == atomic_load(&testeGeracao)) {
    pthread_mutex_lock(&testeTrava);
    testeCaixa = r;
    pthread_mutex_unlock(&testeTrava);
    atomic_store(&resultadoTeste, r.estado + 10);
  }
  free(t);
  return NULL;
}
// testScraper oficial (methods-04): enquanto roda, o status e o rotulo do
// botao e nada mais e editavel; a resposta chega pelo resultadoTeste, que o
// atualizar consome no fio do desenho (a geracao separa a visita antiga).
static void lancarTeste(int repo, int prov) {
  PlugScraper sc;
  TesteTarefa *t;
  if (!testePermitido(repo, prov)) {
    definirStatus(i18n("Teste indisponível para este provedor"), 2);
    return;
  }
  if (!plugins_scraper(repo, prov, &sc)) return;
  t = malloc(sizeof *t);
  if (!t) return;
  t->geracao = atomic_load(&testeGeracao);
  snprintf(t->id, sizeof t->id, "%s", sc.id);
  testeAlvoRepo = repo;
  testeAlvoProv = prov;
  testeRodando = 1;
  testeRepo = -1;
  testeProv = -1;
  testeDiagAberto = 0;
  memset(&testeAtual, 0, sizeof testeAtual);
  definirStatus(i18n("Test"), 0);
  atomic_store(&resultadoTeste, 0);
  if (pthread_create(&fioTesteT, NULL, fioTestar, t) != 0) {
    free(t);
    testeRodando = 0;
  } else pthread_detach(fioTesteT);
}

static void executarOk(void) {
  int tipo, repo, prov;
  if (!plugins_disponivel()) return;
  if (testeRodando) return;   // busy oficial: nenhuma acao enquanto testa
  paradaInfo(foco, &tipo, &repo, &prov);
  if (tipo == 0) { abrirTecladoAdd(); return; }
  if (tipo == 1) { plugins_definir_ligado(!plugins_ligado()); return; }
  if (tipo == 2) { plugins_definir_agrupar(!plugins_agrupar()); return; }
  if (tipo == 3) {
    if (acaoRepo == PR_ACAO_ABRIR) {
      expandido = expandido == repo ? -1 : repo;
      diagRepo = -1;
    } else if (acaoRepo == PR_ACAO_TODOS) {
      alternarTodos(repo);
    } else if (acaoRepo == PR_ACAO_ATUALIZAR) {
      definirStatus(i18n("Atualizando…"), 0);
      plugins_atualizar();
    } else if (acaoRepo == PR_ACAO_REMOVER) {
      confirmando = repo + 1;
      confirmarFoco = 0;   // o dialog oficial foca "Nao" primeiro
    }
    acaoRepo = PR_ACAO_ABRIR;
    return;
  }
  if (tipo == 4) {
    if (acaoProv == PR_P_ACAO_DIAG) {
      if (diagRepo == repo && diagProv == prov) { diagRepo = -1; }
      else { diagRepo = repo; diagProv = prov; }
    } else if (acaoProv == PR_P_ACAO_TESTE) {
      lancarTeste(repo, prov);
    } else if (acaoProv == PR_P_ACAO_TESTEDIAG) {
      if (testeVisivel(repo, prov)) testeDiagAberto = !testeDiagAberto;
    } else {
      plugins_alternar_scraper(repo, prov);
    }
    acaoProv = PR_P_ACAO_TOGGLE;
  }
}

int pluginsrota_abrir(void) {
  aberto = 1; sair = 0; foco = 0;   // foco inicial: o botao Adicionar (methods-01)
  expandido = -1; acaoRepo = PR_ACAO_ABRIR; acaoProv = PR_P_ACAO_TOGGLE;
  confirmando = 0; confirmarFoco = 0; diagRepo = -1; diagProv = -1;
  // mount oficial: testResult limpo e a visita antiga nao responde mais
  testeRodando = 0; testeRepo = -1; testeProv = -1; testeDiagAberto = 0;
  memset(&testeAtual, 0, sizeof testeAtual);
  atomic_fetch_add(&testeGeracao, 1);
  atomic_store(&resultadoTeste, 0);
  status[0] = 0; statusClasse = 0; statusTtl = 0;
  pediuRelogio = 0; estavaAtualizando = 0; rolagem = 0;
  if (plugins_disponivel()) plugins_atualizar();
  limitarFoco();
  manterVisivel();
  return aberto;
}

int pluginsrota_quer_sair(void) { int v = sair; sair = 0; return v; }

void pluginsrota_evento(const SDL_Event *e) {
  int tipo, repo, prov, n;
  pediuRelogio = 0;
  if (!aberto || e->type != SDL_KEYDOWN) return;
  if (teclado_aberto()) { teclado_evento(e); return; }
  limitarFoco();
  if (confirmando) {
    switch (e->key.keysym.sym) {
      case SDLK_AC_BACK: case SDLK_ESCAPE: case SDLK_BACKSPACE:
        confirmando = 0; break;
      case SDLK_LEFT: case SDLK_UP:
        confirmarFoco = 0; break;
      case SDLK_RIGHT: case SDLK_DOWN:
        confirmarFoco = 1; break;
      case SDLK_RETURN: case SDLK_KP_ENTER: {
        int r = confirmando - 1;
        confirmando = 0;
        if (confirmarFoco == 1 && plugins_remover_repo(r)) {
          definirStatus(i18n("Repositório removido"), 1);
          if (expandido == r) expandido = -1;
          limitarFoco();
        }
        break;
      }
      default: break;
    }
    return;
  }
  n = pluginsrota_paradas();
  switch (e->key.keysym.sym) {
    case SDLK_UP:
      if (foco > 0) { foco--; acaoRepo = PR_ACAO_ABRIR; acaoProv = PR_P_ACAO_TOGGLE; }
      else pediuRelogio = 1;
      break;
    case SDLK_DOWN:
      if (foco + 1 < n) { foco++; acaoRepo = PR_ACAO_ABRIR; acaoProv = PR_P_ACAO_TOGGLE; }
      break;
    case SDLK_LEFT:
      paradaInfo(foco, &tipo, &repo, &prov);
      if (tipo == 3 && acaoRepo > PR_ACAO_ABRIR) acaoRepo--;
      else if (tipo == 4 && acaoProv > PR_P_ACAO_TOGGLE) acaoProv--;
      break;
    case SDLK_RIGHT:
      paradaInfo(foco, &tipo, &repo, &prov);
      if (tipo == 3 && acaoRepo < PR_ACAO_N - 1) acaoRepo++;
      else if (tipo == 4 && acaoProv < acaoProvMax(repo, prov) - 1) acaoProv++;
      break;
    case SDLK_RETURN: case SDLK_KP_ENTER:
      if (!e->key.repeat) executarOk();
      break;
    case SDLK_AC_BACK: case SDLK_ESCAPE: case SDLK_BACKSPACE:
      sair = 1; break;
    default: break;
  }
  limitarFoco();
  manterVisivel();
}

void pluginsrota_atualizar(float dt, Uint32 agora) {
  int rodando = plugins_disponivel() && plugins_atualizando();
  if (teclado_aberto()) teclado_atualizar(dt, agora);
  if (teclado_resultado() == TECLADO_PRONTO) {
    int r;
    snprintf(rascunho, sizeof rascunho, "%s", teclado_texto());
    r = plugins_adicionar_repo(teclado_texto());
    if (r == 1) {
      definirStatus(i18n("Repositório adicionado"), 1);
      registro_aviso_legal();
    } else if (r == -1) definirStatus(i18n("já está na conta"), 2);
    else if (r == -2) definirStatus(i18n("Lista cheia (24 repositórios)"), 2);
    else definirStatus(i18n("Por favor, insira uma URL válida"), 2);
  }
  { int rt = atomic_load(&resultadoTeste);
    if (rt) {
      atomic_store(&resultadoTeste, 0);
      if (rt - 10 == -2) {
        testeRodando = 0;   // cancelado na troca: descarta em silencio
      } else if (testeRodando) {
        PlugTeste r;
        pthread_mutex_lock(&testeTrava);
        r = testeCaixa;
        pthread_mutex_unlock(&testeTrava);
        testeRodando = 0;
        if (r.estado == -1) {
          char buf[224];
          snprintf(buf, sizeof buf, "%s: %s", i18n("Test failed"),
                   r.nPassos > 0 ? r.passos[0] : "");
          definirStatus(buf, 2);
        } else {
          char buf[128];
          testeAtual = r;
          testeRepo = testeAlvoRepo;
          testeProv = testeAlvoProv;
          testeDiagAberto = 0;
          if (r.n > 0) {
            snprintf(buf, sizeof buf, i18n("Resultados do teste (%d fluxos)"), r.n);
            definirStatus(buf, 1);
          } else {
            definirStatus(i18n("Nenhum resultado encontrado"), 0);
          }
        }
      }
    } }
  if (estavaAtualizando && !rodando && statusClasse == 0 && status[0])
    definirStatus(i18n("Repositório atualizado"), 1);
  estavaAtualizando = rodando;
  if (statusTtl > 0) {
    statusTtl -= dt;
    if (statusTtl <= 0) { status[0] = 0; statusClasse = 0; }
  }
  limitarFoco();
}

static void cartao(float y, float h, int focado) {
  float bg = focado ? PR_FOCO : PR_CARD;
  gfx_cor((GfxRect){ PR_X, y, PR_W, h }, 24.0f / (h > 1 ? h : 1), bg, bg, bg, 1);
  if (focado) gfx_anel((GfxRect){ PR_X, y, PR_W, h }, 24.0f / (h > 1 ? h : 1), 2, 1, 1, 1, 1);
}

// Toggle oficial: 104x64, thumb 40, checked translateX(40) (components-26/27).
static void alternador(float x, float y, int ligado) {
  float bg = ligado ? .35f : .25f;
  gfx_cor((GfxRect){ x, y, 104, 64 }, 0.5f, bg, bg, bg, 1);
  gfx_cor((GfxRect){ x + 12 + (ligado ? 40 : 0), y + 12, 40, 40 }, 0.5f,
          ligado ? 1 : .7f, ligado ? 1 : .7f, ligado ? 1 : .7f, 1);
}

static const char *rotuloAcaoRepo(int repo) {
  int lig = 0, tot = provedoresDoRepo(repo);
  plugins_repo_scrapers(repo, &lig);
  switch (acaoRepo) {
    case PR_ACAO_TODOS: return lig < tot ? i18n("Ativar tudo") : i18n("Desativar tudo");
    case PR_ACAO_ATUALIZAR: return i18n("Atualizar repositório");
    case PR_ACAO_REMOVER: return i18n("Remover repositório");
    default: return expandido == repo ? i18n("Fechar provedores") : i18n("Ver provedores");
  }
}

static void desenharConfirmacao(void) {
  /* Official plugins confirm (pluginsScreen.js:313-322,
     components-27.css:287-330, components-26.css:171-176,396-407,
     base.css vars): backdrop rgba(0,0,0,.72); dialog width min(100%,720)
     pad 30, radius 24, 1px --border-color (#333) on --card-bg (#222 =
     PR_CARD); h2 30px/1.2 (TXT_V2_GRUPO 29 bold is the nearest native
     style); p 18px/1.45 --text-secondary (TXT_V2_18, 179) with 14px top
     margin; actions right-aligned, gap 12, 26px top margin; buttons
     .plugins-action min-h 88 pad 0 24 radius 24 font 28 (TXT_V2_28),
     unfocused bg --bg-color (#0d0d0d = PR_FUNDO) 1px #333 border and
     #b3b3b3 text, focused --focus-bg (#303030 = PR_FOCO) with the white
     2px focus ring (components-27.css:270-275). Initial focus is "Nao"
     (pluginsScreen.js focusKey repo-delete:no). */
  float pad = 30.0f, w = 720.0f, bh = 88.0f, gap = 12.0f;
  TxtLinha tit = txt_linha(TXT_V2_GRUPO, i18n("Excluir o repositório?"), 255, 255, 255, 255);
  float msgH = txt_bloco(TXT_V2_18, i18n("Tem certeza de que deseja excluir?"),
                         179, 179, 179, -4000, -4000, w - 2.0f * pad, 26.0f, 0.0f, 0);
  float h = pad + (float)tit.h + 14.0f + msgH + 26.0f + bh + pad;
  float x = (NV_TELA_W - w) * .5f, y = (NV_TELA_H - h) * .5f;
  gfx_cor((GfxRect){ 0, 0, NV_TELA_W, NV_TELA_H }, 0, 0, 0, 0, .72f);
  gfx_cor((GfxRect){ x, y, w, h }, 24.0f / h, PR_CARD, PR_CARD, PR_CARD, 1);
  gfx_anel((GfxRect){ x, y, w, h }, 24.0f / h, 1, .20f, .20f, .20f, 1);
  txt_desenhar_alpha(tit, x + pad, y + pad, 1);
  txt_bloco(TXT_V2_18, i18n("Tem certeza de que deseja excluir?"), 179, 179, 179,
            x + pad, y + pad + (float)tit.h + 14.0f, w - 2.0f * pad, 26.0f, 1, 0);
  {
    int i;
    const char *rot[2];
    float bw[2], bx;
    rot[0] = i18n("Não"); rot[1] = i18n("Sim");
    for (i = 0; i < 2; i++) {
      TxtLinha t = txt_linha(TXT_V2_28, rot[i], 255, 255, 255, 255);
      bw[i] = (float)t.w + 48.0f;   /* padding 0 24px */
    }
    bx = x + w - pad - bw[0] - gap - bw[1];   /* actions: justify-content flex-end */
    for (i = 0; i < 2; i++) {
      float foc = (confirmarFoco == i);
      float bg = foc ? PR_FOCO : PR_FUNDO;
      GfxRect b = { bx, y + h - pad - bh, bw[i], bh };
      gfx_cor(b, 24.0f / bh, bg, bg, bg, 1);
      if (foc) gfx_anel(b, 24.0f / bh, 2, 1, 1, 1, 1);
      else gfx_anel(b, 24.0f / bh, 1, .20f, .20f, .20f, 1);
      { int fg = foc ? 255 : 179;
        TxtLinha t = txt_linha(TXT_V2_28, rot[i], fg, fg, fg, 255);
        txt_desenhar_alpha(t, bx + (bw[i] - (float)t.w) * .5f,
                           b.y + (bh - (float)t.h) * .5f, 1); }
      bx += bw[i] + gap;
    }
  }
}

void pluginsrota_desenhar(Uint32 agora) {
  float y = PR_TOPO - rolagem, x = PR_X, w = PR_W;
  int i, nr, focTipo, focRepo, focProv;
  limitarFoco();
  paradaInfo(foco, &focTipo, &focRepo, &focProv);
  gfx_cor((GfxRect){ 0, 0, NV_TELA_W, NV_TELA_H }, 0, PR_FUNDO, PR_FUNDO, PR_FUNDO, 1);
  { TxtLinha t = txt_linha(TXT_V2_TIT, i18n("Plugins"), 255, 255, 255, 255);
    txt_desenhar_alpha(t, x, 56, 1); }
  { TxtLinha t = txt_linha(TXT_V2_24, i18n("Gerencie buscadores (scrapers) e provedores locais"), 179, 179, 179, 255);
    txt_desenhar_alpha(t, x, 124, 1); }
  gfx_recorte(x, PR_TOPO, w, NV_TELA_H - 48 - PR_TOPO);
  if (pluginsrota_runtime() == 2) {
    cartao(y, 120, 0);
    { TxtLinha t = txt_linha(TXT_V2_ROT, i18n("Runtime de plugins da TV"), 255, 255, 255, 255);
      txt_desenhar_alpha(t, x + 32, y + 16, 1); }
    txt_bloco(TXT_V2_24, i18n("A execução não está disponível neste runtime da TV"),
              255, 200, 140, x + 32, y + 60, w - 64, 30, 1, 0);
    y += 132;
  }
  if (!plugins_disponivel()) {
    gfx_sem_recorte();
    if (status[0]) { TxtLinha t = txt_linha(TXT_V2_24, status, 179, 179, 179, 255);
      txt_desenhar_alpha(t, x, NV_TELA_H - 90, 1); }
    if (teclado_aberto()) teclado_desenhar(agora);
    return;
  }
  // Adicionar repositorio: input (rascunho) + botao; o teclado e o IME da TV.
  cartao(y, PR_ALT_ADD, focTipo == 0);
  { TxtLinha t = txt_linha(TXT_V2_ROT, i18n("Adicionar repositório"), 255, 255, 255, 255);
    txt_desenhar_alpha(t, x + 32, y + 16, 1); }
  {
    float iy = y + 62, iw = w - 64 - 240;
    gfx_cor((GfxRect){ x + 32, iy, iw, 64 }, 16.0f / 64, .09f, .09f, .09f, 1);
    { TxtLinha t = txt_linha(TXT_V2_24, rascunho[0] ? rascunho : i18n("URL ou código curto"),
                             179, 179, 179, 255);
      txt_desenhar_alpha(t, x + 52, iy + 18, 1); }
    gfx_cor((GfxRect){ x + 32 + iw + 24, iy, 216, 64 }, 16.0f / 64,
            focTipo == 0 ? .30f : PR_CARD, focTipo == 0 ? .30f : PR_CARD,
            focTipo == 0 ? .30f : PR_CARD, 1);
    { TxtLinha t = txt_linha(TXT_V2_ROT, plugins_atualizando() ? i18n("Atualizando…") : i18n("Adicionar"),
                             255, 255, 255, 255);
      txt_desenhar_alpha(t, x + 32 + iw + 44, iy + 16, 1); }
  }
  y += PR_ALT_ADD + 20;
  // Cartao global.
  cartao(y, PR_ALT_TOG, focTipo == 1);
  { TxtLinha t = txt_linha(TXT_V2_ROT, i18n("Ativar provedores de plugin globalmente"), 255, 255, 255, 255);
    txt_desenhar_alpha(t, x + 32, y + 14, 1); }
  { TxtLinha t = txt_linha(TXT_V2_24, i18n("Utilizar provedores de plugin durante a busca de fontes de reprodução."), 179, 179, 179, 255);
    txt_desenhar_alpha(t, x + 32, y + 58, 1); }
  alternador(x + w - 136, y + 27, plugins_ligado());
  y += PR_ALT_TOG + 20;
  // Cartao agrupar.
  cartao(y, PR_ALT_TOG, focTipo == 2);
  { TxtLinha t = txt_linha(TXT_V2_ROT, i18n("Agrupar provedores por repositório"), 255, 255, 255, 255);
    txt_desenhar_alpha(t, x + 32, y + 14, 1); }
  { TxtLinha t = txt_linha(TXT_V2_24, i18n("Na lista de fontes, exibir um provedor por repositório em vez de um por fonte individual."), 179, 179, 179, 255);
    txt_desenhar_alpha(t, x + 32, y + 58, 1); }
  alternador(x + w - 136, y + 27, plugins_agrupar());
  y += PR_ALT_TOG + 44;
  nr = plugins_n_repos();
  { char cab[80];
    TxtLinha t;
    snprintf(cab, sizeof cab, "%s", i18n("Repositórios (0)"));
    if (nr > 0) snprintf(cab, sizeof cab, i18n("Repositórios (%d)"), nr);
    t = txt_linha(TXT_V2_ROT, cab, 255, 255, 255, 255);
    txt_desenhar_alpha(t, x, y - 36, 1); }
  if (!nr) {
    cartao(y, 92, 0);
    { TxtLinha t = txt_linha(TXT_V2_24, i18n("Nenhum repositório adicionado. Adicione um repositório para começar."), 179, 179, 179, 255);
      txt_desenhar_alpha(t, x + 32, y + 30, 1); }
    y += 104;
  }
  for (i = 0; i < nr; i++) {
    PlugRepo rp;
    int lig = 0, tot = provedoresDoRepo(i), estado = plugins_repo_estado(i);
    char meta[192];
    memset(&rp, 0, sizeof rp);
    plugins_repo(i, &rp);
    cartao(y, PR_ALT_REPO, focTipo == 3 && focRepo == i);
    { TxtLinha t = txt_linha(TXT_V2_ROT, rp.nome[0] ? rp.nome : rp.url, 255, 255, 255, 255);
      txt_desenhar_alpha(t, x + 32, y + 14, 1); }
    plugins_repo_scrapers(i, &lig);
    if (tot == 1) snprintf(meta, sizeof meta, "%s · %s", pluginsrota_tipo_repo(rp.tipo), i18n("1 provedor"));
    else snprintf(meta, sizeof meta, "%s · %d provedores", pluginsrota_tipo_repo(rp.tipo), tot);
    /* estado do manifesto (0 nao lido, 1 ok, -1 falhou, 2 nao roda aqui) */
    if (estado == 1) snprintf(meta + strlen(meta), sizeof meta - strlen(meta), " · %s", i18n("Atualizado"));
    else if (estado == -1) snprintf(meta + strlen(meta), sizeof meta - strlen(meta), " · %s", i18n("Falha ao atualizar"));
    else if (estado == 2) snprintf(meta + strlen(meta), sizeof meta - strlen(meta), " · %s", i18n("Não executável nesta TV"));
    { TxtLinha t = txt_linha(TXT_V2_24, meta, 179, 179, 179, 255);
      txt_desenhar_alpha(t, x + 32, y + 58, 1); }
    alternador(x + w - 136, y + 20, rp.ativo);
    if (focTipo == 3 && focRepo == i) {
      float aw = 340, ax = x + w - 32 - aw;
      gfx_cor((GfxRect){ ax, y + PR_ALT_REPO - 52, aw, 40 }, 12.0f / 40, .30f, .30f, .30f, 1);
      { TxtLinha t = txt_linha(TXT_V2_24, rotuloAcaoRepo(i), 255, 255, 255, 255);
        txt_desenhar_alpha(t, ax + 20, y + PR_ALT_REPO - 44, 1); }
    }
    y += PR_ALT_REPO + 16;
    if (expandido == i) {
      int j, totP = tot;
      for (j = 0; j < totP; j++) {
        PlugScraper sc;
        int foc = (focTipo == 4 && focRepo == i && focProv == j);
        float ph = PR_ALT_PROV + (diagRepo == i && diagProv == j ? PR_ALT_DIAG : 0)
                 + (testeVisivel(i, j) ? testePainelH() : 0.0f);
        memset(&sc, 0, sizeof sc);
        if (!plugins_scraper(i, j, &sc)) continue;
        cartao(y, ph, foc);
        { TxtLinha t = txt_linha(TXT_V2_ROT, sc.nome, 255, 255, 255, 255);
          txt_desenhar_alpha(t, x + 32, y + 12, 1); }
        { TxtLinha t = txt_linha(TXT_V2_24, i18n(sc.filme && sc.serie ? "Filmes e séries" : sc.filme ? "Filmes" : "Séries"), 179, 179, 179, 255);
          txt_desenhar_alpha(t, x + 32, y + 54, 1); }
        alternador(x + w - 136, y + 16, sc.ativo);
        if ((foc && acaoProv == PR_P_ACAO_TESTE) ||
            (testeRodando && testeAlvoRepo == i && testeAlvoProv == j)) {
          // O botao Test oficial (methods-02) na pilula de acao da linha:
          // com o toggle desligado ele nasce desabilitado (testable).
          int podeTeste = !(foc && acaoProv == PR_P_ACAO_TESTE) ||
                          testePermitido(i, j) ||
                          (testeRodando && testeAlvoRepo == i && testeAlvoProv == j);
          float aw = 210, ax = x + 32, ay = y + PR_ALT_PROV - 44;
          float bg = foc && acaoProv == PR_P_ACAO_TESTE ? .30f : .18f;
          const char *rot = (testeRodando && testeAlvoRepo == i && testeAlvoProv == j)
                              ? i18n("Testando…") : i18n("Test");
          gfx_cor((GfxRect){ ax, ay, aw, 36 }, 12.0f / 36, bg, bg, bg, 1);
          { int fg = podeTeste ? 255 : 150;
            TxtLinha t = txt_linha(TXT_V2_24, rot, fg, fg, fg, 255);
            txt_desenhar_alpha(t, ax + 20, ay + 7, 1); }
        }
        if (diagRepo == i && diagProv == j) {
          char diag[256];
          snprintf(diag, sizeof diag, "id: %s · %s · %s", sc.id,
                   i18n(sc.filme && sc.serie ? "Filmes e séries" : sc.filme ? "Filmes" : "Séries"),
                   i18n(sc.ativo ? "Ativado" : "Desativado"));
          { TxtLinha t = txt_linha(TXT_V2_24, diag, 150, 190, 220, 255);
            txt_desenhar_alpha(t, x + 32, y + PR_ALT_PROV + 6, 1); }
          { TxtLinha t = txt_linha(TXT_V2_24, rp.url, 120, 140, 160, 255);
            txt_desenhar_alpha(t, x + 32, y + PR_ALT_PROV + 40, 1); }
        }
        if (testeVisivel(i, j)) {
          // .plugins-test-result (methods-02): titulo, ate 3 fluxos com
          // "… e N mais", e o toggle do diagnostico com os passos.
          float ty = y + PR_ALT_PROV
                   + (diagRepo == i && diagProv == j ? PR_ALT_DIAG : 0.0f) + 10.0f;
          char cab[96];
          snprintf(cab, sizeof cab, i18n("Resultados do teste (%d fluxos)"),
                   testeAtual.n);
          { TxtLinha t = txt_linha(TXT_V2_ROT, cab, 255, 255, 255, 255);
            txt_desenhar_alpha(t, x + 32, ty, 1); }
          ty += 36.0f;
          if (testeAtual.n > 0) {
            int nl = testeAtual.n > PLUG_TESTE_LINHAS ? PLUG_TESTE_LINHAS : testeAtual.n;
            int k;
            for (k = 0; k < nl; k++) {
              TxtLinha t = txt_linha(TXT_V2_24, testeAtual.linhas[k], 179, 179, 179, 255);
              txt_desenhar_alpha(t, x + 32, ty, 1);
              ty += 32.0f;
            }
            if (testeAtual.n > PLUG_TESTE_LINHAS) {
              char mais[64];
              TxtLinha t;
              snprintf(mais, sizeof mais, "… e %d mais",
                       testeAtual.n - PLUG_TESTE_LINHAS);
              t = txt_linha(TXT_V2_24, mais, 179, 179, 179, 255);
              txt_desenhar_alpha(t, x + 32, ty, 1);
              ty += 32.0f;
            }
          } else {
            TxtLinha t = txt_linha(TXT_V2_24, i18n("Nenhum resultado encontrado"),
                                   179, 179, 179, 255);
            txt_desenhar_alpha(t, x + 32, ty, 1);
            ty += 32.0f;
          }
          if (testeAtual.nPassos > 0) {
            TxtLinha t = txt_linha(TXT_V2_24,
                                   testeDiagAberto
                                     ? i18n("Diagnóstico (toque para recolher)")
                                     : i18n("Diagnóstico (toque para expandir)"),
                                   150, 190, 220, 255);
            txt_desenhar_alpha(t, x + 32, ty, 1);
            ty += 36.0f;
            if (testeDiagAberto) {
              int k;
              for (k = 0; k < testeAtual.nPassos; k++) {
                TxtLinha p = txt_linha(TXT_V2_18, testeAtual.passos[k],
                                       150, 190, 220, 255);
                txt_desenhar_alpha(p, x + 32, ty, 1);
                ty += 26.0f;
              }
              ty += 8.0f;
            }
          }
        }
        y += ph + 12;
      }
    }
  }
  gfx_sem_recorte();
  /* Overlay de status no rodape (pluginsScreen.js: statusMessage success/error). */
  if (status[0] && statusClasse != 0) {
    float sw = 900, sx = (NV_TELA_W - sw) * .5f, sy = NV_TELA_H - 130;
    int r = statusClasse == 1 ? 70 : 220, g = statusClasse == 1 ? 190 : 90;
    gfx_cor((GfxRect){ sx, sy, sw, 72 }, 36.0f / 72, .12f, .12f, .12f, .96f);
    { TxtLinha t = txt_linha(TXT_V2_ROT, status, r, g, r == 70 ? 110 : 90, 255);
      txt_desenhar_alpha(t, sx + 36, sy + 20, 1); }
  } else if (status[0]) {
    TxtLinha t = txt_linha(TXT_V2_24, status, 179, 179, 179, 255);
    txt_desenhar_alpha(t, x, NV_TELA_H - 90, 1);
  }
  if (confirmando) desenharConfirmacao();
  if (teclado_aberto()) { teclado_atualizar(0, agora); teclado_desenhar(agora); }
}
#endif
