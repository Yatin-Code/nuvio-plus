// CHECKPOINT 14 — a tela "Reorder Home Catalogs"
// (js/ui/screens/plugin/catalogOrderScreen.js): a copia official (fallbacks em
// ingles), o modelo montado da TABELA NATIVA das fileiras (colecoes com
// "N folders", catalogos com "Nome - Tipo"), o foco singleton que sobrevive ao
// unmount, a sessao de reordenar (confirmacao pelo OK, cancelamento exato pelo
// Back) e o Enable/Disable pelas portas do store (fil_remover/fil_alternar).
//
// ../src/catalogos.c e INCLUIDO pelo teste (o padrao do clone01: alcancar o
// modulo inteiro). O RESTO e real: colecoes.c recebe a colecao da conta por
// col_definir_json, fileiras.c recebe as linhas por fil_colecoes_reconciliar e
// fil_registrar — o mesmo caminho de colfileiras_sincronizar e da descoberta.
//
// NUVIO_DADOS APONTA PARA UMA PASTA TEMPORARIA, e o teste ABORTA se dados_dir()
// nao for exatamente ela (a regra de agenda.sh: um teste deste repositorio ja
// escreveu por cima dos dados reais do dono). Compilado com e sem
// NV_TPK_NUVIO_HOME. Host-only: nenhuma funcao de desenho roda aqui.
#include "../src/catalogos.c"
#include "../src/experiencia.h"
#include "../src/fileiras.h"
#include "../src/colecoes.h"
#include "../src/dados.h"
#include <assert.h>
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

// A colecao da conta, no shape do collectionsStore.js do web: id, titulo e
// duas pastas (o "2 folders" do sub oficial, homeCatalogs.js:220).
static const char *COLECAO_DA_CONTA =
  "{\"collections\":[{\"id\":\"c9\",\"title\":\"Minha selecao\",\"folders\":["
  "{\"id\":\"f1\",\"title\":\"Pasta 1\",\"sources\":["
  "{\"provider\":\"addon\",\"addonId\":\"app.demo\",\"type\":\"movie\",\"catalogId\":\"col_a\"}]},"
  "{\"id\":\"f2\",\"title\":\"Pasta 2\",\"sources\":["
  "{\"provider\":\"addon\",\"addonId\":\"app.demo\",\"type\":\"movie\",\"catalogId\":\"col_b\"}]}"
  "]}]}";

// As linhas de colecao, pelo caminho de colfileiras_sincronizar
// (src/colfileiras.c:126-138): a chave vem de col_chave_pasta e o titulo, do
// grupo. DEDUPE por chave, como la.
static int linhasDeColecao(char (*chaves)[FIL_CHAVE], char (*titulos)[FIL_TITULO]) {
  int n = 0, i, j;
  for (i = 0; i < col_n(); i++) {
    const ColFolder *f = col_folder(i);
    if (!f || !f->group[0]) continue;
    col_chave_pasta(f, chaves[n], FIL_CHAVE);
    for (j = 0; j < n; j++) if (!strcmp(chaves[j], chaves[n])) break;
    if (j < n) continue;
    snprintf(titulos[n], FIL_TITULO, "%s", f->group);
    n++;
  }
  return n;
}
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
  // vazio) — nada da reordenacao pode vazar para o Legacy.
  printf("PASS catalogos legacy smoke\n");
  return 0;
