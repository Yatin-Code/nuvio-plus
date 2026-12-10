// CHECKPOINT 13 — a tela de setup inicial de addons do Essential
// (essentialAddonSetupScreen.js): a copia official (fallbacks em ingles), as
// teclas Left/Right/Enter (onKeyDown :57-66) e os dois destinos do
// finish(skipped) (:41-49) — o desprezo gravado no perfil pela porta da
// experiencia (experiencia_conta_aplicar, o addonSetupSkipped do
// experienceModeStore.js) parando de reabrir o setup na rota
// (experienceModeRouting.js:13-20).
//
// ../src/essencial.c e INCLUIDO pelo teste (o padrao do clone01: alcancar o
// modulo inteiro). src/experiencia.c e src/ajustes.c nao podem entrar no teste
// (o estado por perfil e a tabela inteira de opcoes) — o
// tests/essencial_nuvio.sh os recompila POR MODO, como o app_experience faz.
//
// NUVIO_DADOS APONTA PARA UMA PASTA TEMPORARIA, e o teste ABORTA se dados_dir()
// nao for exatamente ela (a regra de agenda.sh: um teste deste repositorio ja
// escreveu por cima dos dados reais do dono). Compilado com e sem
// NV_TPK_NUVIO_HOME. Host-only: nenhuma funcao de desenho roda aqui.
#include "../src/essencial.c"
#include "../src/experiencia.h"
#include "../src/addons.h"
#include "../src/dados.h"
#include <assert.h>
#include <math.h>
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
static void perto(float a, float b) { assert(fabsf(a - b) < 0.01f); }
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
  // vazio) — nada do setup inicial pode vazar para o Legacy.
  printf("PASS essencial legacy smoke\n");
  return 0;
