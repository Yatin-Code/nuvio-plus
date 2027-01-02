// ROLAGEM DA SINOPSE GRANDE DO DESTAQUE (T248/T249/S149).
//
// O web rola a descricao do destaque que nao cabe na caixa, estilo Kodi /
// AutoScrollingText do Android: espera, rola na velocidade de LEITURA (tempo
// por linha, nao velocidade fixa), pausa no fim, volta rapido, umas poucas
// voltas, e para (heroDescriptionAutoScroll.js). So rola quando ESTOURA
// (overflow-only: buildHeroDescriptionScrollPlan devolve null com distancia
// <= 1) e com o ajuste heroDescriptionAutoScrollEnabled LIGADO — desligado,
// que e o padrao, a quebra de 2/4 linhas fica.
//
// Aqui mora so a MAQUINA DE FASES (pura, sem desenho): o plano e o relogio.
// O desenho (home.c) mede o bloco, pede o offset e desenha com recorte.
#ifndef NV_HEROSCROLL_H
#define NV_HEROSCROLL_H

// Os numeros do web (heroDescriptionAutoScroll.js:7-13).
#define HS_ESPERA_MS      6000   // antes de comecar (leitura parada)
#define HS_FIM_MS         4000   // pausa com o fim na tela
#define HS_VOLTA_MS       600    // o retorno rapido ao topo
#define HS_CICLOS         3      // poucas voltas: chama atencao sem cansar
#define HS_MS_POR_LINHA   2500   // o ritmo de leitura, por linha de texto
#define HS_FADE_FRACAO    0.18f  // esmaecimento nas bordas (fracao da caixa)
// A pausa por ENTRADA recente (homeScreenMethods-05-apply-hero-to-dom.js:7,
// HERO_DESCRIPTION_INPUT_QUIET_MS): tecla nova recomeca a espera.
#define HS_QUIETO_MS      1600

typedef struct {
  float distancia;   // px que o texto sobe (conteudo - caixa)
  int   duracaoMs;   // a rolagem inteira (distancia / linha * MS_POR_LINHA)
  int   ciclos;      // quantas voltas completas
  float fadePx;      // a faixa esmaecida em cada borda
} HeroRolaPlano;

// O plano do web: 0 quando NAO ha o que rolar (sem estouro, caixa ou linha
// invalidos) — o texto pode ficar parado.
int heroscroll_plano(float alturaConteudo, float alturaCaixa, float linhaAltura,
                     HeroRolaPlano *plano);

typedef enum {
  HS_PARADA = 0,  // nao roda (sem plano, ciclos acabaram, para() chamado)
  HS_ESPERA,      // o texto parado antes de comecar
  HS_ROLA,        // subindo
  HS_FIM,         // o fim chegou; pausa antes de voltar
  HS_VOLTA        // descendo rapido para o topo
} HeroRolaFase;

typedef struct {
  HeroRolaPlano plano;
  HeroRolaFase fase;
  unsigned faseEm;        // ms do comeco da fase (relogio do chamador)
  int ciclo;              // voltas completas
  int pausado;
  float pausaOffset;      // onde o texto estava quando pausou
} HeroRolaEstado;

// O relogio e o do chamador (SDL_GetTicks: 32 bits que dam a volta; as
// diferencas sao modular e as fases vivem menos de um minuto, entao basta).

// Comeca de novo: topo, ciclo 0, fase de espera. Tambem e o RETOMAR do web
// (Android: voltar ao topo quando o texto parado recomeca).
void heroscroll_inicia(HeroRolaEstado *e, const HeroRolaPlano *plano,
                       unsigned agora);
// Congela onde esta (entrada recente, trailer, overlay).
void heroscroll_pausa(HeroRolaEstado *e, unsigned agora);
// A pausa acabou: o web volta ao TOPO e reconta os ciclos.
void heroscroll_retoma(HeroRolaEstado *e, unsigned agora);
// Para de vez (titulo trocou, ajuste desligou, saida da tela).
void heroscroll_para(HeroRolaEstado *e);
// O offset atual em px; avanca as fases pelo relogio do chamador.
float heroscroll_offset(HeroRolaEstado *e, unsigned agora);

#endif
