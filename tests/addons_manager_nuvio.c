// CHECKPOINT 12.1 — a rota `plugin` oficial de Add-ons: o painel centrado com
// as linhas Manage from phone / Refresh, o overlay do QR para gerir do
// celular, o refresh agendado na entrada e as teclas oficiais
// (js/ui/screens/plugin/pluginScreen.js:16-54,155-228,252-390,394-510).
//
// ../src/addonsui.c e INCLUIDO pelo teste (alcancar as estaticas of* e o
// handler oficial); ../src/experiencia.c tambem (o modo Essencial/Avancado
// alimenta a copia; o padrao do app_experience). src/ajustes.c nao pode ser
// incluido (a tabela inteira de opcoes) — o tests/addons_manager_nuvio.sh o
// recompila POR MODO, porque o desenho oficial da rota vive la, em
// ajustes_ux_ilha.inc. O DESENHO nao roda aqui (precisa de GL): o que se testa
// e o estado, a copia e as teclas.
//
// NUVIO_DADOS APONTA PARA UMA PASTA TEMPORARIA, e o teste ABORTA se dados_dir()
// nao for exatamente ela (a regra de agenda.sh: um teste deste repositorio ja
// escreveu por cima dos dados reais do dono). Compilado com e sem
// NV_TPK_NUVIO_HOME: sem a flag, a lista Glass deste modulo tem de continuar
// exatamente como era.
#include "../src/experiencia.c"
#include "../src/addonsui.c"
#include "../src/ajustes.h"
#include "../src/addons.h"
#include "../src/dados.h"
#include "../src/sessao.h"
#include "../src/sync.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static SDL_Event tecla(SDL_Keycode k) {
  SDL_Event e;
  memset(&e, 0, sizeof e);
  e.type = SDL_KEYDOWN;
  e.key.keysym.sym = k;
  return e;
}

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
  // --- LEGACY: a lista Glass segue intacta (mesmo modulo, sem a flag) --------
  addonsui_abrir();
  assert(!addonsui_pediu_relogio());
  assert(addonsui_foco() == 0);
  { SDL_Event e = tecla(SDLK_DOWN); addonsui_evento(&e); }
  assert(addonsui_foco() == 1);          // n = 0: a linha Sincronizar
  { SDL_Event e = tecla(SDLK_UP); addonsui_evento(&e); }
  assert(addonsui_foco() == 0);
  { SDL_Event e = tecla(SDLK_UP); addonsui_evento(&e); }
  assert(addonsui_pediu_relogio() == 1); // a ilha do relogio Glass, de sempre
  { SDL_Event e = tecla(SDLK_AC_BACK); addonsui_evento(&e); }
  assert(addonsui_quer_sair() == 1);
  printf("addons_manager legacy: ok\n");
