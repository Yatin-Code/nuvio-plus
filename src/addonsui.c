#include "addonsui.h"
#include "idioma.h"
#include "descoberta.h"
#include "addons.h"
#include "gfx.h"
#include "text.h"
#include "layout.h"
#include "anim.h"
#include "sync.h"
#include "ajustes.h"
#include "ilha.h"
#include "sessao.h"
#include "fontefalha.h"
#include "streams.h"
#include <stdio.h>
#include <string.h>

#define LINHA_H   96.0f
#define LINHA_GAP  8.0f
#define LISTA_X   ajustes_conteudo_x()
#define LISTA_W  1120.0f
#define TOPO     (NV_MARGEM_Y + 118.0f)
#define BASE     (NV_TELA_H - NV_MARGEM_Y - 48.0f)
#define RAIO       0.13f

#ifdef NV_TPK_NUVIO_HOME
// --- 12.1: A ROTA `plugin` OFICIAL (js/ui/screens/plugin/pluginScreen.js) ----
// Com a flag, TELA_ADDONS e a rota plugin do app oficial e a lista Glass fica
// para o Legacy. O estado abaixo e o do PluginScreen: linha focada, overlay do
// QR, saida (Router.back = voltar a Ajustes, caminho de app.c:5637) e o
// refresh inicial agendado (scheduleInitialRefresh, 350+80 ms).
//
// A COPIA das linhas e a oficial PT-BR via i18n() (P12/P13 do audit de
// 2026-12-09; EN em idioma_tab.h). Status e "Add-on order" ficam em ingles:
// o proprio oficial os tem so em ingles (pluginScreen.js:76-91,
// values/strings.xml:1386-1388).
#include "experiencia.h"

#define ADD_URL_CELULAR   "https://nuvio.tv/account?tab=addons"
#define ADD_ENTRA_MS      430u   // ADDONS_ROUTE_ENTER_DURATION_MS + 80
#define ADD_ENTRA_JANELA  2000u  // o cleanup oficial cancela o timer ao sair da
                                 // rota; disparos DEPOIS dessa janela do mount
                                 // expiram em vez de sair tarde
#define ADD_FADE_MS       350u   // .nuvio-route-fade-enter (components-19.css):
                                 // 350ms cubic-bezier(0.4, 0, 0.2, 1), opacity
                                 // 0 -> 1 on every mount of the route

// The route-fade easing, evaluated exactly: solve x(t) for the given time
// fraction (bisection; x(t) is monotone for these control points) and return
// y(t). Clamped outside [0,1].
static float addonsui_fade_curva(float x) {
  float lo = 0.0f, hi = 1.0f, t = 0.5f;
  int i;
  if (x <= 0.0f) return 0.0f;
  if (x >= 1.0f) return 1.0f;
  for (i = 0; i < 24; i++) {
    float u = 1.0f - t;
    float bx = 3.0f * u * u * t * 0.4f + 3.0f * u * t * t * 0.2f + t * t * t;
    if (bx < x) lo = t; else hi = t;
    t = (lo + hi) * 0.5f;
  }
  { float u = 1.0f - t;
    return 3.0f * u * t * t + t * t * t; }   // y1 = 0, y2 = 1
}
// Route-fade alpha at `agora` for a mount at `entrada` (wrap-safe unsigned
// elapsed). Reduced motion (and the official performance-constrained fast
// path, components-44.css) enters instantly.
static float addonsui_fade_alfa(unsigned entrada, unsigned agora, int reduzida) {
  unsigned decorridos = agora - entrada;
  if (reduzida || decorridos >= ADD_FADE_MS) return 1.0f;
  return addonsui_fade_curva((float)decorridos / (float)ADD_FADE_MS);
}

static int      ofAberto, ofLinha, ofOverlay, ofSair;
static unsigned ofEntradaAs;     // tick do MOUNT (nao o prazo): o refresh
                                 // inicial dispara quando agora - entrada
                                 // alcaca 430 ms — diferenca sempre para
                                 // frente, wrap-safe como os timers do app
static unsigned ofFadeAs;        // tick do mount da rota (route-fade enter)
static int      ofEntradaPendente;  // o refresh inicial ainda deve partir;
                                    // separado do tick, pois SDL_GetTicks()
                                    // pode ser 0 legitimo no mount
