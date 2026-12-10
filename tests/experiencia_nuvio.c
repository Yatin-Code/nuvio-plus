// CHECKPOINT 11.1 — focado na tela de escolha da experiencia (shell): copia
// official, geometria do CSS (components-55.css:110-190) e as teclas
// Left/Right/Enter de experienceModeSelectionScreen.js:106-115. Inclui
// ../src/experiencia.c para alcancar o modulo inteiro (ele e todo guardado);
// sem janela GL e sem rede — desenho nao roda aqui, so estado e helpers.
// Compilado com e sem NV_TPK_NUVIO_HOME (tests/experiencia_nuvio.sh).
#include "../src/experiencia.c"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#ifdef NV_TPK_NUVIO_HOME
static SDL_Event tecla(SDL_Keycode k) {
  SDL_Event e;
  memset(&e, 0, sizeof e);
  e.type = SDL_KEYDOWN;
  e.key.keysym.sym = k;
  return e;
}

// A geometria sai das constantes do CSS; os numeros abaixo foram derivados a
// mao (rem 22.656, vw 19.2) e NAO usam os defines, para um deslize deles nao
// se auto-afirmar.
static void perto(float a, float b) { assert(fabsf(a - b) < 0.01f); }
#endif

int main(void) {
#ifndef NV_TPK_NUVIO_HOME
  // Flag off: o modulo nao existe e nada do Nuvio aparece na Legacy.
  printf("PASS experiencia legacy smoke\n");
  return 0;
#else
  // Texto real: a geometria dos cartoes depende das linhas medidas (fonte
  // embarcada), nao de um numero fixo de linhas.
  assert(SDL_Init(SDL_INIT_TIMER) == 0);
  assert(txt_iniciar("deploy/app", 1));
  // --- COPIA OFFICIAL (experienceModeSelectionScreen.js:29-63) ----------------
  experiencia_iniciar();
  assert(!strcmp(experiencia_titulo(), "Choose your Nuvio experience"));
  assert(!strcmp(experiencia_subtitulo(),
                 "Start simple or unlock every customization. You can switch anytime."));
  assert(!strcmp(experiencia_cartao_nome(0), "Essential"));
  assert(!strcmp(experiencia_cartao_sub(0),
                 "Focused setup, add-ons, playback basics, Trakt, and account settings."));
  assert(!strcmp(experiencia_cartao_nome(1), "Advanced"));
  assert(!strcmp(experiencia_cartao_sub(1),
                 "Full settings, layout controls, catalog order, collections, plug-ins, and diagnostics."));
  assert(experiencia_cartao_sub(2) == NULL && experiencia_cartao_nome(2) == NULL);

  // --- ESTADO INICIAL (mount: step "mode", setInitialFocus) -------------------
  assert(experiencia_etapa() == EXP_ETAPA_MODO && experiencia_foco() == 0);
  assert(experiencia_cartoes() == 2 && !experiencia_escolhido());
  assert(experiencia_escolha() == EXP_ESCOLHA_NENHUMA);

  // --- Left/Right OFICIAL (screen.js moveFocus: clampa, sem volta) ------------
  experiencia_evento(&(SDL_Event){0});   // evento solto (type 0): ignorado
  { SDL_Event e = tecla(SDLK_LEFT); experiencia_evento(&e); }
  assert(experiencia_foco() == 0);       // borda esquerda: fica
  { SDL_Event e = tecla(SDLK_RIGHT); experiencia_evento(&e); }
  assert(experiencia_foco() == 1);
  { SDL_Event e = tecla(SDLK_RIGHT); experiencia_evento(&e); }
  assert(experiencia_foco() == 1);       // borda direita: fica
  // Movimento real: 1 -> Left -> 0 -> Right -> 1 (nao so clampa).
  { SDL_Event e = tecla(SDLK_LEFT); experiencia_evento(&e); }
  assert(experiencia_foco() == 0);       // volta de 1 para 0
  { SDL_Event e = tecla(SDLK_RIGHT); experiencia_evento(&e); }
  assert(experiencia_foco() == 1);       // e de volta para 1

  // --- GEOMETRIA DA ETAPA MODO (2 colunas minmax(18rem, 28rem) nos 28rem) -----
  perto(experiencia_carta_w(0), 634.37f);
  perto(experiencia_carta_w(1), 634.37f);
  perto(experiencia_carta_x(0), 309.77f);
  perto(experiencia_carta_x(1), 975.86f);
  // Uma linha de descricao na escala padrao: 2x padding 1.5rem + strong 30/700
  // (35 de caixa de linha) + margem 0.55rem + 2 de borda + uma linha de span a
  // 14/1.45 (20,3). As duas descricoes oficiais cabem em uma linha a 1080p.
  perto(experiencia_carta_h(0), 137.73f);
  assert(experiencia_carta_h(0) == experiencia_carta_h(1));

  // --- COPIA LONGA REFLUI (nao sai da tela nem corta a fileira) ---------------
  // A quebra e a mesma do text.c: a descricao de um idioma maior ganha linhas
  // ate o teto de 4, e a altura do cartao acompanha a linha mais longa.
  {
    const char *longa =
      "Focused setup, add-ons, playback basics, Trakt, account settings, "
      "parental controls, subtitle preferences, playback quality, and more.";
    int n = experiencia_texto_linhas(EXP_SPAN_FONTE, longa,
                                     EXP_CARTA_MODO_W - 2.0f * EXP_PAD, EXP_SPAN_MAX);
    assert(n >= 2 && n <= EXP_SPAN_MAX);
    // Um texto sem fim para no teto em vez de estourar o cartao.
    assert(experiencia_texto_linhas(EXP_SPAN_FONTE,
      "a b c d e f g h i j k l m n o p q r s t u v w x y z "
      "a b c d e f g h i j k l m n o p q r s t u v w x y z "
      "a b c d e f g h i j k l m n o p q r s t u v w x y z "
      "a b c d e f g h i j k l m n o p q r s t u v w x y z "
      "a b c d e f g h i j k l m n o p q r s t u v w x y z "
      "a b c d e f g h i j k l m n o p q r s t u v w x y z "
      "a b c d e f g h i j k l m n o p q r s t u v w x y z "
      "a b c d e f g h i j k l m n o p q r s t u v w x y z",
      EXP_CARTA_MODO_W - 2.0f * EXP_PAD, EXP_SPAN_MAX) == EXP_SPAN_MAX);
    // Corpos medidos na captura oficial 11-experience.png: h1 68 (faixa de
    // glifos de 49px), subtitulo 27 (faixa de 15px) — nao 76/28 dos estilos
    // genericos mais proximos.
    { int corpo = -1, peso = -1;
      txt_estilo_medidas(EXP_H1_FONTE, &corpo, &peso); assert(corpo == 68);
      txt_estilo_medidas(EXP_SUB_FONTE, &corpo, &peso); assert(corpo == 27); }
    // Titulo e subtitulo tambem quebram dentro da largura oficial.
    assert(experiencia_texto_linhas(EXP_H1_FONTE,
      "Choose your Nuvio experience and the way you want to watch everything",
      EXP_H1_W, EXP_H1_MAX) >= 2);
    // Quebra dura no \n, como o txt_bloco do app.
    assert(experiencia_texto_linhas(EXP_SUB_FONTE, "one\ntwo", EXP_SUB_W, EXP_SUB_MAX) == 2);
    assert(experiencia_texto_linhas(EXP_SUB_FONTE,
      "Start simple or unlock every customization. You can switch anytime. "
      "Every profile keeps its own choice and can change it later.",
      EXP_SUB_W, EXP_SUB_MAX) >= 2);
    // 1080p LEAN: mesmo o pior caso (3 linhas de titulo, 4 de subtitulo e 4
    // de descricao) cabe na area util do .experience-mode-screen (7vh de
    // padding em cima e embaixo); a pilha so re-centra, nao corta.
    {
      float h1 = experiencia_texto_altura(EXP_H1_FONTE,
        "Choose your Nuvio experience and the way you want to watch everything "
        "on this television", EXP_H1_W, EXP_H1_LINHA, EXP_H1_MAX);
      float sub = experiencia_texto_altura(EXP_SUB_FONTE,
        "Start simple or unlock every customization. You can switch anytime. "
        "Every profile keeps its own choice and can change it later, on this "
        "TV or on another one.", EXP_SUB_W, EXP_SUB_LINHA, EXP_SUB_MAX);
      float total = EXP_LOGO_H + EXP_LOGO_VAO + h1 + EXP_H1_VAO + sub
                  + EXP_OPCOES_TOPO + EXP_CARTA_BASE
                  + (float)EXP_SPAN_MAX * EXP_SPAN_LINHA;
      assert(total <= NV_TELA_H - 2.0f * EXP_VH * 7.0f);
    }
  }

  // --- OK NO ESSENCIAL FECHA A ESCOLHA SEM PASSAR PELO LAYOUT -----------------
  experiencia_iniciar();
  { SDL_Event e = tecla(SDLK_RETURN); experiencia_evento(&e); }
  assert(experiencia_escolhido() && experiencia_escolha() == EXP_ESCOLHA_ESSENCIAL);
  assert(experiencia_etapa() == EXP_ETAPA_MODO && experiencia_foco() == 0);
  // A escolha fechada congela a tela (a rota e da subetapa seguinte).
  { SDL_Event e = tecla(SDLK_RIGHT); experiencia_evento(&e); }
  { SDL_Event e = tecla(SDLK_RETURN); experiencia_evento(&e); }
  assert(experiencia_foco() == 0 && experiencia_escolha() == EXP_ESCOLHA_ESSENCIAL);

  // --- OK NO AVANCADO AVANCA A ETAPA (chooseMode, :51-54) ---------------------
  experiencia_iniciar();
  { SDL_Event e = tecla(SDLK_RIGHT); experiencia_evento(&e); }
  { SDL_Event e = tecla(SDLK_RETURN); experiencia_evento(&e); }
  assert(experiencia_etapa() == EXP_ETAPA_LAYOUT && experiencia_foco() == 0);
  assert(experiencia_cartoes() == 3 && !experiencia_escolhido());
  // Copia da etapa de layout; o cartao de layout nao tem span.
  assert(!strcmp(experiencia_titulo(), "Welcome to Nuvio"));
  assert(!strcmp(experiencia_subtitulo(), "Choose how Nuvio should look on your TV."));
  assert(!strcmp(experiencia_cartao_nome(0), "Modern"));
  assert(!strcmp(experiencia_cartao_nome(1), "Grid"));
  assert(!strcmp(experiencia_cartao_nome(2), "Classic"));
  assert(experiencia_cartao_sub(0) == NULL && experiencia_cartao_sub(1) == NULL);

  // --- GEOMETRIA DA ETAPA LAYOUT (3 colunas minmax(13rem, 20rem) nos 20rem) ---
  perto(experiencia_carta_w(2), 453.12f);
  perto(experiencia_carta_x(0), 248.60f);
  perto(experiencia_carta_x(1), 733.44f);
  perto(experiencia_carta_x(2), 1218.28f);
  perto(experiencia_carta_h(2), 117.43f);   // sem descricao: strong + 2x padding + bordas

  // --- OK NUM LAYOUT FECHA A ESCOLHA COM O ID OFFICIAL ------------------------
  { SDL_Event e = tecla(SDLK_RIGHT); experiencia_evento(&e); }
  { SDL_Event e = tecla(SDLK_RIGHT); experiencia_evento(&e); }
  assert(experiencia_foco() == 2);       // Classic
  { SDL_Event e = tecla(SDLK_RIGHT); experiencia_evento(&e); }
  assert(experiencia_foco() == 2);       // 3 cartoes: clampa
  // Movimento real: 2 -> Left -> 1 -> Right -> 2, antes do Enter final.
  { SDL_Event e = tecla(SDLK_LEFT); experiencia_evento(&e); }
  assert(experiencia_foco() == 1);       // volta de 2 para 1
  { SDL_Event e = tecla(SDLK_RIGHT); experiencia_evento(&e); }
  assert(experiencia_foco() == 2);       // e de volta para 2
  { SDL_Event e = tecla(SDLK_RETURN); experiencia_evento(&e); }
  assert(experiencia_escolhido() && experiencia_escolha() == EXP_ESCOLHA_CLASSICO);
  { SDL_Event e = tecla(SDLK_LEFT); experiencia_evento(&e); }
  { SDL_Event e = tecla(SDLK_RETURN); experiencia_evento(&e); }
  assert(experiencia_escolha() == EXP_ESCOLHA_CLASSICO && experiencia_foco() == 2);

  // Os outros ids official fecham na ordem dos cartoes (Modern/Grid/Classic).
  experiencia_iniciar();
  { SDL_Event e = tecla(SDLK_RIGHT); experiencia_evento(&e); }   // Advanced
  { SDL_Event e = tecla(SDLK_RETURN); experiencia_evento(&e); }
  { SDL_Event e = tecla(SDLK_RETURN); experiencia_evento(&e); }  // Modern
  assert(experiencia_escolha() == EXP_ESCOLHA_MODERNO);
  experiencia_iniciar();
  { SDL_Event e = tecla(SDLK_RIGHT); experiencia_evento(&e); }   // Advanced
  { SDL_Event e = tecla(SDLK_RETURN); experiencia_evento(&e); }
  { SDL_Event e = tecla(SDLK_RIGHT); experiencia_evento(&e); }   // Grid
  { SDL_Event e = tecla(SDLK_RETURN); experiencia_evento(&e); }
  assert(experiencia_escolha() == EXP_ESCOLHA_GRADE);

  printf("PASS experiencia shell official copy/focus/geometry\n");
  txt_encerrar();
  SDL_Quit();
  return 0;
#endif
}
