// TELA "ADD-ON ORDER" (checkpoint 15) — o equivalente nativo de
// js/ui/screens/plugin/addonOrderScreen.js, atrás de NV_TPK_NUVIO_HOME: a
// lista dos addons LIGADOS na ordem em que sao consultados, a sessao de
// reordenar (o TvReorderList oficial: OK comeca, OK de novo salva) e o
// cancelamento exato pelo Back.
//
// A PERSISTENCIA E O STORE NATIVO DA ORDEM DOS ADDONS: a configuracao do
// fontefalha (fontefalha.c — a mesma que a folha "Ordem dos add-ons" dos
// Ajustes edita, ajustes.c:faMover), chaveada pelo hash da base
// (fontefalha_addon_chave). O oficial grava setAddonOrder na lista local do
// perfil e avisa os ouvintes; o nativo usa esta ordem para a politica de fonte
// (rank/retry) e para o desempate da exibicao de streams
// (fontefalha.c:424, streams.c:816).
//
// A EDICAO E TRANSACIONAL, como o setAddonOrder oficial: mover na sessao mexe
// so na previa em memoria; a ordem gravada (e a prioridade de fontes) so muda
// no Enter, quando as linhas visiveis preenchem as MESMAS vagas que ja tinham
// no store (as desligadas/antigas ficam no lugar). O Back restaura o snapshot
// exato sem uma escrita; se a gravacao do confirmar falhar, as trocas ja
// publicadas sao desfeitas na ordem inversa e a previa volta.
//
// O QUE NAO TEM PORTA NATIVA, registrado e nao aproximado:
//   - a ordem da LISTA de addons (a que a descoberta percorre para consultar)
//     vem da conta (addons_definir_lista) e nao tem escritor local; empurrar
//     de volta nao existe (o sync so puxa). Esta tela edita a ordem local do
//     fontefalha, que e a ordem que o app de fato usa para priorizar fontes.
//   - addonRepository.canEdit (perfis que usam os addons do perfil principal)
//     nao existe no nativo: cada perfil tem a propria lista e a propria
//     configuracao; a tela e sempre editavel.
//   - a versao do addon ("v1.2.3") vem do ultimo manifesto lido
//     (addons_versao_manifesto); sem manifesto a linha some, como no oficial.
//   - isSavingOrder (o oficial engole as teclas durante o setAddonOrder
//     assincrono): a gravacao nativa e sincrona no Enter, entao nao ha janela
//     assincrona para engolir. A sessao e previa ate confirmar.
#ifndef NV_ORDEMADDONS_H
#define NV_ORDEMADDONS_H

#ifdef NV_TPK_NUVIO_HOME
#include <SDL2/SDL.h>

// mount. Sempre abre (o oficial nao tem portao de modo nesta tela).
int  ordemaddons_iniciar(void);
void ordemaddons_evento(const SDL_Event *e);
void ordemaddons_atualizar(float dt, Uint32 agora);
void ordemaddons_desenhar(Uint32 agora);

// Back consumido pela tela: fora da sessao o Back e da rota (o app devolve a
// TELA_ADDONS); dentro da sessao CANCELA e e consumido (consumeBackRequest).
int  ordemaddons_quer_sair(void);

// --- modelo (o snapshot da montagem, como o loadAddons/render oficial) ------
// So os addons LIGADOS (getInstalledAddons sem includeDisabled), na ordem da
// configuracao do fontefalha.
int         ordemaddons_itens_n(void);
const char *ordemaddons_item_chave(int i);   // hash do fontefalha (NULL fora)
const char *ordemaddons_item_nome(int i);    // h2 do cartao (NULL fora)
const char *ordemaddons_item_versao(int i);  // "v1.2.3" do manifesto ou "" (NULL fora)

// --- foco (focusIndex singleton: sobrevive ao unmount, applyFocus grampa) ---
int  ordemaddons_foco(void);

// --- sessao de reordenacao (reorderSession.js / TvReorderList) --------------
int  ordemaddons_em_sessao(void);
int  ordemaddons_sessao_linha(void);   // a linha em sessao (-1 fora)

// --- copia official (fallbacks em ingles do proprio arquivo; CLONE-01) -----
const char *ordemaddons_titulo(void);     // h1
const char *ordemaddons_subtitulo(void);  // p
const char *ordemaddons_vazio(void);      // .catalog-order-empty
#endif

#endif
