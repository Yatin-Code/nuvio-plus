// CHECKPOINT 15 — a tela "Add-on order" (js/ui/screens/plugin/addonOrderScreen.js):
// a copia official (fallbacks em ingles), o modelo dos addons LIGADOS na ordem
// da configuracao do fontefalha (o store nativo da ordem, o mesmo da folha dos
// Ajustes), o foco singleton que sobrevive ao unmount, a sessao do TvReorderList
// (OK comeca, OK de novo salva) como PREVIA transacional — a ordem gravada so
// muda no Enter —, o cancelamento exato pelo Back e a persistencia/vagas das
// desligadas que sobrevivem ao remount.
//
// ../src/ordemaddons.c e INCLUIDO pelo teste (o padrao do clone01: alcancar o
// modulo inteiro). O RESTO e real: addons.c recebe a lista por
// addons_definir_lista (o mesmo caminho do sync) e fontefalha.c grava a ordem
// no diretorio temporario.
//
// NUVIO_DADOS APONTA PARA UMA PASTA TEMPORARIA, e o teste ABORTA se dados_dir()
// nao for exatamente ela (a regra de agenda.sh: um teste deste repositorio ja
// escreveu por cima dos dados reais do dono). Compilado com e sem
// NV_TPK_NUVIO_HOME. Host-only: nenhuma funcao de desenho roda aqui.
#include "../src/ordemaddons.c"
#include "../src/addons.h"
#include "../src/fontefalha.h"
#include "../src/dados.h"
#include "../src/experiencia.h"
#include "../src/perfis.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef NV_TPK_NUVIO_HOME
static SDL_Event tecla(SDL_Keycode k) {
  SDL_Event e;
  memset(&e, 0, sizeof e);
  e.type = SDL_KEYDOWN;
  e.key.keysym.sym = k;
  return e;
}

// A lista da conta no shape do sync (AddonRemoto): dois ligados e um
// desligado ENTRE eles — o desligado NAO entra na tela (getInstalledAddons
// oficial sem includeDisabled), mas continua na lista do app e a vaga dele no
// store tem de ficar no lugar quando os visiveis sao reordenados.
static void montarLista(void) {
  AddonRemoto l[3];
  memset(l, 0, sizeof l);
  snprintf(l[0].nome, sizeof l[0].nome, "Addon Alfa");
  snprintf(l[0].url, sizeof l[0].url, "https://alfa.example/manifest.json");
  l[0].ativo = 1;
  snprintf(l[1].nome, sizeof l[1].nome, "Addon Gama");
  snprintf(l[1].url, sizeof l[1].url, "https://gama.example/manifest.json");
  l[1].ativo = 0;
  snprintf(l[2].nome, sizeof l[2].nome, "Addon Beta");
  snprintf(l[2].url, sizeof l[2].url, "https://beta.example/manifest.json");
  l[2].ativo = 1;
  assert(addons_definir_lista(l, 3) == 1);
}

static int posicaoDoNome(const char *nome) {
  char chave[FONTEFALHA_CHAVE];
  for (int i = 0; i < addons_n(); i++)
    if (!strcmp(addons_nome(i), nome)) {
      fontefalha_addon_chave(addons_base(i), chave, sizeof chave);
      return fontefalha_addon_posicao(chave);
    }
  return -1;
}

// O arquivo do store, byte a byte: prova que a previa/cancelamento nao gravou.
static int lerStore(char *dst, unsigned n) {
  char caminho[1200];
  FILE *f;
  size_t l;
  snprintf(caminho, sizeof caminho, "%s/fontefalha.txt", dados_dir());
  dst[0] = 0;
  f = fopen(caminho, "rb");
  if (!f) return 0;
  l = fread(dst, 1, n - 1, f);
  dst[l] = 0;
  fclose(f);
  return 1;
}
#endif