static int      ofRefreshReconcilar;   // refresh explicito ACEITO
static int      ofRefreshViPedido;     // viu o pedido do puxar em ar (o edge
                                       // manualPedido 1->0 e o fim dele)
static int      ofPediuCatalogos;      // Enter na linha reorder_home_catalogs
                                       // (o Router.navigate("catalogOrder")
                                       // oficial; o app.c consome e abre)
static int      ofPediuOrdem;          // Enter na linha open_addon_order
                                       // (o Router.navigate("addonOrder")
                                       // oficial; o app.c consome e abre)
static int      ofPediuColecoes;       // Enter na linha Collections (23)
#ifdef NV_TESTE_HOME
static int      ofTesteReconcilias;    // host test: o ciclo de descoberta nao
#endif                                 // roda fora do aparelho

static int ofEssencial(void) { return experiencia_modo() == EXP_MODO_ESSENCIAL; }

int  addonsui_oficial(void) { return ofAberto; }
// As linhas ficam DEPENDENTES DO MODO (pluginScreen.js:285-342): o Essential
// so renderiza manage_from_phone e o refresh (data-row 1); o Advanced
// acrescenta reorder_home_catalogs (data-row 1), open_addon_order (2),
// Collections (3) e refresh (4).
int  addonsui_linhas(void) { return ofEssencial() ? 2 : 5; }
int  addonsui_overlay(void) { return ofOverlay; }
int  addonsui_linha_foco(void) { return ofLinha; }   // a linha focada da rota
                                                     // (o addonsui_foco e Glass)
int  addonsui_pediu_catalogos(void) { int v = ofPediuCatalogos; ofPediuCatalogos = 0; return v; }
int  addonsui_pediu_ordem(void) { int v = ofPediuOrdem; ofPediuOrdem = 0; return v; }
int  addonsui_pediu_colecoes(void) { int v = ofPediuColecoes; ofPediuColecoes = 0; return v; }

const char *addonsui_url_celular(void) { return ADD_URL_CELULAR; }

// buildSyncStatusText (pluginScreen.js:76-91): a MESMA ordem de casos.
const char *addonsui_status_de(int rodando, int autenticado, int falhou, int nAddons) {
  if (rodando) return "Syncing addons...";
  if (!autenticado) return "Sign in on your phone to link addons.";
  if (falhou) return "Couldn't reach the addon service. Check the TV internet connection and try Refresh.";
  if (nAddons > 0) return "Addons are up to date.";
  return "No addons linked yet. Add them on your phone, then press Refresh.";
}
// O estado vivo: syncing = puxar manual no ar; erro = o ULTIMO ciclo falhou
// (sync_estado, que nao consome — o aviso da ilha fica de pe); o resto pela
// conta. O lado `error` do LibrarySyncService e o resultado do puxar; nativo,
// o ciclo inteiro e o que falha junto.
const char *addonsui_status_texto(void) {
  return addonsui_status_de(sync_manual_addons_rodando(), sessao_logada(),
                            sync_estado() == SYNC_FALHOU, addons_n());
}

// O strong da linha do refresh troca sozinho enquanto o puxar corre (render
// do oficial). A linha do refresh e a ULTIMA: 1 no Essential, 4 no Advanced
// (pluginScreen.js:285-342). As novas linhas correspondem a reorder_home_catalogs,
// open_addon_order e Collections.
const char *addonsui_linha_titulo(int i) {
  int refresh = addonsui_linhas() - 1;
  if (i < 0 || i >= addonsui_linhas()) return NULL;
  if (i == 0) return i18n("Gerenciar pelo celular");
  if (i == 1 && i != refresh) return i18n("Reordenar Tela inicial");
  if (i == 2 && i != refresh) return "Add-on order";
  if (i == 3 && i != refresh) return i18n("Coleções");
  if (i == refresh) return sync_manual_addons_rodando() ? i18n("Atualizando…") : i18n("Atualizar addons");
  return NULL;
}
const char *addonsui_linha_sub(int i) {
  int refresh = addonsui_linhas() - 1;
  if (i < 0 || i >= addonsui_linhas()) return NULL;
  if (i == 0) return ofEssencial()
    ? i18n("Leia o código QR para gerenciar addons pelo celular")
    : i18n("Escaneie um QR para gerenciar addons, catálogos e coleções pelo celular");
  if (i == 1 && i != refresh)
    return i18n("Controla a ordem dos catálogos e coleções na Tela inicial (Clássico + Moderno + Grade)");
  if (i == 2 && i != refresh)
    return "Controls which add-on is asked for sources first.";
  if (i == 3 && i != refresh) return i18n("Agrupe catálogos em pastas na tela inicial");
  if (i == refresh) return i18n("Busca mudanças recentes para este perfil");
  return NULL;
}
const char *addonsui_qr_instrucao(void) {
  return ofEssencial()
    ? i18n("Leia com o celular para gerenciar Addons")
    : i18n("Escaneie com seu celular para gerenciar addons, catálogos e coleções");
}

