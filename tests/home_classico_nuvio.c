// CHECKPOINT 16.1 — a Home Classica oficial (o ramo layoutMode de
// homeScreenMethods-23-render.js e .home-layout-classic): quando a escolha
// oficial do primeiro uso e CLASSIC, a Home nativa desenha o esqueleto Padrao
// com as medidas do CSS oficial — hero 400px e poster 228px
// (components-15.css:187-204), margem de fileira 64px (components-14.css:53),
// --home-row-gap 16 — o titulo de fileira 24/600 e o bloco de copia do hero
// sem a pilula de acao. MODERNO e GRADE nao mudam o desenho corrente (a grade
// e o checkpoint 16.2).
//
// ../src/home.c e INCLUIDO pelo teste (o padrao do home_layout.c: alcancar as
// macros NV_HOME_* e as estaticas layoutHome/estiloTituloFil/heroCopyLayout).
// ajustes.c e experiencia.c sao os REAIS, compilados no mesmo modo do .sh: a
// escolha entra pela porta de producao (experiencia_escolher_layout, o
// chooseLayout oficial) e a home le pela porta que usa no aparelho
// (ajustes_home_layout / ajustes_home_layout_classico_oficial).
//
// NUVIO_DADOS aponta para uma pasta temporaria e o teste ABORTA se dados_dir()
// nao for exatamente ela (a regra de agenda.sh: um teste deste repositorio ja
// escreveu por cima dos dados reais do dono). Host-only: nenhuma funcao de
// desenho roda aqui.
#define NV_TESTE_HOME 1
#include "../src/home.c"
#include "../src/experiencia.h"
#include "../src/dados.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int proximo(float a, float b) { return fabsf(a - b) < 0.01f; }

