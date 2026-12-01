// TELA "REORDER HOME CATALOGS" (checkpoint 14) — o equivalente nativo de
// js/ui/screens/plugin/catalogOrderScreen.js, atrás de NV_TPK_NUVIO_HOME: o
// título e o subtítulo oficiais, a lista de cartões (cópia à esquerda,
// controles à direita — a ação de reordenar e o liga/desliga), a sessão de
// reordenação com confirmação/cancelamento e a persistência pela tabela
// fileiras (o store nativo da ordem da home). Entra pela linha "Reorder home
// catalogs" da rota plugin (addonsui.c, Advanced) e o Back devolve a ela.
//
// A PERSISTÊNCIA É A TABELA NATIVA, NÃO A DA CONTA. HomeCatalogStore grava
// {order, disabled, customTitles} por perfil e empurra via
// HomeCatalogSettingsSyncService. O nativo não tem esse caminho de escrita de
// propósito (a trava está no topo de catordem.h e fileiras.h: a lista que a
// TV enxerga é menor que a real, e empurrar de volta apagaria a configuração
// da pessoa nos outros aparelhos — medido {"localItems":54,"remoteItems":43}).
// Então: order+disabled vivem em fileirasui-p<N>.txt (fil_mover/fil_remover/
// fil_alternar) e NADA sobe. O que não tem porta nativa fica registrado como
// lacuna nos comentários de cada pedaço, sem aproximação.
#ifndef NV_CATALOGOS_H
#define NV_CATALOGOS_H

#ifdef NV_TPK_NUVIO_HOME
#include <SDL2/SDL.h>

// mount. Devolve 1 quando a tela abriu; 0 quando o modo Essential mandou de
// volta (o mount oficial faz Router.navigate("plugin", {replaceHistory:true,
// skipStackPush:true}, catalogOrderScreen.js:42-44) — a rota plugin, que
// nativamente é a TELA_ADDONS de sempre).
int  catalogos_iniciar(void);
void catalogos_evento(const SDL_Event *e);
void catalogos_atualizar(float dt, Uint32 agora);
void catalogos_desenhar(Uint32 agora);

// Back consumido pela tela: fora da sessão de reordenar o Back é da rota
// (o app devolve à TELA_ADDONS). Dentro da sessão o Back CANCELA e é
// consumido (consumeBackRequest oficial) — quer_sair não sobe.
int  catalogos_quer_sair(void);

// --- modelo (o snapshot da montagem, como o collectModel oficial) ----------
// A ordem da lista é a ordem da tabela fileiras restrita às linhas de
// coleção e de catálogo — as linhas do app ("Continuar assistindo" e cia.)
// não entram, porque a lista oficial não as tem.
int         catalogos_itens_n(void);
const char *catalogos_item_chave(int i);    // a chave da fileira (NULL fora)
const char *catalogos_item_titulo(int i);   // h2 do cartão (NULL fora)
const char *catalogos_item_sub(int i);      // addon ou "N folders" (NULL fora)
int         catalogos_item_oculta(int i);   // "Disabled on Home"
int         catalogos_item_colecao(int i);  // linha de coleção
int         catalogos_item_tem_reorder(int i); // a col 0 existe nesta linha

// --- foco ------------------------------------------------------------------
// O foco é singleton como o do oficial (focusRow/focusCol vivem além do
// unmount; normalizeFocus grampa para o que existe na montagem).
int  catalogos_foco_linha(void);
int  catalogos_foco_col(void);     // 0 = reordenar, 1 = Enable/Disable

// --- sessão de reordenação (reorderSession.js) ------------------------------
int  catalogos_em_sessao(void);        // 1 com uma linha em reordenação
int  catalogos_sessao_linha(void);     // a linha em sessão (-1 fora)

// --- aviso (o toast do pino, catalog_order_pin_to_move_toast) --------------
const char *catalogos_aviso(void);     // o texto em cena, ou NULL
const char *catalogos_aviso_pino(void); // a cópia oficial do toast

// --- cópia official (fallbacks em inglês do próprio arquivo; CLONE-01) -----
const char *catalogos_titulo(void);    // h1
const char *catalogos_subtitulo(void); // p
const char *catalogos_vazio(void);     // .catalog-order-empty
#endif

#endif