// OS ICONES de cada linha, no padrao da substituicao registrada do 12.1
// (ajustes_ux_ilha.inc:2303-2305: a pasta nao tem os glifos do oficial, a
// troca e registrada, nao equivalente). tune -> aj_sliders-horizontal,
// swap_vert -> aj_arrow-up-down, folder_open (pluginScreen.js:322) ->
// aj_folders, e o chevron_right do tail -> aj_chevron-right;
// o refresh mantem o par do 12.1
// (aj_rotate-cw, com aj_loader enquanto o puxar corre). O desenho da ilha
// escolhe por indice (:2434-2449) — quando o passo dele entrar, e estes
// acessores que mandam.
const char *addonsui_linha_icone(int i) {
  int refresh = addonsui_linhas() - 1;
  if (i == 0) return "aj_puzzle";
  if (i == refresh) return sync_manual_addons_rodando() ? "aj_loader" : "aj_rotate-cw";
  if (i == 1) return "aj_sliders-horizontal";
  if (i == 2) return "aj_arrow-up-down";
  if (i == 3 && i != refresh) return "aj_folders";
  return "aj_rotate-cw";
}
const char *addonsui_linha_tail(int i) {
  int refresh = addonsui_linhas() - 1;
  if (i == 0) return "aj_smartphone";
  if (i == 1 && i != refresh) return "aj_chevron-right";
  if (i == 2 && i != refresh) return "aj_chevron-right";
  if (i == 3 && i != refresh) return "aj_chevron-right";
  return "aj_rotate-cw";
}

// refresh_addons (pluginScreen.js:107-127): puxar a conta agora e, no fim do
// ciclo, reconciliar (refreshInstalledAddons + clearCache oficial = o par
// desc_tirar_fileiras/desc_repetir que a saida da lista Glass ja usa). Sem
// conta o puxar nativo nao parte, entao nao ha reconcile: nada mudou.
static void ofRefresh(void) {
  if (sync_manual_addons_rodando()) return;   // official `if (this.syncing) return`
  if (sync_manual_addons() != 1) return;
  // o aceite pode nao ter partido (fio do sync morto, freio de nuvem): se
  // nada vai rodar, nada ha a reconciliar no fim
  if (!sync_manual_addons_rodando()) return;
  ofRefreshReconcilar = 1;
  ofRefreshViPedido = 0;
}

// onKeyDown oficial (pluginScreen.js:460-509): overlay aberto, so Voltar e OK
// (fecham); fora dele, Voltar sai, 38/40 movem a linha com batida na borda
// (sem volta), 37/39 nao fazem nada (uma coluna) e o OK aciona a linha.
static void ofEvento(const SDL_Event *e) {
  SDL_Keycode k;
  if (e->type != SDL_KEYDOWN) return;
  k = e->key.keysym.sym;
  if (ofOverlay) {
    if (k == SDLK_AC_BACK || k == SDLK_ESCAPE || k == SDLK_BACKSPACE ||
        k == SDLK_RETURN || k == SDLK_KP_ENTER) ofOverlay = 0;
    return;
  }
  if (k == SDLK_AC_BACK || k == SDLK_ESCAPE || k == SDLK_BACKSPACE) {
    ofSair = 1;
    ofEntradaPendente = 0;   // cleanup oficial: o timer morre com a rota
    ofEntradaAs = 0;
    return;
  }
  switch (k) {
    case SDLK_UP:   if (ofLinha > 0) ofLinha--; break;
    case SDLK_DOWN: if (ofLinha < addonsui_linhas() - 1) ofLinha++; break;
    case SDLK_LEFT: case SDLK_RIGHT: break;
    case SDLK_RETURN: case SDLK_KP_ENTER:
      if (ofLinha == 0) ofOverlay = 1;   // manage_from_phone -> openQrOverlay
      else if (ofLinha == addonsui_linhas() - 1) ofRefresh();  // refresh_addons
      else if (ofLinha == 1) ofPediuCatalogos = 1;  // reorder_home_catalogs -> catalogOrder
      else if (ofLinha == 2) ofPediuOrdem = 1;      // open_addon_order -> addonOrder
      else if (ofLinha == 3) ofPediuColecoes = 1;   // collections
      break;
    default: break;
  }
}

