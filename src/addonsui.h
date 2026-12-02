// Lista de addons da conta: o que cada um fornece, e ligar/desligar aqui.
//
// POR QUE ESTA TELA EXISTE. A lista vinha da conta e era usada em silencio:
// nao havia como ver quais addons estao valendo, nem descobrir que um deles
// nao fornece legenda, nem desligar um que esta quebrando a busca de fontes —
// tudo isso exigia pegar o celular e abrir o app web.
//
// O QUE ELA MOSTRA E MEDIDO, NAO SUPOSTO: as capacidades saem do manifesto de
// cada addon (addons_sondar_manifestos). Enquanto a sonda nao respondeu, a
// linha diz "conferindo" em vez de afirmar o que ainda nao sabe.
#ifndef NV_ADDONSUI_H
#define NV_ADDONSUI_H
#include <SDL2/SDL.h>

void addonsui_abrir(void);
void addonsui_evento(const SDL_Event *e);
void addonsui_atualizar(float dt, Uint32 agora);
void addonsui_desenhar(Uint32 agora);
int  addonsui_quer_sair(void);
int  addonsui_pediu_relogio(void);
// Ponteiro (#99): foca a linha i (PonteiroFn). addonsui_foco para os testes.
void addonsui_ponteiro(int i, int b);
int  addonsui_foco(void);
int  addonsui_ao_vivo(void);
int  addonsui_addon_ao_vivo(int i);

#ifdef NV_TPK_NUVIO_HOME
// --- 12.1: A ROTA `plugin` OFICIAL (js/ui/screens/plugin/pluginScreen.js) ----
// Com a flag, TELA_ADDONS E a rota plugin do app oficial: painel centrado com
// as acoes (Manage from phone, Refresh), overlay do QR para gerir do celular e
// as teclas oficiais (pluginScreen.js:460-509). A lista Glass desta tela fica
// para o Legacy (sem flag) — a oficial gere addons pelo celular, nao na TV.
//
// O DESENHO da rota mora em ajustes_ux_ilha.inc (ajustes_desenhar_addons_oficial),
// que tem as pecas da ilha; o estado e tudo o que ha aqui.
int  addonsui_oficial(void);   // 1 com o shell official em cena (apos abrir)
int  addonsui_linhas(void);    // linhas focaveis: 2 no Essential (o oficial so
                               // tem manage + refresh, pluginScreen.js:342) e
                               // 3 no Advanced (entra a linha
                               // reorder_home_catalogs, :285-299; Add-on order
                               // e Collections sao os passos 15/23 e nao tem
                               // linha morta aqui)
int  addonsui_overlay(void);   // overlay do QR aberto (openQrOverlay oficial)
int  addonsui_linha_foco(void);  // a linha focada da rota oficial (o
                                 // addonsui_foco de cima e o foco da lista Glass)

// Enter na linha reorder_home_catalogs (só no Advanced): o pedido da rota
// oficial Router.navigate("catalogOrder") (pluginScreen.js:215-217). Leva o
// pedido e zera, como o pediu_relogio de cima. O app.c e quem abre a tela.
int  addonsui_pediu_catalogos(void);

// Enter na linha open_addon_order (só no Advanced): o pedido da rota oficial
// Router.navigate("addonOrder") (pluginScreen.js:218-226). Mesmo contrato do
// de cima; o app.c abre a tela e a consome.
int  addonsui_pediu_ordem(void);

// A URL do QR (PHONE_MANAGER_URL, pluginScreen.js:26).
const char *addonsui_url_celular(void);
// buildSyncStatusText (pluginScreen.js:76-91): a tabela oficial, pura para o
// teste; addonsui_status_texto le o estado vivo (sync/sessao/addons).
const char *addonsui_status_de(int rodando, int autenticado, int falhou, int nAddons);
const char *addonsui_status_texto(void);
// A copia das linhas e do overlay (os fallbacks em ingles do proprio arquivo,
// regra CLONE-01: nenhum tem chave em idioma_tab.h). `sub` da linha 0 e o
// lede do painel (o oficial reusa a mesma chave nas duas).
const char *addonsui_linha_titulo(int i);   // strong; NULL fora do intervalo
const char *addonsui_linha_sub(int i);      // small/lede; NULL fora
const char *addonsui_qr_instrucao(void);    // .addons-qr-instruction, por modo

// Os icones de cada linha (a substituicao registrada do 12.1, agora por modo:
// tune -> aj_sliders-horizontal e chevron_right -> aj_chevron-right na linha
// nova; o refresh mantem aj_rotate-cw/aj_loader). O desenho da ilha escolhe
// por indice — quando o passo dele entrar, sao estes acessores que mandam.
const char *addonsui_linha_icone(int i);    // o icone da esquerda
const char *addonsui_linha_tail(int i);     // o tail da direita

// Desenho da rota (definido em ajustes_ux_ilha.inc, dentro de ajustes.c):
// fundo #0d0d0d, painel 960 centrado, linhas de 144px e o overlay do QR
// (components-27.css:357-416 e components-28.css:71,264-370).
void ajustes_desenhar_addons_oficial(int linha, int overlay, int essencial,
                                     int nAddons, int rodando,
                                     const char *status, const char *url);
#endif

#endif
