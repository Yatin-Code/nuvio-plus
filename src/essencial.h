// TELA DE SETUP INICIAL DE ADDONS DO ESSENTIAL (checkpoint 13) — o equivalente
// nativo de js/ui/screens/onboarding/essentialAddonSetupScreen.js: a primeira
// execucao do perfil Essential sem addon configurado (experienceModeRouting.js
// resolveExperienceRoute:13-20) abre "Set up your add-ons" com dois cartoes —
// "Manage from phone", que abre a rota plugin oficial (TELA_ADDONS, 12.1), e
// "Continue for now", que despreza o setup e vai para a home.
//
// Modulo proprio e fechado, no padrao da tela de escolha (experiencia.c): a
// casca visual e a mesma (.experience-mode-screen/.experience-mode-card,
// components-55.css:110-190 — o modificador .essential-addon-setup nao
// acrescenta CSS), a copia sao os fallbacks em ingles do proprio arquivo
// official, e o finish(skipped) fica com o app — a gravacao do desprezo no
// perfil (o addonSetupSkipped do experienceModeStore.js, pela porta
// experiencia_conta_aplicar) e o push das settings do perfil
// (sync_proteger_ajustes_locais) sao de quem chama, no app.c.
#ifndef NV_ESSENCIAL_H
#define NV_ESSENCIAL_H

#ifdef NV_TPK_NUVIO_HOME
#include <SDL2/SDL.h>

// Os dois destinos do finish(skipped) official
// (essentialAddonSetupScreen.js:41-49): addons -> Router.navigate("plugin",
// {essentialSetup:true}); skip -> home com {forceReload:true},
// {replaceHistory:true, skipStackPush:true}.
enum { ESS_ESCOLHA_ADDONS = 0, ESS_ESCOLHA_PULAR = 1 };

void essencial_iniciar(void);                // mount: foco = 0 (setInitialFocus)
void essencial_evento(const SDL_Event *e);   // Left/Right/Enter oficiais
void essencial_desenhar(Uint32 agora);

// Estado, para o roteador do app e para os testes.
int  essencial_foco(void);         // indice do cartao focado
int  essencial_escolhido(void);    // 1 quando o OK de um cartao fechou a tela
int  essencial_escolha(void);      // ESS_ESCOLHA_* da escolha fechada

// Copia official (os fallbacks em ingles de essentialAddonSetupScreen.js,
// como o CLONE-01 fez: nenhuma destas chaves existe em idioma_tab.h). O cartao
// de continuar repete a chave essential_addon_setup_subtitle do paragrafo com
// OUTRO fallback — e o fallback que manda no nativo.
const char *essencial_titulo(void);         // h1
const char *essencial_subtitulo(void);      // p
const char *essencial_cartao_nome(int i);   // strong do cartao i
const char *essencial_cartao_sub(int i);    // span do cartao i
#endif

#endif