// scheduleInitialRefresh (pluginScreen.js:33-44) e o finally do refresh
// explicito (pluginScreen.js:113-126). O refresh inicial dispara UMA vez entre
// 430 e 2000 ms do mount, se a rota continua no ar: a diferenca e sempre para
// frente (agora - entrada), wrap-safe como todo timer SDL do app.
//
// O finally oficial reconcilia QUANDO o puxar acaba, bem ou mal. O fim dele e
// o edge manualPedido 1->0; ver o pedido em ar (rodando) e obrigatorio — ele
// nasce setado na hora do aceite — e o bloco corre enquanto ele vive, sem
// desvio: FALHOU reconcila igual (removeFileirasDeAddonsAusentes roda no
// finally, nao no sucesso). Sem ciclo visto, o pedido ainda nem partiu.
static void ofAtualizar(Uint32 agora) {
  if (ofEntradaPendente && agora - ofEntradaAs >= ADD_ENTRA_MS) {
    unsigned decorrido = agora - ofEntradaAs;
    ofEntradaPendente = 0;
    ofEntradaAs = 0;
    if (decorrido < ADD_ENTRA_JANELA &&
        sessao_logada() && !sync_manual_addons_rodando())
      sync_manual_addons();
  }
  if (ofRefreshReconcilar) {
    if (sync_manual_addons_rodando()) ofRefreshViPedido = 1;
    else if (ofRefreshViPedido) {
      ofRefreshReconcilar = 0;
      ofRefreshViPedido = 0;
#ifdef NV_TESTE_HOME
      ofTesteReconcilias++;   // o ciclo de descoberta nao roda no teste de hospedeiro
#else
      desc_tirar_fileiras_de_addons_ausentes();
      desc_repetir();
#endif
    }
  }
}
#endif

static int   foco, sair, pediuRelogio, aoVivo;
// 1 quando alguem ligou ou desligou algum addon nesta visita. Ver a nota em
// addonsui_quer_sair.
static int   mexeu;
static float scrollY;
static float animFoco[128];

void addonsui_abrir(void) {
#ifdef NV_TPK_NUVIO_HOME
  // 12.1: com a flag, TELA_ADDONS E a rota plugin oficial. mount
  // (pluginScreen.js:38-48): modelo coletado no desenho, overlay fechado e —
  // so com conta — o refresh inicial agendado. A sonda de manifestos da lista
  // Glass nao roda aqui: a rota oficial nao mostra capacidades.
  //
  // 14: o foco NAO recomeca — o mount oficial guarda o contentRow/contentCol
  // da tela (singleton, :40-41) e o normalizeFocus (:133-137) grampa para uma
  // linha que exista. Reabrir depois de ordenar catalogos recai na MESMA
  // linha; uma linha que deixou de existir (o modo trocou) cai na 0.
  ofAberto = 1; ofOverlay = 0; ofSair = 0;
  ofRefreshReconcilar = 0; ofRefreshViPedido = 0;
  ofPediuCatalogos = 0;
  ofPediuOrdem = 0;
  ofPediuColecoes = 0;
  if (ofLinha >= addonsui_linhas() || ofLinha < 0) ofLinha = 0;
  ofEntradaPendente = sessao_logada();
  ofEntradaAs = ofEntradaPendente ? SDL_GetTicks() : 0;
  ofFadeAs = SDL_GetTicks();   // pluginRouteEnterPending: fade a cada mount
  return;
#endif
  aoVivo = 0; foco = 0; sair = 0; pediuRelogio = 0; mexeu = 0; scrollY = 0.0f;
  // Sonda aqui e nao no arranque: sao N viagens de rede, e elas so interessam
  // a quem abriu esta tela. Quem ja respondeu nao e consultado de novo.
  addons_sondar_manifestos();
}