// A copia do hero medida pelo heroCopyLayout: com o slot do botao aberto a
// sinopse sobe pela faixa reservada (ANC(46+22)); com o slot classico colapsado
// ela encosta na base. Os dois lados usam o MESMO chamador do desenho.
static void conferirCopiaHero(void) {
  HeroCopyLayout aberto = heroCopyLayout(1000.0f, 60.0f, 0, 0, 0, 96.0f, 46.0f,
                                         22.0f, 100.0f, 1.0f, 0.0f);
  assert(proximo(aberto.synopsis, 1000.0f - ANC(68.0f) - 60.0f));
  HeroCopyLayout c = heroCopyLayout(1000.0f, 60.0f, 0, 0, 0, 96.0f, 46.0f,
                                    22.0f, 100.0f, NV_HOME_SLOT_BOTAO, 0.0f);
  assert(proximo(c.synopsis, NV_HOME_SLOT_BOTAO > 0.0f
                                 ? 1000.0f - ANC(68.0f) - 60.0f : 940.0f));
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
  // LEGACY: sem a flag nao ha escolha oficial nem macros classicas — todas
  // devolvem as constantes nativas e o layout local manda sozinho.
  assert(proximo(NV_HOME_PAD_BANNER_H, NV_PAD_BANNER_H));
  assert(proximo(NV_HOME_PAD_TOPO_FIL, NV_PAD_TOPO_FIL));
  assert(proximo(NV_HOME_PAD_TEXTO_BASE, NV_PAD_TEXTO_BASE));
  assert(proximo(NV_HOME_PAD_LOGO_H, NV_PAD_LOGO_H));
  assert(proximo(NV_HOME_PAD_LOGO_MAX_W, NV_PAD_LOGO_MAX_W));
  assert(proximo(NV_HOME_PAD_SIN_W, NV_PAD_SIN_W));
  assert(proximo(NV_HOME_PAD_FILEIRA_GAP, NV_PAD_FILEIRA_GAP));
  assert(proximo(NV_HOME_PAD_CARTAZ_W, NV_PAD_CARTAZ_W));
  assert(proximo(NV_HOME_PAD_CARTAZ_H, NV_PAD_CARTAZ_H));
  assert(proximo(NV_HOME_PAD_CORTE_GAP, 8.0f));
  assert(proximo(NV_HOME_GAP_CARD, NV_CARD_GAP));
  assert(NV_HOME_ESTILO_META == TXT_HERO_META);
  assert(NV_HOME_ESTILO_TITULO == TXT_TITULO1);
  assert(NV_HOME_ESTILO_SIN(TXT_HERO_SIN, 0) == TXT_HERO_SIN);
  assert(proximo(NV_HOME_ENTRELINHA_SIN(21.0f), 21.0f));
  assert(proximo(NV_HOME_SLOT_BOTAO, 1.0f));
  assert(NV_HOME_SIN_LINHAS_PAD == 3);
  assert(proximo(NV_HOME_HERO_SIN_LINHAS_MAX, 2.0f));
  conferirCopiaHero();
  printf("PASS home classico legacy smoke\n");
  return 0;
#else
  // Perfil novo: nenhuma escolha oficial — o valor local de Ajustes comanda.
  experiencia_perfil_carregar(1);
  assert(experiencia_layout_oficial() == EXP_ESCOLHA_NENHUMA);
  assert(ajustes_home_layout_classico_oficial() == 0);
  const int base = ajustes_home_layout();
  assert(layoutHome() == base);
  assert(nuvioHomeModerna() == (base == HOME_LAYOUT_MODERNA));
  assert(proximo(NV_HOME_PAD_BANNER_H, NV_PAD_BANNER_H));
  assert(proximo(NV_HOME_PAD_FILEIRA_GAP, NV_PAD_FILEIRA_GAP));
  assert(proximo(NV_HOME_GAP_CARD, NV_CARD_GAP));
  assert(estiloTituloFil(0) != TXT_W20_24B);

  // The official selection takes effect even when the legacy local layout differs.
  experiencia_escolher_layout(EXP_ESCOLHA_MODERNO);
  assert(ajustes_home_layout() == HOME_LAYOUT_MODERNA);
  assert(ajustes_home_layout_classico_oficial() == 0);
  experiencia_escolher_layout(EXP_ESCOLHA_GRADE);
  assert(ajustes_home_layout_grid_oficial());
  assert(layoutHome() == HOME_LAYOUT_PADRAO);
  // A correcao de quebra da sinopse e SO do classico: na GRADE a largura
  // volta intacta (524), sem dividir pelo fator da InterDisplay.
  assert(!classicoOficial());
  assert(proximo(larguraSinopseClassicOficial(524.0f), 524.0f));

  // CLASSIC: a escolha comanda o layout (mesmo com o valor local em pe) e as
  // medidas caem nos numeros oficiais do CSS.
  experiencia_escolher_layout(EXP_ESCOLHA_CLASSICO);
  assert(experiencia_layout_oficial() == EXP_ESCOLHA_CLASSICO);
  assert(ajustes_home_layout_classico_oficial() == 1);
  assert(ajustes_home_layout() == HOME_LAYOUT_PADRAO);
  assert(layoutHome() == HOME_LAYOUT_PADRAO);
  assert(nuvioHomeModerna() == 0);
  // Copia de 400px, padding 22px de cada lado, margem de 18px.
  assert(proximo(NV_HOME_PAD_BANNER_H, 444.0f));
  assert(proximo(NV_HOME_PAD_TOPO_FIL, 462.0f));
  assert(proximo(fileiraGapDepois(0), 64.0f + 8.0f));
  assert(proximo(NV_HOME_PAD_CARTAZ_W, 228.0f));
  assert(proximo(NV_HOME_PAD_CARTAZ_H, 342.0f));
  assert(proximo(larguraDe(FILEIRA_CONTINUE), 432.0f * gfx_poster_k()));
  assert(proximo(alturaDe(FILEIRA_CONTINUE), 247.0f * gfx_poster_k()));
  // components-14.css:53: margem de fileira 64px; --home-row-gap 16.
  assert(proximo(NV_HOME_PAD_FILEIRA_GAP, 64.0f));
  assert(proximo(NV_HOME_GAP_CARD, 16.0f));
  // O recorte das fileiras encosta no hero.
  assert(proximo(NV_HOME_PAD_CORTE_GAP, 0.0f));
  assert(proximo(NV_HOME_PAD_TEXTO_BASE, 48.0f));
  assert(proximo(NV_HOME_PAD_LOGO_H, 96.0f));
  assert(proximo(NV_HOME_PAD_LOGO_MAX_W, 420.0f));
  assert(proximo(NV_HOME_PAD_SIN_W, 560.0f));
  // A copia do hero: .home-hero-title-text, .home-hero-meta-primary,
  // .home-hero-description (os corpos mais proximos do conjunto embarcado).
  assert(NV_HOME_ESTILO_TITULO == TXT_V2_A3TIT);
  assert(NV_HOME_ESTILO_META == TXT_AJ_MINI13);
  assert(NV_HOME_ESTILO_SIN(TXT_HERO_SIN, 0) == TXT_G18R);
  assert(proximo(NV_HOME_ENTRELINHA_SIN(21.0f), 28.0f));
  // O hero classico nao tem pilula de acao; components-64.css permite quatro linhas.
  assert(proximo(NV_HOME_SLOT_BOTAO, 0.0f));
  assert(NV_HOME_SIN_LINHAS_PAD == 4);
  assert(proximo(NV_HOME_HERO_SIN_LINHAS_MAX, 4.0f));
  assert(classicoGradienteFocoAtivo() == ajustes_gradiente_foco_classico());
  {
    Fileira fake = {0};
    char subtitle[96], expected[96];
    snprintf(fake.addonNome, sizeof fake.addonNome, "%s", "Example Add-on");
    assert(classicoMostraAddon(&fake) == (ajustes_nome_addon() != 0));
    classicoTextoAddon(&fake, subtitle, sizeof subtitle);
    if (ajustes_nome_addon()) {
      snprintf(expected, sizeof expected, "%s Example Add-on", i18n("from"));
      assert(!strcmp(subtitle, expected));
    } else assert(subtitle[0] == 0);
    Fileira saved = fileiras[0];
    fileiras[0].addonNome[0] = 0;
    assert(proximo(alturaCabecalhoFil(0), NV_HOME_CLASSIC_ROW_TITLE_H + 12.0f));
    snprintf(fileiras[0].addonNome, sizeof fileiras[0].addonNome, "%s", "Example Add-on");
    assert(proximo(alturaCabecalhoFil(0), NV_HOME_CLASSIC_ROW_TITLE_H + 12.0f +
                   (ajustes_nome_addon() ? NV_HOME_CLASSIC_ROW_SUBTITLE_H : 0.0f)));
    fileiras[0] = saved;
  }
  {
    GfxRect gradient = classicoGradienteFocoRect();
    assert(proximo(gradient.x, NV_TELA_W * 0.52f));
    assert(proximo(gradient.y, 0.0f));
    assert(proximo(gradient.w, NV_TELA_W * 0.48f));
    assert(proximo(gradient.h, NV_TELA_H));
  }
  // .home-row-title 24/600 (o titulo de fileira plain, nao a skin Ilha).
  assert(estiloTituloFil(0) == TXT_W20_24B);
  conferirCopiaHero();

  // QUEBRA DA SINOPSE (piloto 12/12): a InterDisplay embarcada e ~5% mais
  // estreita que a Inter oficial, entao a caixa de 544px quebrava a sinopse
  // do fixture em 2 linhas onde o oficial quebra em 3 (deslocando logo,
  // meta e chips ~28px). A largura util do classico sai dividida pelo fator
  // medido; as quebras abaixo sao com a MEDIDA REAL da fonte embarcada
  // (txt_largura / txt_bloco_corta so medem, alpha=0, sem desenhar).
  {
    assert(txt_iniciar("deploy/app", 1.0f));
    const float largCss = 544.0f, largSin = larguraSinopseClassicOficial(largCss);
    assert(proximo(largSin, largCss / NV_NUVIO_CLASSIC_SIN_FATOR));
    assert(largSin < largCss);
    // A sinopse do fixture (shots/3.tsv, a mesma das capturas do piloto).
    const char *sinFixture =
        "Sinopse de enchimento, comprida o bastante para ocupar as linhas que o "
        "destaque reserva para ela, como num titulo de verdade.";
    const char *linhaOficial1 =
        "Sinopse de enchimento, comprida o bastante para ocupar as";
    // Na largura corrigida a 1a linha oficial cabe, mas acrescentar "linhas"
    // (a quebra nativa de 2 linhas) nao cabe: e exatamente a quebra oficial.
    assert(txt_largura(TXT_G18R, linhaOficial1) <= (int)largSin);
    assert(txt_largura(TXT_G18R,
                       "Sinopse de enchimento, comprida o bastante para ocupar as linhas") >
           (int)largSin);
    // Altura medida pelo MESMO caminho do desenho (medir alpha=0, 4 linhas):
    // 3 linhas na corrigida, 2 na caixa crua do CSS.
    float hCorr = txt_bloco_corta(TXT_G18R, sinFixture, 255, 255, 255,
                                  -1, 0, largSin, 27.9f, 0, 4);
    float hCrua = txt_bloco_corta(TXT_G18R, sinFixture, 255, 255, 255,
                                  -1, 0, largCss, 27.9f, 0, 4);
    assert(proximo(hCorr, 3.0f * 27.9f));
    assert(proximo(hCrua, 2.0f * 27.9f));
    // Copia curta: 1 linha nas duas larguras (a correcao nao inventa quebra).
    const char *curta = "Uma familia descobre um segredo antigo.";
    assert(proximo(txt_bloco_corta(TXT_G18R, curta, 255, 255, 255,
                                   -1, 0, largSin, 27.9f, 0, 4),
                   27.9f));
    assert(proximo(txt_bloco_corta(TXT_G18R, curta, 255, 255, 255,
                                   -1, 0, largCss, 27.9f, 0, 4),
                   27.9f));
    // Copia longa: o teto de 4 linhas do bloco continua valendo nas duas.
    const char *longa =
        "Sinopse de enchimento, comprida o bastante para ocupar as linhas que o "
        "destaque reserva para ela, como num titulo de verdade. "
        "Sinopse de enchimento, comprida o bastante para ocupar as linhas que o "
        "destaque reserva para ela, como num titulo de verdade. "
        "Sinopse de enchimento, comprida o bastante para ocupar as linhas que o "
        "destaque reserva para ela, como num titulo de verdade.";
    assert(proximo(txt_bloco_corta(TXT_G18R, longa, 255, 255, 255,
                                   -1, 0, largSin, 27.9f, 0, 4),
                   4.0f * 27.9f));
    assert(proximo(txt_bloco_corta(TXT_G18R, longa, 255, 255, 255,
                                   -1, 0, largCss, 27.9f, 0, 4),
                   4.0f * 27.9f));
  }

  // Persistencia por perfil (experiencia-p1.txt): recarregar mantem a escolha.
  experiencia_perfil_carregar(1);
  assert(experiencia_layout_oficial() == EXP_ESCOLHA_CLASSICO);
  assert(ajustes_home_layout_classico_oficial() == 1);
  assert(ajustes_home_layout() == HOME_LAYOUT_PADRAO);

  // Outro perfil, sem escolha: de volta ao valor local e as medidas nativas.
  experiencia_perfil_carregar(2);
  assert(experiencia_layout_oficial() == EXP_ESCOLHA_NENHUMA);
  assert(ajustes_home_layout_classico_oficial() == 0);
  assert(classicoGradienteFocoAtivo() == 0);
  assert(ajustes_home_layout() == base);
  assert(layoutHome() == base);
  assert(proximo(NV_HOME_PAD_BANNER_H, NV_PAD_BANNER_H));
  assert(proximo(NV_HOME_PAD_FILEIRA_GAP, NV_PAD_FILEIRA_GAP));
  assert(proximo(NV_HOME_GAP_CARD, NV_CARD_GAP));
  assert(estiloTituloFil(0) != TXT_W20_24B);
  conferirCopiaHero();
  printf("PASS home classico oficial\n");
  return 0;
#endif
}
