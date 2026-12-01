// TELA DE ESCOLHA DA EXPERIENCIA (checkpoint 11.1) — o equivalente nativo de
// experienceModeSelectionScreen.js: "Essential ou Advanced?" e, so no
// Advanced, a escolha do layout inicial (Modern/Grid/Classic).
//
// SUBETAPA 11.1: a tela e um modulo proprio e fechado — estado, copia oficial,
// geometria do CSS (components-55.css:110-190 resolvida a 1920x1080) e as
// teclas Left/Right/Enter oficiais. Nada de rota no app.c e nada gravado:
// a subetapa seguinte liga o roteamento de primeira execucao
// (experienceModeRouting.js) e a gravacao por perfil.
#ifndef NV_EXPERIENCIA_H
#define NV_EXPERIENCIA_H

#ifdef NV_TPK_NUVIO_HOME
#include <SDL2/SDL.h>

// As duas etapas, na ordem official (experienceModeSelectionScreen.js:29):
// "mode" sempre abre; "layout" so entra pelo Advanced.
enum { EXP_ETAPA_MODO = 0, EXP_ETAPA_LAYOUT = 1 };

// A escolha que o OK fechou. O Advanced em si NAO fecha escolha — official
// chooseMode(ADVANCED) so avanca a etapa (experienceModeSelectionScreen.js:51-54).
// Os ids 1..3 sao os LAYOUTS oficiais, na ordem da tela: modern, grid, classic.
enum { EXP_ESCOLHA_NENHUMA = -1, EXP_ESCOLHA_ESSENCIAL = 0,
       EXP_ESCOLHA_MODERNO = 1, EXP_ESCOLHA_GRADE = 2, EXP_ESCOLHA_CLASSICO = 3 };

void experiencia_iniciar(void);               // mount: etapa = modo, foco = 0
void experiencia_evento(const SDL_Event *e);  // Left/Right/Enter oficiais
void experiencia_desenhar(Uint32 agora);

// Estado, para o roteador da subetapa seguinte e para os testes.
int  experiencia_etapa(void);        // EXP_ETAPA_*
int  experiencia_foco(void);         // indice do cartao focado
int  experiencia_cartoes(void);      // 2 na etapa modo, 3 na de layout
// 1 quando o OK de uma carta final (Essential, ou um layout) fechou a escolha.
int  experiencia_escolhido(void);
// A escolha fechada: EXP_ESCOLHA_*; NENHUMA enquanto nenhuma fechou.
int  experiencia_escolha(void);

// Copia official (os fallbacks em ingles de experienceModeSelectionScreen.js,
// como o CLONE-01 fez: nenhum dos textos tem chave em idioma_tab.h).
const char *experiencia_titulo(void);        // h1, por etapa
const char *experiencia_subtitulo(void);     // p, por etapa
const char *experiencia_cartao_nome(int i);  // strong do cartao i
const char *experiencia_cartao_sub(int i);   // span; NULL na etapa de layout

// Geometria BASE do cartao i na etapa corrente, em px de 1080p
// (components-55.css:110-190, minmax nos maximos, centrado). A ALTURA da
// pilha (e o y dos cartoes) sai das linhas de texto medidas no desenho — a
// fonte embarcada nao bate com o line-height do CSS. O foco desenha por cima
// com a escala 1.025; estas funcoes nao mudam com ele.
float experiencia_carta_x(int i);
float experiencia_carta_w(int i);
float experiencia_carta_h(int i);
#endif

#endif
