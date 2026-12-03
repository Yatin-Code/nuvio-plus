// O ARCO OFICIAL 1.4.9 (loadingIndicator.js): a fase do giro em cinco pontos
// do ciclo de 2 s, contra os numeros da formula do app web. `ini` e a fracao
// de volta a partir do TOPO (0 = 12 horas, sentido horario) — a mesma origem
// do gfx_arco. Os keyframes do CSS (components-07.css) confirmam: em 50% o
// dasharray 214.109655 sobre a circunferencia 706.858347 da 0.302903 voltas
// (igual ao `frac`) e o dashoffset -426.034176 poe o inicio em 217 graus de
// 3 horas, isto e 0.852715 de volta a partir do topo.
//
//   bash tests/plrui_anel_nuvio.sh
#include "../src/plrui.h"
#include <math.h>
#include <stdio.h>

// O primitivo so existe com a flag; sem ela nao ha o que cobrar.
#ifdef NV_TPK_NUVIO_HOME

static int falhas;
static void perto(float v, float ref, const char *nome) {
  if (fabsf(v - ref) > 2e-4f) {
    printf("FALHOU %s: %.6f != %.6f\n", nome, v, ref);
    falhas++;
  }
}

int main(void) {
  float ini, frac;
  unsigned ms;

  // 0 ms: arco minimo com o inicio no TOPO (12 horas), 3,6 graus.
  plrui_giro_fase(0, &ini, &frac);
  perto(ini, 0.000000f, "0 ini");
  perto(frac, 0.010000f, "0 frac");

  // 1/6 do ciclo.
  plrui_giro_fase(167, &ini, &frac);
  perto(ini, 0.084196f, "1/6 ini");
  perto(frac, 0.037866f, "1/6 frac");

  // Metade.
  plrui_giro_fase(1000, &ini, &frac);
  perto(ini, 0.852715f, "metade ini");
  perto(frac, 0.302903f, "metade frac");

  // 5/6.
  plrui_giro_fase(1667, &ini, &frac);
  perto(ini, 0.727585f, "5/6 ini");
  perto(frac, 0.112861f, "5/6 frac");

  // VOLTA: 2000 ms e o mesmo quadro de 0 ms (o laco reinicia).
  plrui_giro_fase(2000, &ini, &frac);
  perto(ini, 0.000000f, "volta ini");
  perto(frac, 0.010000f, "volta frac");
  // O ultimo ms antes da volta fica a menos de 1 grau do topo.
  plrui_giro_fase(1999, &ini, &frac);
  perto(ini, 0.997828f, "1999 ini");
  perto(frac, 0.010001f, "1999 frac");

  // A fase nunca sai da faixa, em nenhum ponto do ciclo.
  for (ms = 0; ms < 2000; ms += 97) {
    plrui_giro_fase(ms, &ini, &frac);
    if (ini < 0.0f || ini >= 1.0f || frac <= 0.0f || frac > 1.001f) {
      printf("FALHOU faixa em %u ms: ini=%.6f frac=%.6f\n", ms, ini, frac);
      falhas++;
    }
  }
  printf(falhas ? "plrui_anel_nuvio: %d falha(s)\n" : "plrui_anel_nuvio: ok\n", falhas);
  return falhas ? 1 : 0;
}

#else
int main(void) { printf("plrui_anel_nuvio: flag off, nada a testar\n"); return 0; }
#endif
