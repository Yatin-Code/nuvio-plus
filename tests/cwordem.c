// A REGRA DE ORDENACAO de "Continuar assistindo" (issue #127), sem rede nem
// tela: src/cwordem.c sozinho. A montagem (descoberta.c) e a fileira separada
// (home.c) estao em tests/cwordem_desc.c e tests/cwordem_home.c.
//
//   bash tests/cwordem.sh
#include "../src/cwordem.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <stdlib.h>

#define DIA (24LL * 60 * 60 * 1000)
static const long long AGORA = 1790000000000LL;

int main(void) {
  // Chegam na ordem por instante (o mais recente primeiro), como
  // montarContinuar entrega:
  //   0 em andamento
  //   1 a seguir, estreia daqui a 5 dias       -> futuro
  //   2 a seguir, ja foi ao ar ontem            -> exibido
  //   3 a seguir, estreia amanha                -> futuro
  //   4 a seguir, sem data                      -> exibido (web: hasAired !== false)
  //   5 em andamento com data futura (nao e "a seguir") -> exibido
  CwoItem v[6] = {
    { 0, CWO_SEM_DATA },
    { 1, AGORA + 5 * DIA },
    { 1, AGORA - DIA },
    { 1, AGORA + DIA },
    { 1, CWO_SEM_DATA },
    { 0, AGORA + 3 * DIA },
  };
  int perm[6], p, i;

  p = cwo_ordenar(v, 6, CWO_PADRAO, AGORA, perm);
  assert(p == 6);
  { static const int esperado[] = {0, 1, 2, 3, 4, 5};
    for (i = 0; i < 6; i++) assert(perm[i] == esperado[i]); }
  puts("ok  default: last-watched order across paused and next-up items");

  { static const int esperado[6] = { 0, 2, 4, 5, 3, 1 };
    p = cwo_ordenar(v, 6, CWO_STREAMING, AGORA, perm);
    assert(p == 4);
    for (i = 0; i < 6; i++) assert(perm[i] == esperado[i]);
    puts("ok  streaming: exibidos pelo instante, depois futuros pela estreia");
    p = cwo_ordenar(v, 6, CWO_SEPARAR, AGORA, perm);
    assert(p == 4);
    for (i = 0; i < 6; i++) assert(perm[i] == esperado[i]);
    puts("ok  separar: mesma ordem, os 2 futuros depois da parte principal"); }

  // Estreia exatamente agora ja foi ao ar (`released <= Date.now()`).
  { CwoItem x = { 1, AGORA };
    assert(!cwo_futuro(&x, AGORA)); x.estreiaMs = AGORA + 1; assert(cwo_futuro(&x, AGORA)); }
  // Empate de estreia: ordem de entrada.
  { CwoItem e[3] = { { 1, AGORA + DIA }, { 1, AGORA + DIA }, { 0, CWO_SEM_DATA } };
    p = cwo_ordenar(e, 3, CWO_SEPARAR, AGORA, perm);
    assert(p == 1 && perm[0] == 2 && perm[1] == 0 && perm[2] == 1); }
  assert(cwo_ordenar(v, 0, CWO_SEPARAR, AGORA, perm) == 0);
  puts("ok  bordas: estreia agora = exibido, empate estavel, lista vazia");

  // Tabela de estreias.
  assert(cwo_estreia("tt1:1:2") == CWO_SEM_DATA);
  cwo_marcar_estreia("tt1:1:2", AGORA);
  cwo_marcar_estreia("tt1:1:2", AGORA + DIA);   // regravar troca, nao duplica
  assert(cwo_estreia("tt1:1:2") == AGORA + DIA);
  { char id[32];
    for (i = 0; i < 201; i++) { snprintf(id, sizeof id, "tt9:%d:1", i); cwo_marcar_estreia(id, i); }
    assert(cwo_estreia("tt9:200:1") == 200);   // cheia: a mais nova fica
    assert(cwo_estreia("tt9:0:1") == CWO_SEM_DATA); }
  puts("ok  estreias: regravar troca, tabela cheia gira");

  { const char *ids[2] = { "tt5:2:1", "tt6:1:9" };
    cwo_publicar_futuros(ids, 2);
    assert(cwo_e_futuro("tt5:2:1") && cwo_e_futuro("tt6:1:9") && !cwo_e_futuro("tt5:2:2"));
    cwo_publicar_futuros(NULL, 0);
    assert(!cwo_e_futuro("tt5:2:1")); }
  puts("ok  futuros publicados: substitui o conjunto inteiro");
  // 0 pausados + 39 proximos nao exibidos, Separar: cwo_corte devolve 39 e
  // todos tem de caber na tabela (antes CWO_FUT_MAX era 36).
  { int mp, mf, k; char buf[40][16]; const char *ids[40];
    cwo_corte(0, 39, CWO_FILEIRA_MAX, &mp, &mf);
    assert(mp == 0 && mf == 39);
    for (k = 0; k < 39; k++) { snprintf(buf[k], sizeof buf[k], "ttF:%d:1", k); ids[k] = buf[k]; }
    cwo_publicar_futuros(ids, 39);
    for (k = 0; k < 39; k++) assert(cwo_e_futuro(buf[k]));
    cwo_publicar_futuros(NULL, 0); }
  puts("ok  39 futuros publicados cabem na fileira");
  // O corte com reserva (Brothers, C9 24/09: 21 exibidos + 1 futuro, 12 lugares).
  { int mp, mf;
    cwo_corte(21, 1, 12, &mp, &mf); assert(mp == 11 && mf == 1);
    cwo_corte(21, 9, 12, &mp, &mf); assert(mp == 8 && mf == 4);    // ate um terco
    cwo_corte(3, 9, 12, &mp, &mf);  assert(mp == 3 && mf == 9);    // sobra vai p/ futuros
    cwo_corte(5, 0, 12, &mp, &mf);  assert(mp == 5 && mf == 0);
    cwo_corte(20, 0, 12, &mp, &mf); assert(mp == 12 && mf == 0);
    cwo_corte(3, 2, 4, &mp, &mf);   assert(mp == 3 && mf == 1);    // minimo 1
    cwo_corte(0, 0, 0, &mp, &mf);   assert(mp == 0 && mf == 0); }
  puts("ok  corte: futuros ganham ate um terco da fileira cheia");
  // O rotulo do futuro: Brothers T1E6, `released` 2026-10-21T08:00Z medido na
  // C9 (1792569600000), com "agora" em 24/09/2026.
  { char b[32];
    const long long brothers = 1792569600000LL, agora = 1790290800000LL;
    assert(!setenv("TZ", "UTC", 1)); tzset();
    assert(cwo_data_curta(brothers, agora, 0, 0, b, sizeof b) && !strcmp(b, "21 out"));
    assert(cwo_data_curta(brothers, agora, 1, 0, b, sizeof b) && !strcmp(b, "Oct 21"));
    assert(cwo_data_curta(brothers, agora, 0, 1, b, sizeof b) && !strcmp(b, "21 OUT"));
    assert(cwo_data_curta(brothers, agora, 1, 1, b, sizeof b) && !strcmp(b, "OCT 21"));
    // Outro ano leva o ano; 2027-01-05T00:00Z.
    assert(cwo_data_curta(1799107200000LL, agora, 0, 0, b, sizeof b) && !strcmp(b, "5 jan 2027"));
    assert(cwo_data_curta(1799107200000LL, agora, 1, 0, b, sizeof b) && !strcmp(b, "Jan 5, 2027"));
    // Dia pelo UTC: 23:30Z de 20/10 e dia 20, com a TV em UTC.
    assert(cwo_data_curta(1792539000000LL, agora, 0, 0, b, sizeof b) && !strcmp(b, "20 out"));
    assert(!setenv("TZ", "Asia/Tokyo", 1)); tzset();
    assert(cwo_data_curta(1799766000000LL, agora, 1, 0, b, sizeof b) && !strcmp(b, "Jan 13, 2027"));
    assert(!setenv("TZ", "UTC", 1)); tzset();
    assert(!cwo_data_curta(CWO_SEM_DATA, agora, 0, 0, b, sizeof b) && !b[0]); }
  puts("ok  rotulo do futuro: 21 out / Oct 21, ano so quando outro, UTC e Toquio");

  // #199: temporada nova da conta so com data e ate 7 dias a frente.
  { const long long meiaNoite = AGORA - (AGORA % DIA);
    assert(!cwo_virada_aceita(CWO_SEM_DATA, AGORA));
    assert(cwo_virada_aceita(AGORA - DIA, AGORA));
    assert(cwo_virada_aceita(AGORA, AGORA));
    assert(cwo_virada_aceita(meiaNoite + 7 * DIA + DIA - 1, AGORA));   // fim do 7o dia
    assert(!cwo_virada_aceita(meiaNoite + 8 * DIA, AGORA));
    assert(!cwo_virada_aceita(AGORA + 300 * DIA, AGORA)); }
  puts("ok  #199 virada de temporada: sem data fora, ate 7 dias dentro");

  // T259: all-history, exact cutoff edges, and the recent aired-release alert.
  { const long long semente = AGORA - 200 * DIA;
    assert(cwo_trakt_semente_aceita(semente, CWO_SEM_DATA, 0, AGORA));
    assert(cwo_trakt_semente_aceita(AGORA - 7 * DIA, CWO_SEM_DATA, 7, AGORA));
    assert(!cwo_trakt_semente_aceita(AGORA - 7 * DIA - 1, CWO_SEM_DATA, 7, AGORA));
    assert(cwo_trakt_semente_aceita(AGORA - 60 * DIA, CWO_SEM_DATA, 60, AGORA));
    assert(!cwo_trakt_semente_aceita(AGORA - 60 * DIA - 1, CWO_SEM_DATA, 60, AGORA));
    assert(cwo_trakt_semente_aceita(AGORA - 199 * DIA, CWO_SEM_DATA, 200, AGORA));
    assert(!cwo_trakt_semente_aceita(AGORA - 201 * DIA, CWO_SEM_DATA, 200, AGORA));
    assert(cwo_trakt_semente_aceita(semente, AGORA - 30 * DIA, 60, AGORA));
    assert(!cwo_trakt_semente_aceita(semente, AGORA - 60 * DIA, 60, AGORA));
    assert(!cwo_trakt_semente_aceita(semente, AGORA + DIA, 60, AGORA));
    assert(!cwo_trakt_semente_aceita(semente, semente, 60, AGORA)); }
  puts("ok  T259 janela Trakt: 0/7/60/200 dias e alerta de lancamento recente");

  // #199: ids do "a seguir" da conta, trocados inteiros e na virada.
  { const char *ids[] = { "tt1:4:10", "tt2:1:4" };
    cwo_conta_definir(ids, 2);
    assert(cwo_conta_a_seguir("tt1:4:10") && cwo_conta_a_seguir("tt2:1:4"));
    assert(!cwo_conta_a_seguir("tt1") && !cwo_conta_a_seguir("tt3:1:1"));
    cwo_conta_trocar("tt2:1:4", "tt2:2:1");
    assert(!cwo_conta_a_seguir("tt2:1:4") && cwo_conta_a_seguir("tt2:2:1"));
    cwo_conta_definir(NULL, 0);
    assert(!cwo_conta_a_seguir("tt1:4:10")); }
  puts("ok  #199 ids do a seguir da conta");

  // S166: library premieres (libraryPremieres.js:21-22,74-119,170-185).
  assert(cwo_ano_meta("2026 · 45 min") == 2026);
  assert(cwo_ano_meta("Drama (2027)") == 2027);
  assert(cwo_ano_meta("12345 · 1999") == 1999);
  assert(cwo_ano_meta("sem ano") == 0);
  assert(cwo_estreia_aceita("series", "tt100", 1, 0, 0, 2026, AGORA - 3 * DIA, AGORA, 1));
  assert(cwo_estreia_aceita("series", "tt100", 1, 0, 0, 0, AGORA - 7 * DIA, AGORA, 0));
  assert(!cwo_estreia_aceita("series", "tt100", 1, 0, 0, 2026, AGORA - 7 * DIA - 1, AGORA, 1));
  assert(cwo_estreia_aceita("series", "tt100", 1, 0, 0, 2026, AGORA + 7 * DIA, AGORA, 1));
  assert(!cwo_estreia_aceita("series", "tt100", 1, 0, 0, 2026, AGORA + 7 * DIA + 1, AGORA, 1));
  assert(!cwo_estreia_aceita("series", "tt100", 1, 0, 0, 2026, AGORA + 2 * DIA, AGORA, 0));
  assert(!cwo_estreia_aceita("movie", "tt100", 1, 0, 0, 2026, AGORA - DIA, AGORA, 1));
  assert(!cwo_estreia_aceita("series", "srv1:abc", 1, 0, 0, 2026, AGORA - DIA, AGORA, 1));
  assert(!cwo_estreia_aceita("series", "tt100", 0, 0, 0, 2026, AGORA - DIA, AGORA, 1));
  assert(!cwo_estreia_aceita("series", "tt100", 1, 1, 0, 2026, AGORA - DIA, AGORA, 1));
  assert(!cwo_estreia_aceita("series", "tt100", 1, 0, 1, 2026, AGORA - DIA, AGORA, 1));
  assert(!cwo_estreia_aceita("series", "tt100", 1, 0, 0, 2020, AGORA - DIA, AGORA, 1));
  assert(!cwo_estreia_aceita("series", "tt100", 1, 0, 0, 2026, CWO_SEM_DATA, AGORA, 1));
  puts("ok  S166 estreias da Biblioteca (janela +-7d, showUnaired, filtros)");
  puts("cwordem: tudo ok");
  return 0;
}