#else
  // --- COPIA OFFICIAL (catalogOrderScreen.js:287-298, :295) -------------------
  assert(!strcmp(catalogos_titulo(), "Reorder Home Catalogs"));
  assert(!strcmp(catalogos_subtitulo(),
    "This controls catalog row order on Home (Classic + Modern + Grid)."));
  assert(!strcmp(catalogos_vazio(), "No home catalogs available yet."));
  assert(!strcmp(catalogos_aviso_pino(), "Remove pin to top from collection to move"));

  // --- O MODELO, DA TABELA NATIVA ---------------------------------------------
  // A colecao entra pelo caminho de producao (col_definir_json +
  // fil_colecoes_reconciliar, como colfileiras_sincronizar); os catalogos,
  // por fil_registrar + fil_gravar_registro, como a descoberta.
  // O retorno e a QUANTIDADE DE PASTAS aceitas (nConta = count em
  // colecoes.c), nao a de colecoes: duas pastas aqui.
  assert(col_definir_json(COLECAO_DA_CONTA) == 2);
  // Duas pastas, uma chave: linhasDeColecao escreve a candidata ANTES do
  // dedupe, entao o buffer tem de caber col_n(), nao so o resultado.
  { char ch[8][FIL_CHAVE]; char ti[8][FIL_TITULO];
    const char *chp[1]; const char *tip[1]; int oc[1] = {0};
    assert(linhasDeColecao(ch, ti) == 1);
    chp[0] = ch[0]; tip[0] = ti[0];
    fil_colecoes_reconciliar(chp, tip, oc, 1, 1); }
  fil_registrar("appdemo_movie_pop", "Popular", "Demo Addon", "movie", 0);
  fil_registrar("appdemo_series_top", "Top Series", "Demo Addon", "series", 0);
  fil_registrar("appdemo_movie_new", "New", "Outro Addon", "movie", 0);
  fil_gravar_registro();

  // Perfil novo: nenhum modo gravado — o guardao do Essential nao se aplica.
  assert(experiencia_modo() == EXP_MODO_NENHUM);

  // O guardao oficial do mount (catalogOrderScreen.js:41-44): Essential nem
  // abre (o app fica na rota plugin); fora dele abre.
  experiencia_escolher_essencial();
  assert(experiencia_modo() == EXP_MODO_ESSENCIAL);
  assert(catalogos_iniciar() == 0);
  experiencia_escolher_layout(EXP_ESCOLHA_MODERNO);
  assert(experiencia_modo() == EXP_MODO_AVANCADO);
  assert(catalogos_iniciar() == 1);

  // A lista: a colecao reconciliada primeiro, depois os catalogos na ordem do
  // registro. Linhas do app nao existem aqui e nem apareceriam (a origem
  // APP fica de fora, como no oficial).
  assert(catalogos_itens_n() == 4);
  assert(catalogos_item_colecao(0) == 1);
  assert(catalogos_item_colecao(1) == 0);
  // O perfil do teste roda EN: o h2 oficial e "Nome - Tipo" sempre, com
  // "Collection"/"Movie"/"Series" (catalogOrderScreen.js:262).
  assert(!strcmp(catalogos_item_titulo(0), "Minha selecao - Collection"));
  assert(!strcmp(catalogos_item_sub(0), "2 folders"));   // homeCatalogs.js:220
  assert(!strcmp(catalogos_item_titulo(1), "Popular - Movie"));
  assert(!strcmp(catalogos_item_titulo(2), "Top Series - Series"));
  assert(!strcmp(catalogos_item_titulo(3), "New - Movie"));
  assert(!strcmp(catalogos_item_sub(1), "Demo Addon"));
  assert(!strcmp(catalogos_item_sub(3), "Outro Addon"));
  assert(!strcmp(catalogos_item_chave(1), "appdemo_movie_pop"));
  assert(!catalogos_item_oculta(0) && !catalogos_item_oculta(3));
  assert(catalogos_item_tem_reorder(0) && catalogos_item_tem_reorder(3));

  // A chave da colecao e a de col_chave_pasta; o teste a captura de vez e
  // para de soletra-la (a forma e do store, nao da copia).
  char colChave[FIL_CHAVE];
  snprintf(colChave, FIL_CHAVE, "%s", catalogos_item_chave(0));
  assert(colChave[0]);

  // --- FOCO SINGLETON (o focusRow/focusCol que sobrevive ao unmount) ---------
  assert(catalogos_foco_linha() == 0 && catalogos_foco_col() == 0);
  { SDL_Event e = tecla(SDLK_DOWN); catalogos_evento(&e); }
  { SDL_Event e = tecla(SDLK_RIGHT); catalogos_evento(&e); }
  assert(catalogos_foco_linha() == 1 && catalogos_foco_col() == 1);
  { SDL_Event e = tecla(SDLK_AC_BACK); catalogos_evento(&e); }
  assert(catalogos_quer_sair() == 1);        // fora da sessao o Back e da rota
  assert(catalogos_quer_sair() == 0);        // ... e nao se repete
  assert(catalogos_iniciar() == 1);
  assert(catalogos_foco_linha() == 1 && catalogos_foco_col() == 1);  // MANTIDO

  // --- A SESSAO (reorderSession.js; catalogOrderScreen.js:346-398) ------------
  // Na borda de cima a linha 0 nao anda; o OK na col 0 comeca a sessao.
  { SDL_Event e = tecla(SDLK_UP); catalogos_evento(&e); }
  assert(catalogos_foco_linha() == 0);
  // O foco veio do singleton em (1,1): a coluna 1 e o toggle — o OK nela
  // desliga a linha. O OK na COL 0 (o controle de reordenar) e que comeca a
  // sessao (catalogOrderScreen.js:374-380: col==0 ? startReorder : toggle).
  { SDL_Event e = tecla(SDLK_LEFT); catalogos_evento(&e); }
  assert(catalogos_foco_col() == 0);
  { SDL_Event e = tecla(SDLK_RETURN); catalogos_evento(&e); }
  assert(catalogos_em_sessao() == 1 && catalogos_sessao_linha() == 0);
  // O aviso do pino nunca esta em cena: nenhuma linha nasce trancada (o pino
  // nao existe no store nativo — lacuna registrada no modulo).
  assert(catalogos_aviso() == NULL);
  // DOWN: troca com a vizinha e o foco SEGUE a linha em movimento.
  { SDL_Event e = tecla(SDLK_DOWN); catalogos_evento(&e); }
  assert(catalogos_em_sessao() == 1 && catalogos_foco_linha() == 1);
  assert(!strcmp(catalogos_item_chave(0), "appdemo_movie_pop"));
  assert(catalogos_item_colecao(1) == 1);
  // 37/39 nao fazem nada em sessao (oficial).
  { SDL_Event e = tecla(SDLK_LEFT); catalogos_evento(&e); }
  assert(catalogos_foco_col() == 0);
  // UP desfaz o passo; OK confirma com a ordem de origem.
  { SDL_Event e = tecla(SDLK_UP); catalogos_evento(&e); }
  assert(catalogos_item_colecao(0) == 1 && catalogos_foco_linha() == 0);
  { SDL_Event e = tecla(SDLK_RETURN); catalogos_evento(&e); }
  assert(catalogos_em_sessao() == 0 && catalogos_sessao_linha() == -1);

  // O movimento de verdade: a colecao desce uma casa e FICA (o setOrder
  // oficial persiste a cada troca; aqui, o fil_mover grava na hora).
  { SDL_Event e = tecla(SDLK_RETURN); catalogos_evento(&e); }
  assert(catalogos_em_sessao() == 1);
  { SDL_Event e = tecla(SDLK_DOWN); catalogos_evento(&e); }
  { SDL_Event e = tecla(SDLK_RETURN); catalogos_evento(&e); }
  assert(catalogos_em_sessao() == 0);
  assert(!strcmp(catalogos_item_chave(0), "appdemo_movie_pop"));
  assert(catalogos_item_colecao(1) == 1);
  assert(!strcmp(catalogos_item_chave(2), "appdemo_series_top"));

  // O CANCELAMENTO EXATO (consumeBackRequest): dois passos e o Back restaura a
  // ordem de origem e poe o foco na linha restaurada, no controle dela. O
  // foco ficou na colecao (1, 0) quando o OK confirmou — o OK na col 0 abre a
  // sessao DE NOVO nela.
  { SDL_Event e = tecla(SDLK_RETURN); catalogos_evento(&e); }
  assert(catalogos_em_sessao() == 1);
  { SDL_Event e = tecla(SDLK_DOWN); catalogos_evento(&e); }
  { SDL_Event e = tecla(SDLK_DOWN); catalogos_evento(&e); }
  assert(catalogos_foco_linha() == 3);
  assert(!strcmp(catalogos_item_chave(3), colChave));
  { SDL_Event e = tecla(SDLK_AC_BACK); catalogos_evento(&e); }
  assert(catalogos_em_sessao() == 0);
  assert(catalogos_quer_sair() == 0);        // o Back foi CONSUMIDO
  assert(catalogos_item_colecao(1) == 1);    // a ordem de origem voltou
  assert(!strcmp(catalogos_item_chave(0), "appdemo_movie_pop"));
  assert(!strcmp(catalogos_item_chave(2), "appdemo_series_top"));
  assert(catalogos_foco_linha() == 1 && catalogos_foco_col() == 0);

  // --- ENABLE/DISABLE pelas portas do store -----------------------------------
  // Disable (fil_remover, a porta da folha de Ajustes): a linha ganha o
  // "Disabled on Home", PERDE a coluna de reordenar e mantem o foco no toggle.
  assert(!strcmp(catalogos_item_chave(1), colChave));
  { SDL_Event e = tecla(SDLK_RIGHT); catalogos_evento(&e); }
  assert(catalogos_foco_col() == 1);
  { SDL_Event e = tecla(SDLK_RETURN); catalogos_evento(&e); }
  assert(catalogos_item_oculta(1) == 1);
  assert(catalogos_item_tem_reorder(1) == 0);
  assert(catalogos_foco_linha() == 1 && catalogos_foco_col() == 1);
  // Enable (fil_alternar): RELIGA NO LUGAR — a ordem nao mexe, a col 0 volta.
  { SDL_Event e = tecla(SDLK_RETURN); catalogos_evento(&e); }
  assert(catalogos_item_oculta(1) == 0);
  assert(catalogos_item_tem_reorder(1) == 1);
  assert(catalogos_item_colecao(1) == 1);
  assert(!strcmp(catalogos_item_chave(1), colChave));

  // O mesmo num catalogo, com o toggle focado direto da copia: Disable e
  // Enable devolvem o "Popular - Movie" onde ele estava.
  { SDL_Event e = tecla(SDLK_DOWN); catalogos_evento(&e); }
  assert(catalogos_foco_linha() == 2);
  { SDL_Event e = tecla(SDLK_RETURN); catalogos_evento(&e); }
  assert(catalogos_item_oculta(2) == 1 && catalogos_item_tem_reorder(2) == 0);
  assert(!strcmp(catalogos_item_titulo(2), "Top Series - Series"));
  { SDL_Event e = tecla(SDLK_RETURN); catalogos_evento(&e); }
  assert(catalogos_item_oculta(2) == 0 && catalogos_item_tem_reorder(2) == 1);

  // A copia dos rotulos do toggle mora no desenho; o estado que os escolhe e
  // o oculta da linha, ja coberto acima. A tela fecha pelo Back de sempre.
  { SDL_Event e = tecla(SDLK_AC_BACK); catalogos_evento(&e); }
  assert(catalogos_quer_sair() == 1);

  printf("PASS catalogos nuvio\n");
  return 0;
#endif
}