// LIGAR UM ADDON SO VALIA NA PROXIMA ABERTURA DO APP, e o relato foi esse:
// "se eu tiver com os addons desativados e ativar, eles nao ativam; tenho que
// fechar o app e abrir de novo".
//
// addons_alternar muda a lista em memoria; a mudanca e so DESTA TV (#360 mao
// unica): o proximo pull traz a lista da conta por cima. Nenhum dos dois refaz
// a descoberta. Sem um ciclo novo, os manifestos nao sao lidos de novo e a
// home continua com os catalogos do conjunto antigo. desc_repetir() e quem
// refaz o ciclo inteiro, que e o que esta troca exige de verdade: ler
// manifesto de addon que acabou de entrar nao e reordenar fileira.
//
// NA SAIDA DA TELA, e nao a cada tecla: quem liga cinco addons de uma vez paga
// um ciclo e nao cinco. O ciclo leva ~20 s nesta TV, entao a diferenca nao e
// teorica.
int addonsui_quer_sair(void) {
#ifdef NV_TPK_NUVIO_HOME
  // A rota oficial nao alterna nada na TV (gerir e no celular), sem ciclo na
  // saida; o cleanup oficial (pluginScreen.js:513-518) para aqui.
  if (ofAberto || ofSair) { int v = ofSair; ofSair = 0; if (v) ofAberto = 0; return v; }
#endif
  if (sair && mexeu) { mexeu = 0; desc_tirar_fileiras_de_addons_ausentes(); desc_repetir(); }
  return sair;
}

int addonsui_pediu_relogio(void) { int v = pediuRelogio; pediuRelogio = 0; return v; }

// SINCRONIZAR ADDONS (#360): a linha apos os addons (foco == n). Pede a volta
// da conta ja, pelo mesmo ciclo de sempre (sync.c, fora do fio do quadro); o
// resultado vira aviso da ilha (ilhasinais.c). Sem conta nao ha o que puxar: a
// linha explica em vez de sumir.
static void sincronizar(void) {
  if (!sessao_logada()) {
    ilha_avisar("sync-addons", ILHA_INFO, "aj_rotate-cw",
                i18n("Entre na conta Nuvio para sincronizar os addons."), 4000u, 0);
    return;
  }
  if (sync_manual_addons_rodando()) return;   // ja no ar: o botao nao empilha
  sync_manual_addons();
}

int addonsui_ao_vivo(void) { return aoVivo; }
int addonsui_addon_ao_vivo(int i) {
  char chave[FONTEFALHA_CHAVE];
  fontefalha_addon_chave(addons_base(i), chave, sizeof chave);
  return fontefalha_addon_ao_vivo(chave);
}
static void alternarAoVivo(int i) {
  char chave[FONTEFALHA_CHAVE];
  fontefalha_addon_chave(addons_base(i), chave, sizeof chave);
  if (!fontefalha_addon_definir_ao_vivo(chave, !fontefalha_addon_ao_vivo(chave))) {
    ilha_avisar("addon-live", ILHA_INFO, "aj_puzzle",
                i18n("Não foi possível agora. Tente novamente."), 4000u, 0);
    return;
  }
  stream_filtro_atualizar();
}
void addonsui_evento(const SDL_Event *e) {
#ifdef NV_TPK_NUVIO_HOME
  if (ofAberto) { ofEvento(e); return; }
#endif
  int n = addons_n();
  int ultimo = aoVivo ? (n > 0 ? n - 1 : 0) : n + 1;
  if (foco > ultimo) foco = ultimo;
  pediuRelogio = 0;
  if (e->type != SDL_KEYDOWN) return;
  switch (e->key.keysym.sym) {
    case SDLK_UP:     if (foco > 0) foco--; else pediuRelogio = 1; break;
    case SDLK_DOWN:   if (foco < ultimo) foco++; break;
    case SDLK_RETURN: case SDLK_KP_ENTER:
      if (aoVivo) { if (foco < n) alternarAoVivo(foco); break; }
      if (foco == n) { sincronizar(); break; }
      if (foco == n + 1) { aoVivo = 1; foco = 0; scrollY = 0; break; }
      if (n > 0) { addons_alternar(foco); mexeu = 1; }
      break;
    case SDLK_AC_BACK: case SDLK_ESCAPE: case SDLK_BACKSPACE: case SDLK_LEFT:
      if (aoVivo) { aoVivo = 0; foco = n + 1; scrollY = 0; }
      else sair = 1;
      break;
    default: break;
  }
}