#else
  // Texto real: a altura das cartas sai das linhas medidas (fonte embarcada).
  assert(SDL_Init(SDL_INIT_TIMER) == 0);
  assert(txt_iniciar("deploy/app", 1));
  // --- COPIA OFFICIAL RENDERIZADA (strings.xml:1362-1363, captura 09-13-28) -
  // As chaves resolvem para o strings.xml, nao para os fallbacks do JS; o
  // cartao de continuar repete a chave do paragrafo, entao o span dele e o
  // subtitulo inteiro outra vez.
  assert(!strcmp(essencial_titulo(), "Set up add-ons"));
  assert(!strcmp(essencial_subtitulo(),
    "Install one add-on to start streaming. You can add more later from Addons."));
  assert(!strcmp(essencial_cartao_nome(0), "Manage from phone"));
  assert(!strcmp(essencial_cartao_sub(0),
                 "Scan a QR code to install or remove add-ons from your phone"));
  assert(!strcmp(essencial_cartao_nome(1), "Continue for now"));
  assert(!strcmp(essencial_cartao_sub(1),
                 "Install one add-on to start streaming. You can add more later from Addons."));
  assert(!essencial_cartao_nome(2) && !essencial_cartao_sub(2));
  assert(!essencial_cartao_nome(-1) && !essencial_cartao_sub(-1));

  // --- GEOMETRIA: A MESMA CARTA DA TELA DE ESCOLHA ---------------------------
  // As duas descricoes oficiais cabem em uma linha a 1080p; o cartao tem a
  // mesma altura do cartao de modo (2x padding 1.5rem + strong 30/700 de 35 +
  // margem 0.55rem + 2 de borda + uma linha de span 14/1.45 = 20,3). Antes o
  // span era TXT_CAPTION (22) em 2 linhas fixas, ~46px mais alto que o CSS.
  { int corpo = -1, peso = -1;
    txt_estilo_medidas(ESS_H1_FONTE, &corpo, &peso); assert(corpo == 68);
    txt_estilo_medidas(ESS_SUB_FONTE, &corpo, &peso); assert(corpo == 27); }
  assert(essDescricaoLinhas() == 1);
  perto(essCartaH(), 137.73f);
  perto(essCartasX0(), 309.77f);
  // 1080p LEAN: o pior caso (3 linhas de titulo, 4 de subtitulo, 4 de
  // descricao) continua dentro da area util de 7vh em cima e embaixo.
  {
    float h1 = experiencia_texto_altura(ESS_H1_FONTE,
      "Set up your add-ons and the way you want to watch everything on this "
      "television", ESS_H1_W, ESS_H1_LINHA, ESS_H1_MAX);
    float sub = experiencia_texto_altura(ESS_SUB_FONTE,
      "Add a manifest URL manually now, or skip and configure add-ons later "
      "from Settings, on this TV or on another one, whenever you prefer.",
      ESS_SUB_W, ESS_SUB_LINHA, ESS_SUB_MAX);
    float total = ESS_LOGO_H + ESS_LOGO_VAO + h1 + ESS_H1_VAO + sub
                + ESS_OPCOES_TOPO + ESS_CARTA_BASE
                + (float)ESS_SPAN_MAX * ESS_SPAN_LINHA;
    assert(total <= NV_TELA_H - 2.0f * ESS_VH * 7.0f);
  }

  // --- TECLAS (onKeyDown :57-66; ScreenUtils.moveFocus sem volta na borda) ---
  // Antes do mount, nada acontece.
  { SDL_Event e = tecla(SDLK_RIGHT); essencial_evento(&e); }
  assert(essencial_foco() == 0 && !essencial_escolhido());
  essencial_iniciar();
  assert(essencial_foco() == 0 && !essencial_escolhido());
  { SDL_Event e = tecla(SDLK_LEFT); essencial_evento(&e); }     // borda esquerda
  assert(essencial_foco() == 0);
  { SDL_Event e = tecla(SDLK_RIGHT); essencial_evento(&e); }
  { SDL_Event e = tecla(SDLK_RIGHT); essencial_evento(&e); }    // borda direita
  assert(essencial_foco() == 1);
  { SDL_Event e = tecla(SDLK_LEFT); essencial_evento(&e); }
  assert(essencial_foco() == 0);
  // Enter no cartao 0: finish(false) -> a rota plugin (TELA_ADDONS, 12.1).
  { SDL_Event e = tecla(SDLK_RETURN); essencial_evento(&e); }
  assert(essencial_escolhido() && essencial_escolha() == ESS_ESCOLHA_ADDONS);
  { SDL_Event e = tecla(SDLK_RIGHT); essencial_evento(&e); }    // congelada
  assert(essencial_foco() == 0 && essencial_escolhido());
  // Reabrir: estado zero de mount; Enter no cartao 1: finish(true) -> home.
  essencial_iniciar();
  assert(!essencial_escolhido() && essencial_foco() == 0);
  { SDL_Event e = tecla(SDLK_RIGHT); essencial_evento(&e); }
  { SDL_Event e = tecla(SDLK_RETURN); essencial_evento(&e); }
  assert(essencial_escolhido() && essencial_escolha() == ESS_ESCOLHA_PULAR);

  // --- FINISH: O CONTRATO QUE O APP.C EXECUTA ---------------------------------
  // O desprezo grava no perfil pela porta da experiencia (o mesmo
  // experiencia_conta_aplicar que o app.c chama) e a rota para de reabrir o
  // setup. Estado do primeiro uso: Essential, sem addon, sem desprezo.
  experiencia_perfil_carregar(9);
  assert(experiencia_conta_aplicar(EXP_MODO_ESSENCIAL, 1, 0, 0, 0, 0, 0, 0) == 1);
  assert(addons_n() == 0);
  assert(experiencia_rota() == EXP_ROTA_ADDONS);   // abre a tela deste checkpoint
  // finish(true) ("Continue for now"): desprezado 1; a rota vai para a home e
  // NAO reabre o setup.
  experiencia_conta_aplicar(EXP_MODO_NENHUM, 0, 1, 1, EXP_ESCOLHA_NENHUMA, 0, 0, 0);
  assert(experiencia_addon_desprezado() == 1);
  assert(experiencia_rota() == EXP_ROTA_HOME);
  // Sobrevive a reler do disco (o arranque seguinte) e fica no arquivo.
  experiencia_perfil_carregar(9);
  assert(experiencia_addon_desprezado() == 1 && experiencia_rota() == EXP_ROTA_HOME);
  {
    char nome[40], *t;
    snprintf(nome, sizeof nome, "experiencia-p%d.txt", 9);
    t = dados_ler(nome);
    assert(t && strstr(t, "desprezado 1"));
    free(t);
  }
  // finish(false) ("Manage from phone"): o desprezo ZERA (o oficial grava
  // {addonSetupSkipped:false} tambem no caminho dos addons) e a rota volta ao
  // setup enquanto nenhum addon esta configurado.
  experiencia_conta_aplicar(EXP_MODO_NENHUM, 0, 0, 1, EXP_ESCOLHA_NENHUMA, 0, 0, 0);
  assert(experiencia_addon_desprezado() == 0);
  assert(experiencia_rota() == EXP_ROTA_ADDONS);

  printf("PASS essencial setup both destinations\n");
  txt_encerrar();
  SDL_Quit();
  return 0;
#endif
}