#else
  // --- OFICIAL: a rota plugin --------------------------------------------------
  // Perfil novo: nenhum modo gravado. isEssential oficial so vale com
  // ESSENTIAL (experienceModeStore.js:37-41): a copia vem na variante avancada.
  assert(experiencia_modo() == EXP_MODO_NENHUM);
  assert(!addonsui_oficial());
  addonsui_abrir();                       // mount (pluginScreen.js:38-48)
  assert(addonsui_oficial());
  // Advanced: reorder_home_catalogs (1), open_addon_order (2), Collections
  // (3), Refresh (4), wired to the collections route checkpoint.
  assert(addonsui_linhas() == 5);
  assert(!addonsui_overlay());
  assert(addonsui_linha_foco() == 0);
  assert(!addonsui_pediu_relogio());      // UP na borda NAO pede o relogio
  assert(!addonsui_pediu_catalogos());    // nada pedido ainda
  assert(!addonsui_pediu_ordem());
  assert(!addonsui_pediu_colecoes());

  // A URL do QR (PHONE_MANAGER_URL, pluginScreen.js:26)
  assert(!strcmp(addonsui_url_celular(), "https://nuvio.tv/account?tab=addons"));

  // A copia oficial via i18n (a chave e o PT-BR; o perfil do teste roda EN,
  // entao os acessores devolvem o EN oficial de idioma_tab.h), variante avancada
  // (fallbacks de pluginScreen.js:288-297,
  // :303-316, :326-342). Collections is the fourth action; refresh is last.
  assert(!strcmp(addonsui_linha_titulo(0), "Manage from phone"));
  assert(!strcmp(addonsui_linha_sub(0),
                 "Scan a QR code to manage addons, catalogs, and collections from your phone"));
  assert(!strcmp(addonsui_linha_titulo(1), "Reorder home catalogs"));
  assert(!strcmp(addonsui_linha_sub(1), "Controls catalog and collection row order on Home (Classic + Modern + Grid)"));
  assert(!strcmp(addonsui_linha_titulo(2), "Add-on order"));
  assert(!strcmp(addonsui_linha_sub(2), "Controls which add-on is asked for sources first."));
  assert(!strcmp(addonsui_linha_titulo(3), "Collections"));
  assert(!strcmp(addonsui_linha_sub(3), "Group catalogs into folders on your home screen"));
  assert(!strcmp(addonsui_linha_titulo(4), "Refresh Addons"));
  assert(!strcmp(addonsui_linha_sub(4), "Pull latest addon changes for current profile"));
  assert(!strcmp(addonsui_qr_instrucao(),
                 "Scan with your phone to manage addons, catalogs, and collections"));
  // Icones/tail das linhas novas, com as substituicoes registradas do 12.1
  assert(!strcmp(addonsui_linha_icone(1), "aj_sliders-horizontal"));   // tune
  assert(!strcmp(addonsui_linha_tail(1), "aj_chevron-right"));
  assert(!strcmp(addonsui_linha_icone(2), "aj_arrow-up-down"));         // swap_vert
  assert(!strcmp(addonsui_linha_tail(2), "aj_chevron-right"));
  assert(!strcmp(addonsui_linha_icone(3), "aj_folders"));
  assert(!strcmp(addonsui_linha_tail(3), "aj_chevron-right"));
  assert(!strcmp(addonsui_linha_icone(4), "aj_rotate-cw"));
  assert(!strcmp(addonsui_linha_tail(4), "aj_rotate-cw"));
  assert(!addonsui_linha_titulo(-1) && !addonsui_linha_titulo(5));
  assert(!addonsui_linha_sub(-1) && !addonsui_linha_sub(5));

  // buildSyncStatusText (pluginScreen.js:76-91): os cinco casos, na ordem
  assert(!strcmp(addonsui_status_de(1, 0, 0, 0), "Syncing addons..."));
  assert(!strcmp(addonsui_status_de(0, 0, 0, 0), "Sign in on your phone to link addons."));
  assert(!strcmp(addonsui_status_de(0, 1, 1, 0),
                 "Couldn't reach the addon service. Check the TV internet connection and try Refresh."));
  assert(!strcmp(addonsui_status_de(0, 1, 0, 3), "Addons are up to date."));
  assert(!strcmp(addonsui_status_de(0, 1, 0, 0),
                 "No addons linked yet. Add them on your phone, then press Refresh."));
  // Estado vivo sem conta: o texto de entrar na conta
  assert(!strcmp(addonsui_status_texto(), "Sign in on your phone to link addons."));

  // D-pad oficial (onKeyDown 488-495): 38/40 movem com batida na borda, sem
  // volta; 37/39 nao fazem nada (uma coluna); nada pede o relogio. A borda de
  // baixo agora e a linha 4 (o Advanced tem cinco linhas).
  { SDL_Event e = tecla(SDLK_UP); addonsui_evento(&e); }
  assert(addonsui_linha_foco() == 0 && !addonsui_pediu_relogio());
  { SDL_Event e = tecla(SDLK_DOWN); addonsui_evento(&e); }
  assert(addonsui_linha_foco() == 1);
  { SDL_Event e = tecla(SDLK_DOWN); addonsui_evento(&e); }
  assert(addonsui_linha_foco() == 2);
  { SDL_Event e = tecla(SDLK_DOWN); addonsui_evento(&e); }
  assert(addonsui_linha_foco() == 3);
  { SDL_Event e = tecla(SDLK_DOWN); addonsui_evento(&e); }
  assert(addonsui_linha_foco() == 4);
  { SDL_Event e = tecla(SDLK_LEFT); addonsui_evento(&e); }
  { SDL_Event e = tecla(SDLK_RIGHT); addonsui_evento(&e); }
  assert(addonsui_linha_foco() == 4 && !addonsui_quer_sair());
  { SDL_Event e = tecla(SDLK_UP); addonsui_evento(&e); }
  { SDL_Event e = tecla(SDLK_UP); addonsui_evento(&e); }
  { SDL_Event e = tecla(SDLK_UP); addonsui_evento(&e); }
  { SDL_Event e = tecla(SDLK_UP); addonsui_evento(&e); }
  assert(addonsui_linha_foco() == 0);

  // OK na linha 0: openQrOverlay (pluginScreen.js:166-169)
  { SDL_Event e = tecla(SDLK_RETURN); addonsui_evento(&e); }
  assert(addonsui_overlay() == 1);
  // Com o overlay, Voltar fecha e CONSUME o back (consumeBackRequest:494-499)
  { SDL_Event e = tecla(SDLK_AC_BACK); addonsui_evento(&e); }
  assert(!addonsui_overlay() && !addonsui_quer_sair());
  // As setas nao fazem nada com o overlay aberto (onKeyDown:461-472)
  { SDL_Event e = tecla(SDLK_RETURN); addonsui_evento(&e); }
  { SDL_Event e = tecla(SDLK_DOWN); addonsui_evento(&e); }
  assert(addonsui_overlay() == 1 && addonsui_linha_foco() == 0);
  // O OK (13) tambem fecha (onKeyDown:473-476)
  { SDL_Event e = tecla(SDLK_RETURN); addonsui_evento(&e); }
  assert(!addonsui_overlay());

  // OK na linha 1 (reorder_home_catalogs): o pedido da rota catalogOrder
  // (pluginScreen.js:215-217), que o app.c consome — nada abre aqui. Uma
  // leitura so: o edge e o pediu_relogio de cima.
  { SDL_Event e = tecla(SDLK_DOWN); addonsui_evento(&e); }
  assert(addonsui_linha_foco() == 1);
  { SDL_Event e = tecla(SDLK_RETURN); addonsui_evento(&e); }
  assert(addonsui_pediu_catalogos() == 1);
  assert(addonsui_pediu_catalogos() == 0);
  assert(!addonsui_quer_sair() && !addonsui_overlay());

  // OK na linha 2 (open_addon_order): o pedido da rota addonOrder
  // (pluginScreen.js:218-226), mesmo contrato de leitura unica.
  { SDL_Event e = tecla(SDLK_DOWN); addonsui_evento(&e); }
  assert(addonsui_linha_foco() == 2);
  { SDL_Event e = tecla(SDLK_RETURN); addonsui_evento(&e); }
  assert(addonsui_pediu_ordem() == 1);
  assert(addonsui_pediu_ordem() == 0);
  assert(!addonsui_pediu_catalogos() && !addonsui_quer_sair());

  // OK em Collections emite um pedido de rota independente do estado da conta.
  { SDL_Event e = tecla(SDLK_DOWN); addonsui_evento(&e); }
  assert(addonsui_linha_foco() == 3);
  { SDL_Event e = tecla(SDLK_RETURN); addonsui_evento(&e); }
  assert(addonsui_pediu_colecoes() == 1);
  assert(addonsui_pediu_colecoes() == 0);
  addonsui_abrir(); // Back from Collections remounts the route at row 3.
  assert(addonsui_linha_foco() == 3);
  { SDL_Event e = tecla(SDLK_DOWN); addonsui_evento(&e); }
  assert(addonsui_linha_foco() == 4);
  // Refresh sem conta: o puxar nativo nao parte, nada em ar.
  { SDL_Event e = tecla(SDLK_RETURN); addonsui_evento(&e); }
  assert(!sync_manual_addons_rodando());

  // Voltar sem overlay: Router.back; a segunda leitura nao repete e o shell
  // sai do ar (cleanup oficial para o timer)
  { SDL_Event e = tecla(SDLK_AC_BACK); addonsui_evento(&e); }
  assert(addonsui_quer_sair() == 1);
  assert(!addonsui_oficial());
  assert(addonsui_quer_sair() == 0);

  // Reabrir: o foco NAO recomeca — o mount oficial guarda o contentRow
  // (singleton, pluginScreen.js:40-41) e o normalizeFocus (:133-137) grampa
  // para uma linha que exista. Aqui a linha 4 continua existindo.
  addonsui_abrir();
  assert(addonsui_oficial() && !addonsui_overlay() && addonsui_linha_foco() == 4);
  { SDL_Event e = tecla(SDLK_AC_BACK); addonsui_evento(&e); }
  assert(addonsui_quer_sair() == 1);
  assert(addonsui_quer_sair() == 0);

  // PERFIL ESSENCIAL (perfil 9, na pasta temporaria): a copia troca de variante
  experiencia_perfil_carregar(9);
  experiencia_escolher_essencial();
  assert(experiencia_modo() == EXP_MODO_ESSENCIAL);
  // O Essential so tem manage + refresh (pluginScreen.js:342): 2 linhas, e a
  // linha do refresh e a 1. O mount grampa o foco guardado (3) para a 0 —
  // normalizeFocus para uma linha que exista.
  assert(addonsui_linhas() == 2);
  addonsui_abrir();
  assert(addonsui_oficial() && addonsui_linha_foco() == 0);
  assert(!strcmp(addonsui_linha_sub(0),
                 "Scan a QR code to install or remove add-ons from your phone"));
  assert(!strcmp(addonsui_linha_titulo(1), "Refresh Addons"));
  assert(!strcmp(addonsui_linha_sub(1), "Pull latest addon changes for current profile"));
  assert(!addonsui_linha_titulo(2));
  assert(!strcmp(addonsui_qr_instrucao(),
                 "Scan with your phone to install or remove add-ons"));
  // E de volta ao avancado (chooseLayout grava modo ADVANCED): a linha da
  // reordenacao volta, e o foco (0, dentro do alcance) nao mexe.
  experiencia_escolher_layout(EXP_ESCOLHA_MODERNO);
  assert(experiencia_modo() == EXP_MODO_AVANCADO);
  assert(addonsui_linhas() == 5 && addonsui_linha_foco() == 0);
  assert(!strcmp(addonsui_linha_sub(0),
                 "Scan a QR code to manage addons, catalogs, and collections from your phone"));
  assert(!strcmp(addonsui_qr_instrucao(),
                 "Scan with your phone to manage addons, catalogs, and collections"));
  { SDL_Event e = tecla(SDLK_AC_BACK); addonsui_evento(&e); }
  assert(addonsui_quer_sair() == 1);
  assert(addonsui_quer_sair() == 0);

  // A rota precisa estar EM CENA para o atualizar correr (o cleanup oficial
  // mata o timer fora dela): reabre para as provas de timer.
  addonsui_abrir();
  assert(addonsui_oficial());

  // ROUTE FADE (13): .nuvio-route-fade-enter — 350ms
  // cubic-bezier(0.4, 0, 0.2, 1) a cada mount (components-19.css); a
  // performance-constrained/reduzida entra de uma vez; o elapsed e wrap-safe.
  assert(addonsui_fade_curva(0.0f) == 0.0f && addonsui_fade_curva(1.0f) == 1.0f);
  assert(addonsui_fade_curva(-0.5f) == 0.0f && addonsui_fade_curva(1.5f) == 1.0f);
  { float a25 = addonsui_fade_curva(0.25f), a50 = addonsui_fade_curva(0.5f),
          a75 = addonsui_fade_curva(0.75f);
    assert(a25 > 0.15f && a25 < 0.50f);
    assert(a50 > 0.65f && a50 < 0.90f);
    assert(a75 > 0.90f && a75 < 1.0f);
    assert(a25 < a50 && a50 < a75); }
  assert(addonsui_fade_alfa(1000, 1000, 0) == 0.0f);
  assert(addonsui_fade_alfa(1000, 1175, 0) > 0.65f &&
         addonsui_fade_alfa(1000, 1175, 0) < 0.90f);
  assert(addonsui_fade_alfa(1000, 1350, 0) == 1.0f);
  assert(addonsui_fade_alfa(1000, 1001, 1) == 1.0f);   // reduzida: instantaneo
  assert(addonsui_fade_alfa(0xFFFFFF00u, 100, 0) == 1.0f);        // wrap: 356ms
  assert(addonsui_fade_alfa(0xFFFFFF00u, 0xFFFFFF64u, 0) < 1.0f); // 100ms pos-mount

  // TIMER DO MOUNT (scheduleInitialRefresh): pendente ate 430 ms, dispara UMA
  // vez dentro da janela de 2000 ms, expira fora dela. A diferenca e sempre
  // para frente (agora - entrada), entao a fronteira exata e observavel. O
  // mount no tick 0 (SDL_GetTicks pode ser 0) dispara igual: a pendencia e
  // flag propria, nao o valor do tick.
  ofEntradaPendente = 1; ofEntradaAs = 0u;
  addonsui_atualizar(0.016f, 429u);                 // um tick antes do prazo
  assert(ofEntradaPendente == 1);
  addonsui_atualizar(0.016f, 430u);                 // no prazo: dispara uma vez
  assert(ofEntradaPendente == 0 && !sync_manual_addons_rodando());
  addonsui_atualizar(0.016f, 1999u);                // sem pendencia: nada
  ofEntradaPendente = 1; ofEntradaAs = 100000u;
  addonsui_atualizar(0.016f, ofEntradaAs + 429u);
  assert(ofEntradaPendente == 1);
  addonsui_atualizar(0.016f, ofEntradaAs + 430u);
  assert(ofEntradaPendente == 0);
  ofEntradaPendente = 1; ofEntradaAs = 100000u;
  addonsui_atualizar(0.016f, ofEntradaAs + 2000u);  // fora da janela: expira
  assert(ofEntradaPendente == 0 && !sync_manual_addons_rodando());

  // FINALLY DO REFRESH: reconcilia no fim do puxar, bem ou mal. Sem ver o
  // pedido em ar (o puxar nem partiu) nao dispara; com o edge manualPedido
  // 1->0 dispara UMA vez e limpa o par. Sob NV_TESTE_HOME o ciclo de
  // descoberta nao roda: o corpo conta em ofTesteReconcilias.
  ofRefreshReconcilar = 1; ofRefreshViPedido = 0;
  addonsui_atualizar(0.016f, 100000u);
  assert(ofRefreshReconcilar == 1 && ofTesteReconcilias == 0);
  ofRefreshViPedido = 1;
  addonsui_atualizar(0.016f, 100000u);
  assert(ofRefreshReconcilar == 0 && ofTesteReconcilias == 1);
  addonsui_atualizar(0.016f, 100000u);
  assert(ofTesteReconcilias == 1);

  printf("addons_manager official: ok\n");
#endif
  return 0;
}
