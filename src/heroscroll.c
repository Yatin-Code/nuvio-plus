#include "heroscroll.h"
#include <math.h>

int heroscroll_plano(float alturaConteudo, float alturaCaixa, float linhaAltura,
                     HeroRolaPlano *plano) {
  if (!plano) return 0;
  plano->distancia = 0.0f;
  plano->duracaoMs = 1;
  plano->ciclos = HS_CICLOS;
  plano->fadePx = 0.0f;
  if (!(alturaConteudo > 0.0f) || !(alturaCaixa > 0.0f) || !(linhaAltura > 0.0f))
    return 0;
  // O web recusa a rolagem com distancia <= 1 px (buildHeroDescriptionScrollPlan):
  // meio pixel de sobra nao e texto escondido.
  float distancia = alturaConteudo - alturaCaixa;
  if (distancia <= 1.0f) return 0;
  plano->distancia = distancia;
  plano->duracaoMs = (int)fmaxf(1.0f, roundf(distancia / linhaAltura * (float)HS_MS_POR_LINHA));
  plano->fadePx = alturaCaixa * HS_FADE_FRACAO;
  return 1;
}

void heroscroll_inicia(HeroRolaEstado *e, const HeroRolaPlano *plano,
                       unsigned agora) {
  if (!e) return;
  e->fase = HS_ESPERA;
  e->faseEm = agora;
  e->ciclo = 0;
  e->pausado = 0;
  e->pausaOffset = 0.0f;
  if (plano) e->plano = *plano;
}

void heroscroll_pausa(HeroRolaEstado *e, unsigned agora) {
  if (!e || e->pausado) return;
  // O web limpa os temporizadores e congela; o offset onde esta e o que a
  // tela mostra enquanto a pausa durar.
  e->pausaOffset = heroscroll_offset(e, agora);
  e->pausado = 1;
}

void heroscroll_retoma(HeroRolaEstado *e, unsigned agora) {
  if (!e || !e->pausado || e->fase == HS_PARADA) return;
  // waitWhilePaused -> setOffset(0), cycle = 0, scheduleDelayPhase: o texto
  // volta ao topo e reconta, para quem voltar o olhar ler do comeco.
  // Parada e parada: um estado que terminou os ciclos nao revive.
  heroscroll_inicia(e, &e->plano, agora);
}

void heroscroll_para(HeroRolaEstado *e) {
  if (!e) return;
  e->fase = HS_PARADA;
  e->pausado = 0;
  e->pausaOffset = 0.0f;
}

float heroscroll_offset(HeroRolaEstado *e, unsigned agora) {
  if (!e || e->fase == HS_PARADA) return 0.0f;
  if (e->pausado) return e->pausaOffset;
  // Uma fase pode vencer dentro do mesmo quadro (quadro lento): o laco anda
  // ate a fase atual explicar o tempo que passou.
  for (;;) {
    unsigned passou = agora - e->faseEm;
    switch (e->fase) {
      case HS_ESPERA:
        if (passou < HS_ESPERA_MS) return 0.0f;
        e->fase = HS_ROLA; e->faseEm += HS_ESPERA_MS; continue;
      case HS_ROLA:
        if (passou < (unsigned)e->plano.duracaoMs)
          return e->plano.distancia * ((float)passou / (float)e->plano.duracaoMs);
        e->fase = HS_FIM; e->faseEm += (unsigned)e->plano.duracaoMs; continue;
      case HS_FIM:
        if (passou < HS_FIM_MS) return e->plano.distancia;
        e->fase = HS_VOLTA; e->faseEm += HS_FIM_MS; continue;
      case HS_VOLTA:
        if (passou < HS_VOLTA_MS)
          return e->plano.distancia * (1.0f - (float)passou / (float)HS_VOLTA_MS);
        e->ciclo++;
        if (e->ciclo >= e->plano.ciclos) { e->fase = HS_PARADA; return 0.0f; }
        e->fase = HS_ESPERA; e->faseEm += HS_VOLTA_MS; continue;
      default:
        return 0.0f;
    }
  }
}
