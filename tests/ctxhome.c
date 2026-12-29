// MENU DO CARTAZ NO CATALOGO LOCAL DA HOME (plano 02.12), SEM TELA.
//
// O hold num cartaz de catalogo da home abre o menu oficial 1.4.9
// (Methods-06 getPosterHoldMenuOptions): "Go to details", a linha de biblioteca
// e, so em filme e serie, "Marcar como assistido". Cobre as ACOES de verdade
// com dado semeado no catalogo (cat_acrescentar_lote), como o app faz:
//
//   1. linhas e ORDEM do menu, rotulos em ingles pelo i18n (o default da TV);
//   2. "Add to library" e ALTERNANCIA DIRETA na lista salva do Nuvio
//      (Methods-09 togglePosterLibrary, fonte LOCAL): SEM a pergunta
//      "Onde o + salva?" do fluxo do "+" (ilhasalvar.c) — se ela rodasse, o
//      menu sairia sem escrever e salvos_n() ficaria 0;
//   3. "Remove from library" volta atras; "Mark as watched"/"unwatched" grava
//      o historico local (sem fio: o remoto degrada, o local continua);
//   4. "Go to details" pede a abertura pela home (o mesmo caminho do toque);
//   5. o menu antigo (ctx_abrir) nao muda: sem "Go to details" — a fileira de
//      Continuar assistindo tem menu proprio e fica de fora.
//
//   bash tests/ctxhome.sh
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL.h>

static int criarFalha(pthread_t *t, const pthread_attr_t *a, void *(*f)(void *), void *arg) {
  (void)t; (void)a; (void)f; (void)arg; return 11;   // EAGAIN: sem fio
}
#define pthread_create(t, a, f, arg) criarFalha(t, a, f, arg)
#include "../src/ctxmenu.c"
#include "../src/dados.h"
#undef pthread_create

// O ASSUNTO E O BLOCO DA FLAG. Sem NV_TPK_NUVIO_HOME o menu do catalogo da
// home nao existe (ctxmenu.c nem declara a porta), entao o teste nao tem o que
// cobrar: compila vazio em vez de fingir cobertura.
#ifdef NV_TPK_NUVIO_HOME

static int chamadasRemoto;
void tirarremoto_executar(const char *imdb, const char *chave, int ocultar) {
  (void)imdb; (void)chave; (void)ocultar;
  chamadasRemoto++;
}

static int falhas;
static void ok(int cond, const char *msg) {
  if (!cond) { printf("  FALHOU: %s\n", msg); falhas++; }
}

static int linha(const char *rot, int acao) {
  int k;
  for (k = 0; k < nOps; k++)
    if (ops[k].acao == acao && !strcmp(ops[k].rot, rot)) return 1;
  return 0;
}

static int temAcao(int acao) {
  int k;
  for (k = 0; k < nOps; k++) if (ops[k].acao == acao) return 1;
  return 0;
}

