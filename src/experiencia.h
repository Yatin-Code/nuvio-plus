// TELA DE ESCOLHA DA EXPERIENCIA (checkpoints 11.1/11.2) — o equivalente
// nativo de experienceModeSelectionScreen.js: "Essential ou Advanced?" e, so
// no Advanced, a escolha do layout inicial (Modern/Grid/Classic).
//
// Modulo proprio e fechado — estado, copia official, geometria do CSS
// (components-55.css:110-190 resolvida a 1920x1080), a quebra de texto que
// reflui idioma longo e as teclas Left/Right/Enter oficiais. O estado por
// perfil e a rota de primeira execucao (experienceModeRouting.js) ficam na
// subetapa 11.2; o app.c escolhe a TELA e chama _iniciar.
#ifndef NV_EXPERIENCIA_H
#define NV_EXPERIENCIA_H

#ifdef NV_TPK_NUVIO_HOME
#include <SDL2/SDL.h>
#include "text.h"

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

// Texto centralizado com quebra, compartilhado pelas duas telas de onboarding
// (a copia de qualquer idioma reflui dentro da largura oficial em vez de sair
// da tela). A quebra e a mesma do text.c (txt_token_tam/txt_largura). A altura
// volta em px: uma linha usa a altura real do glifo; varias usam `entrelinha`.
float experiencia_texto_altura(TxtEstilo estilo, const char *texto,
                               float largura, float entrelinha, int maxLinhas);
int   experiencia_texto_linhas(TxtEstilo estilo, const char *texto,
                               float largura, int maxLinhas);
float experiencia_texto_central(TxtEstilo estilo, const char *texto, float cx,
                                float y, float largura, float entrelinha,
                                int maxLinhas, int r, int g, int b, float alfa);

// --- SUBETAPA 11.2: ESTADO DO PERFIL E ROTA ----------------------------------
// O que o perfil guarda, como o web guarda por perfil (experienceModeStore.js
// e layoutPreferences.js): o modo (so ESSENTIAL/ADVANCED sao validos), se a
// pessoa despazou o setup inicial de addons, o layout oficial escolhido
// (modern/grid/classic) e se ja escolheu. Persistido em experiencia-p<N>.txt
// e espelhado nas features oficiais do blob de ajustes (`experience_settings`
// e `layout_settings`) por ajustes_aplicar_blob/ajustes_mesclar_blob.
enum { EXP_MODO_NENHUM = 0, EXP_MODO_ESSENCIAL = 1, EXP_MODO_AVANCADO = 2 };

// A rota de primeira execucao (experienceModeRouting.js resolveExperienceRoute):
// sem modo efetivo -> ESCOLHA (esta tela); Essential sem addon configurado
// LIGADO e sem desprezo -> ADDONS (o essentialAddonSetup official); resto ->
// HOME.
enum { EXP_ROTA_ESCOLHA = 0, EXP_ROTA_ADDONS = 1, EXP_ROTA_HOME = 2 };

// Le o estado do perfil (0: zera o estado em memoria). Quem chama e o app a
// cada abertura/troca de sessao de perfil (perfilAbrirSessao).
void experiencia_perfil_carregar(int perfil);

int  experiencia_modo(void);              // EXP_MODO_* (experienceModeStore)
int  experiencia_addon_desprezado(void);  // addonSetupSkipped
int  experiencia_layout_oficial(void);    // homeLayout: EXP_ESCOLHA_MODERNO/GRADE/CLASSICO ou NENHUMA
int  experiencia_layout_gravado(void);    // hasChosenLayout

// Aplica SO as chaves presentes no blob da conta; devolve quantas mudaram. As
// ausentes nao mexem no estado — a mesma regra das ~40 opcoes: chave ausente
// nao inventa escolha. Os ints `tem*` dizem quais vieram.
int  experiencia_conta_aplicar(int modo, int temModo, int desprezado, int temDesprezado,
                               int layout, int temLayout, int gravado, int temGravado);
// Settings changes only homeLayout/hasChosenLayout; preserves mode and setup state.
int  experiencia_layout_definir_settings(int layout);
// Settings switch changes only the current profile's mode; preserves layout
// and add-on setup state, and rolls back in memory if persistence fails.
int  experiencia_modo_definir_settings(int modo);

// chooseMode("ESSENTIAL") / chooseLayout(layout) OFICIAIS
// (experienceModeSelectionScreen.js:65-96): gravam o estado do perfil. O push
// das settings do perfil (sync_proteger_ajustes_locais) e de quem chama, no
// app — e a mesma porta que todo ajuste local desta TV usa.
void experiencia_escolher_essencial(void);
void experiencia_escolher_layout(int layout);

// resolveExperienceRoute (experienceModeRouting.js:5-23) com o estado deste
// perfil. O predigado nativo cobre so a metade "URL configurada LIGADA"
// (isAddonEnabled, addons_ativo sob a trava da lista): o lado "addons em
// cache" do web (getCachedInstalledAddons) nao tem loja nativa propria —
// lista so de desligados abre o setup, onde o oficial poderia ir para a Home
// pelo cache. Limite registrado, nao um equivalente.
int  experiencia_rota(void);
#endif

#endif