int main(void) {
  // --- ISOLAMENTO (antes de qualquer escrita) --------------------------------
  {
    const char *esperado = getenv("NUVIO_DADOS");
    assert(esperado && esperado[0]);
    dados_iniciar(".");
    if (strcmp(dados_dir(), esperado)) {
      printf("FALHA: dados_dir() e [%s], esperado [%s]. Abortando ANTES de escrever.\n",
             dados_dir(), esperado);
      return 1;
    }
  }
#ifndef NV_TPK_NUVIO_HOME
  // LEGACY: o modulo nao existe fora do Nuvio Home (o include acima compila
  // vazio) — nada da ordem de addons pode vazar para o Legacy.
  printf("PASS ordemaddons legacy smoke\n");
  return 0;
#else
  // O store da ordem grava no diretorio de dados temporario.
  fontefalha_dir(getenv("NUVIO_DADOS"));

  // --- COPIA OFFICIAL (addonOrderScreen.js:113-118, :132) ---------------------
  assert(!strcmp(ordemaddons_titulo(), "Add-on order"));
  assert(!strcmp(ordemaddons_subtitulo(),
    "Controls which add-on is asked for sources first."));
  assert(!strcmp(ordemaddons_vazio(), "No add-ons installed."));

  // --- O MODELO, DA LISTA NATIVA ----------------------------------------------
  montarLista();
  assert(addons_n() == 3);
  assert(addons_ativo(0) && !addons_ativo(1) && addons_ativo(2));
  // Perfil novo: nenhum modo gravado; a tela nao tem portao de modo.
  assert(experiencia_modo() == EXP_MODO_NENHUM);
  assert(ordemaddons_iniciar() == 1);
  // So os LIGADOS, na ordem do registro (o fontefalha nasce na ordem da lista,
  // com a vaga da desligada entre Alfa e Beta).
  assert(ordemaddons_itens_n() == 2);
  assert(!strcmp(ordemaddons_item_nome(0), "Addon Alfa"));
  assert(!strcmp(ordemaddons_item_nome(1), "Addon Beta"));
  assert(posicaoDoNome("Addon Alfa") == 0);
  assert(posicaoDoNome("Addon Gama") == 1);
  assert(posicaoDoNome("Addon Beta") == 2);
  // A versao do cartao ("v1.2.3", 15-addon-order.png): sem manifesto lido a
  // linha some e o cartao tem 128px; com "version" na raiz do manifesto a
  // sonda grava e o cartao cresce para os 168px medidos no oficial.
  assert(!strcmp(ordemaddons_item_versao(0), ""));
  assert(cartaoAltura(&itens[0]) == 128.0f && cartaoAltura(&itens[1]) == 128.0f);
  assert(addons_identidade_recebida(addons_base(0), addons_versao(), perfis_sessao_geracao(),
      "{\"id\":\"alfa\",\"name\":\"Addon Alfa\",\"version\":\"1.2.3\"}") == 1);
  assert(!strcmp(addons_versao_manifesto(0), "1.2.3"));
  assert(ordemaddons_iniciar() == 1);
  assert(!strcmp(ordemaddons_item_versao(0), "1.2.3"));
  assert(!strcmp(ordemaddons_item_versao(1), ""));
  assert(cartaoAltura(&itens[0]) == 168.0f && cartaoAltura(&itens[1]) == 128.0f);
  assert(ordemaddons_item_versao(9) == NULL);
  assert(ordemaddons_foco() == 0);
  assert(!ordemaddons_em_sessao() && ordemaddons_sessao_linha() == -1);

  // --- FOCO (applyFocus grampa nas bordas) ------------------------------------
  { SDL_Event e = tecla(SDLK_UP); ordemaddons_evento(&e); }
  assert(ordemaddons_foco() == 0);
  { SDL_Event e = tecla(SDLK_DOWN); ordemaddons_evento(&e); }
  assert(ordemaddons_foco() == 1);
  { SDL_Event e = tecla(SDLK_DOWN); ordemaddons_evento(&e); }
  assert(ordemaddons_foco() == 1);
  { SDL_Event e = tecla(SDLK_LEFT); ordemaddons_evento(&e); }
  { SDL_Event e = tecla(SDLK_RIGHT); ordemaddons_evento(&e); }
  assert(ordemaddons_foco() == 1);
  { SDL_Event e = tecla(SDLK_UP); ordemaddons_evento(&e); }
  assert(ordemaddons_foco() == 0);

  // --- A SESSAO (TvReorderList: OK comeca, OK de novo salva) ------------------
  { SDL_Event e = tecla(SDLK_RETURN); ordemaddons_evento(&e); }
  assert(ordemaddons_em_sessao() && ordemaddons_sessao_linha() == 0);
  // 37/39 nao fazem nada em sessao (oficial).
  { SDL_Event e = tecla(SDLK_LEFT); ordemaddons_evento(&e); }
  { SDL_Event e = tecla(SDLK_RIGHT); ordemaddons_evento(&e); }
  assert(ordemaddons_sessao_linha() == 0);
  // DOWN: troca com a vizinha e o foco SEGUE a linha em movimento.
  { SDL_Event e = tecla(SDLK_DOWN); ordemaddons_evento(&e); }
  assert(ordemaddons_em_sessao() && ordemaddons_foco() == 1);
  assert(!strcmp(ordemaddons_item_nome(0), "Addon Beta"));
  assert(!strcmp(ordemaddons_item_nome(1), "Addon Alfa"));
  // A PREVIA NAO GRAVOU: o store (e a prioridade de fontes) continua na ordem
  // antiga ate o Enter — a vaga da desligada inclusive.
  assert(posicaoDoNome("Addon Alfa") == 0);
  assert(posicaoDoNome("Addon Gama") == 1);
  assert(posicaoDoNome("Addon Beta") == 2);
  // OK confirma: a sessao fecha, a ordem visivel preenche as MESMAS vagas
  // (Beta, Gama desligada, Alfa) e a desligada nao sai do lugar.
  { SDL_Event e = tecla(SDLK_RETURN); ordemaddons_evento(&e); }
  assert(!ordemaddons_em_sessao());
  assert(!strcmp(ordemaddons_item_nome(0), "Addon Beta"));
  assert(posicaoDoNome("Addon Beta") == 0);
  assert(posicaoDoNome("Addon Gama") == 1);
  assert(posicaoDoNome("Addon Alfa") == 2);

  // --- O CANCELAMENTO EXATO (consumeBackRequest) ------------------------------
  // O foco ficou na linha em movimento (1, Alfa). UP leva Alfa para cima sem
  // tocar no store; o Back restaura a ordem de origem, poe o foco na linha
  // restaurada e nao grava nada.
  { char antes[4096];
    assert(lerStore(antes, sizeof antes));
    { SDL_Event e = tecla(SDLK_RETURN); ordemaddons_evento(&e); }
    assert(ordemaddons_em_sessao() && ordemaddons_sessao_linha() == 1);
    { SDL_Event e = tecla(SDLK_UP); ordemaddons_evento(&e); }
    assert(ordemaddons_foco() == 0);
    assert(!strcmp(ordemaddons_item_nome(0), "Addon Alfa"));
    assert(posicaoDoNome("Addon Beta") == 0);
    assert(posicaoDoNome("Addon Gama") == 1);
    assert(posicaoDoNome("Addon Alfa") == 2);
    { SDL_Event e = tecla(SDLK_AC_BACK); ordemaddons_evento(&e); }
    assert(!ordemaddons_em_sessao());
    assert(ordemaddons_quer_sair() == 0);          // o Back foi CONSUMIDO
    assert(!strcmp(ordemaddons_item_nome(0), "Addon Beta"));   // origem de volta
    assert(!strcmp(ordemaddons_item_nome(1), "Addon Alfa"));
    assert(ordemaddons_foco() == 1);               // na linha restaurada
    assert(posicaoDoNome("Addon Beta") == 0);
    assert(posicaoDoNome("Addon Gama") == 1);
    assert(posicaoDoNome("Addon Alfa") == 2);
    { char depois[4096];
      assert(lerStore(depois, sizeof depois));
      assert(!strcmp(antes, depois));              // previa/cancel nao gravou
    } }

  // --- O BACK FORA DA SESSAO e da rota ----------------------------------------
  { SDL_Event e = tecla(SDLK_AC_BACK); ordemaddons_evento(&e); }
  assert(ordemaddons_quer_sair() == 1);
  assert(ordemaddons_quer_sair() == 0);          // leitura unica

  // --- O FOCO E A ORDEM SOBREVIVEM AO REMOUNT --------------------------------
  // A ordem gravada (Beta, Alfa) continua na montagem seguinte; o foco (1)
  // tambem (singleton, como o focusIndex oficial).
  assert(ordemaddons_iniciar() == 1);
  assert(!strcmp(ordemaddons_item_nome(0), "Addon Beta"));
  assert(ordemaddons_foco() == 1);

  // --- O ESSENTIAL NAO TEM PORTAO AQUI (o oficial nao tem) --------------------
  experiencia_escolher_essencial();
  assert(experiencia_modo() == EXP_MODO_ESSENCIAL);
  assert(ordemaddons_iniciar() == 1);

  // --- A LISTA VAZIA (.catalog-order-empty) -----------------------------------
  addons_esquecer();
  assert(addons_n() == 0);
  assert(ordemaddons_iniciar() == 1);
  assert(ordemaddons_itens_n() == 0);

  printf("PASS ordemaddons nuvio\n");
  return 0;
#endif
}