int main(void) {
  CatItem v[2];
  int iFilme, iSerie;
  // ARRANQUE REAL, na ordem do app: sem isto o menu le ajustes/salvos/historico
  // de modulos que nunca leram o disco, e o teste morre antes da primeira
  // assercao. NUVIO_DADOS vem do .sh (pasta temporaria, nunca ~/.nuvio).
  const char *dirDados = getenv("NUVIO_DADOS");
  if (!dirDados || !dirDados[0]) { printf("ctxhome: sem NUVIO_DADOS\n"); return 2; }
  if (SDL_Init(SDL_INIT_TIMER) != 0) { printf("ctxhome: SDL_Init falhou\n"); return 2; }
  dados_iniciar(dirDados);
  // MENU SIMPLES (ajuste local "menuCartazLocal 1"): o cartao enriquecido pede
  // o resumo a extras.c, que sobe um fio DESTACADO e sem parada — ele sobrevive
  // ao main e derruba o processo na saida. Aqui o alvo sao as ACOES do menu, e
  // o painel de informacoes nao muda nenhuma delas.
  {
    char caminho[1024];
    FILE *f;
    snprintf(caminho, sizeof caminho, "%s/ajustes.txt", dirDados);
    f = fopen(caminho, "w");
    if (!f) { printf("ctxhome: nao escreveu ajustes.txt\n"); return 2; }
    fputs("menuCartazLocal 1\n", f);
    fclose(f);
  }
  ajustes_dir(dirDados);
  ajustes_iniciar();
  salvos_iniciar();
  atividade_iniciar();
  memset(v, 0, sizeof v);
  snprintf(v[0].imdb, sizeof v[0].imdb, "tt0000001");
  snprintf(v[0].tipo, sizeof v[0].tipo, "movie");
  snprintf(v[0].titulo, sizeof v[0].titulo, "Filme de teste");
  snprintf(v[1].imdb, sizeof v[1].imdb, "tt0000002");
  snprintf(v[1].tipo, sizeof v[1].tipo, "series");
  snprintf(v[1].titulo, sizeof v[1].titulo, "Serie de teste");
  // cat_acrescentar_lote SO ACRESCENTA a um bloco ja publicado (n >= 1); num
  // catalogo vazio devolve 0. A primeira publicacao e cat_definir_tudo, como no
  // arranque da home.
  cat_definir_tudo(v, 2, NULL, 0);
  ok(cat_n() == 2, "catalogo semeado com 2 titulos");
  iFilme = 0; iSerie = 1;

  // 1. LINHAS E ORDEM (Methods-06 / 1.8.2 T184): detalhes, biblioteca,
  // gerenciar listas, assistido. O default da TV e ingles, entao os rotulos
  // vem da tabela do i18n — prova de que a mensagem passa pelo idioma e nao
  // fica colada em portugues.
  ctx_abrir_cartaz_home(iFilme);
  ok(ctx_aberto(), "menu abre no catalogo local da home");
  ok(nOps == 4, "menu do filme tem 4 linhas (inclui Gerenciar listas)");
  ok(nOps > 0 && ops[0].acao == OP_DETALHES &&
     !strcmp(ops[0].rot, "Go to details"), "linha 1 = Go to details");
  ok(nOps > 1 && ops[1].acao == OP_LISTA &&
     !strcmp(ops[1].rot, "Add to library"), "linha 2 = Add to library");
  ok(nOps > 2 && ops[2].acao == OP_GERENCIAR_LISTAS,
     "linha 3 = Gerenciar listas");
  ok(nOps > 3 && ops[3].acao == OP_ASSISTIDO &&
     !strcmp(ops[3].rot, "Mark as watched"), "linha 4 = Mark as watched");

  // 2. ADD = ALTERNANCIA DIRETA, sem a pergunta da ilha.
  foco = 1; aplicar();
  ok(!ctx_aberto(), "menu fecha apos adicionar (oficial: o dialogo sai)");
  ok(cat_item(iFilme)->naLista == 1, "marca do catalogo aplicada");
  ok(salvos_n() == 1, "titulo na lista salva do Nuvio (a ilha NAO perguntou)");
  ok(chamadasRemoto == 0, "nenhum desvio de Trakt/Simkl na fonte LOCAL");

  // 3a. REABRIR: o rotulo virou Remove, e a remocao volta atras.
  ctx_abrir_cartaz_home(iFilme);
  ok(linha("Remove from library", OP_LISTA), "rotulo virou Remove from library");
  foco = 1; aplicar();
  ok(!ctx_aberto(), "menu fecha apos remover");
  ok(cat_item(iFilme)->naLista == 0, "marca do catalogo removida");
  ok(salvos_n() == 0, "titulo saiu da lista salva");

  // 3b. ASSISTIDO: local aplicado na hora, mesmo sem fio.
  ctx_abrir_cartaz_home(iFilme);
  foco = 3; aplicar();
  ok(cat_historico_estado_id("tt0000001", "movie") == 1, "visto gravado no catalogo");
  ok(!ctx_aberto(), "menu fecha apos marcar (confirmado na hora)");
  ctx_abrir_cartaz_home(iFilme);
  ok(linha("Mark as unwatched", OP_ASSISTIDO), "rotulo virou Mark as unwatched");
  foco = 3; aplicar();
  ok(cat_historico_estado_id("tt0000001", "movie") == 0, "desmarcar volta atras");
  ok(salvos_n() == 0, "desmarcar serie/filme nao mexe na biblioteca");

  // Serie tambem tem a linha de assistido (isPosterWatchedType).
  ctx_abrir_cartaz_home(iSerie);
  ok(linha("Mark as watched", OP_ASSISTIDO), "serie tem Mark as watched");
  ok(!ctx_aberto() || nOps >= 4, "menu da serie abre com as acoes");

  // 4. DETALHES: o mesmo pedido do toque no cartaz.
  ctx_abrir_cartaz_home(iFilme);
  foco = 0; aplicar();
  ok(home_pediu_abrir(), "Go to details pede a abertura pela home");
  ok(!ctx_aberto(), "menu fecha ao ir para o detalhe");

  // 5. O MENU ANTIGO NAO MUDA: ctx_abrir (Continuar assistindo e restante) nao
  // tem "Go to details" — o toque ja abre o titulo, e o hold de la e outro menu.
  ctx_fileira("continue_watching", "Continuar assistindo");
  ctx_abrir(iFilme);
  ok(!cartazNuvio, "fileira de Continuar assistindo nao entra no menu do catalogo");
  ok(!temAcao(OP_DETALHES), "menu antigo continua sem Go to details");
  printf(falhas ? "ctxhome: %d falha(s)\n" : "ctxhome: ok\n", falhas);
  return falhas ? 1 : 0;
}

#else
int main(void) { printf("ctxhome: flag off, nada a testar\n"); return 0; }
#endif