// PONTEIRO (#99): a linha sob o cursor ganha o foco (a mesma variavel das
// setas). O desenho mora em ajustes_ux_ilha.inc (ajSubLista).
void addonsui_ponteiro(int i, int b) {
  (void)b;
#ifdef NV_TPK_NUVIO_HOME
  // PONTEIRO na rota oficial: a linha sob o cursor, sem tocar o estado Glass.
  if (ofAberto) { if (i >= 0 && i < addonsui_linhas()) ofLinha = i; return; }
#endif
  int n = addons_n(), ultimo = aoVivo ? n - 1 : n + 1;
  if (sair || i < 0 || i > ultimo || i == foco) return;
  foco = i;
}
int addonsui_foco(void) { return foco; }

void addonsui_atualizar(float dt, Uint32 agora) {
#ifdef NV_TPK_NUVIO_HOME
  if (ofAberto) { ofAtualizar(agora); (void)dt; return; }
#endif
  int i, n = addons_n();
  float alvo;
  (void)agora;
  for (i = 0; i < n && i < 128; i++)
    animFoco[i] = anim_mola(animFoco[i], i == foco ? 1.0f : 0.0f, dt, NV_MOLA_FOCO);
  // Rolagem que mantem a linha focada dentro da area util, como em Ajustes.
  alvo = (float)foco * (LINHA_H + LINHA_GAP);
  if (alvo - scrollY > BASE - TOPO - LINHA_H) scrollY = alvo - (BASE - TOPO - LINHA_H);
  if (alvo - scrollY < 0.0f) scrollY = alvo;
}

// "catalogo · fontes · legendas" com o que o manifesto respondeu. Enquanto a
// sonda nao voltou, dizer "nao fornece" seria afirmar o que nao se sabe.
static const char *capacidades(int i) {
  static char buf[96];
  // CADA PEDACO PASSA POR i18n(): a linha montada ("Catálogo  ·  Fontes")
  // nunca casa com chave nenhuma, e foi assim que a tela de addons ficou em
  // portugues no meio da interface em ingles (captura de 16/09).
  if (!addons_sondado(i)) return i18n("conferindo o manifesto…");
  buf[0] = 0;
  if (addons_fornece(i, ADD_CATALOGO)) strcat(buf, i18n("Catálogo"));
  if (addons_fornece(i, ADD_STREAM)) {
    if (buf[0]) strcat(buf, "  ·  ");
    strcat(buf, i18n("Fontes"));
  }
  if (addons_fornece(i, ADD_LEGENDA)) {
    if (buf[0]) strcat(buf, "  ·  ");
    strcat(buf, i18n("Legendas"));
  }
  if (!buf[0]) snprintf(buf, sizeof buf, "%s", i18n("não fornece nada que este app use"));
  return buf;
}

// A TELA DE ADDONS NO GLASS UI (mockup de Ajustes, quadro "addons"): o mesmo
// arranjo de ilhas de Ajustes, desenhado por ajustes.c (que tem as pecas).
void addonsui_desenhar(Uint32 agora) {
  (void)agora;
#ifdef NV_TPK_NUVIO_HOME
  // 12.1: a rota plugin oficial (o desenho mora em ajustes_ux_ilha.inc, que
  // tem as pecas da ilha); o estado vivo e lido aqui, uma vez por quadro.
  if (ofAberto) {
    ajustes_desenhar_addons_oficial(ofLinha, ofOverlay, ofEssencial(), addons_n(),
                                    sync_manual_addons_rodando(),
                                    addonsui_status_texto(), addonsui_url_celular());
    // Route fade (13): the official enter animates the content opacity; the
    // settled route background is opaque #0d0d0d over the cleared frame, so
    // the same 350ms curve as a black veil reads identically frame by frame.
    { float alfa = addonsui_fade_alfa(ofFadeAs, agora,
                                      ajustes_animacoes_reduzidas());
      if (alfa < 1.0f)
        gfx_cor((GfxRect){0, 0, NV_TELA_W, NV_TELA_H}, 0.0f,
                0.0f, 0.0f, 0.0f, 1.0f - alfa); }
    return;
  }
#endif
  ajustes_desenhar_addons(foco);
}

#ifdef AJUSTES_TESTE
void addonsui_teste_foco(int f) { foco = f; }
#endif
