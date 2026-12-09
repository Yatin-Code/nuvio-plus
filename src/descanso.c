// Ver descanso.h.
#include "horafmt.h"
#include "descanso.h"
#include "esmaecer.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#ifndef DESCANSO_SEM_GFX
#include "gfx.h"
#include "layout.h"
#include "text.h"
#include "sinopse.h"
#include "tex_cache.h"
#include "catalogo.h"
#include "agenda.h"
#include "ajustes.h"
#include "idioma.h"
#include "app.h"
#endif

int descanso_item_serve(int temFundo, int temTitulo, int naLista, int progresso,
                        int fonte) {
  if (!temFundo || !temTitulo) return 0;
  if (fonte == DESC_FONTE_LISTA) return naLista || progresso > 0;
  return 1;
}

// Dois senos de periodo primo entre si: a rota so se repete depois de horas.
void descanso_rota(float s, float *px, float *py) {
  *px = 0.5f + 0.5f * sinf(s / 37.0f);
  *py = 0.5f + 0.5f * sinf(s / 53.0f + 1.3f);
}

// --- MOVIMENTO AMBIENTE (checkpoint 31): funcoes puras ----------------------
// Portadas dos valores oficiais (ambientMode.js:11-19 AMBIENT_MOTIONS e
// components-61.css:73-80 @keyframes ambient-motion), como na implementacao
// de referencia do ramo tizen6-home. So a vitrine do modo ambiente aplica o
// transform ao desenho (ver desenharVitrine); aqui nao ha GL nem estado.
#define NV_AMB_ANIM_MS 12950u   // duracao do @keyframes ambient-motion

// cubic-bezier(0.4, 0, 0.2, 1) (components-61.css:29, a curva das animacoes
// do slide). Newton sobre o parametro, 8 voltas chegam a ~1e-5.
static float ambBezierY(float x) {
  const float x1 = 0.4f, x2 = 0.2f, y1 = 0.0f, y2 = 1.0f;
  float u = x;
  int i;
  if (x <= 0.0f) return 0.0f;
  if (x >= 1.0f) return 1.0f;
  for (i = 0; i < 8; i++) {
    float xu = 3.0f * u * (1.0f - u) * (1.0f - u) * x1 + 3.0f * u * u * (1.0f - u) * x2 + u * u * u;
    float du = 3.0f * (1.0f - u) * (1.0f - u) * x1 + 6.0f * u * (1.0f - u) * (x2 - x1) + 3.0f * u * u * (1.0f - x2);
    if (du < 1e-6f) break;
    u -= (xu - x) / du;
    if (u < 0.0f) u = 0.0f;
    if (u > 1.0f) u = 1.0f;
  }
  return 3.0f * u * (1.0f - u) * (1.0f - u) * y1 + 3.0f * u * u * (1.0f - u) * y2 + u * u * u;
}

float descanso_ambient_ease(float t) { return ambBezierY(t); }

// @keyframes ambient-motion: 12950 ms LINEAR, de translate(m[2],m[4])
// scale(m[0]) a translate(m[3],m[5]) scale(m[1]); escala em torno do centro.
void descanso_ambient_transform(float ms, const float m[6],
                                float *escala, float *dx, float *dy) {
  float p;
  if (!m) return;
  p = ms / (float)NV_AMB_ANIM_MS;
  if (p < 0.0f) p = 0.0f;
  if (p > 1.0f) p = 1.0f;
  if (escala) *escala = m[0] + (m[1] - m[0]) * p;
  if (dx) *dx = m[2] + (m[3] - m[2]) * p;
  if (dy) *dy = m[4] + (m[5] - m[4]) * p;
}

// AMBIENT_MOTIONS (ambientMode.js:11-19), a tabela inteira, na ordem:
// [escala inicial, escala final, x inicial, x final, y inicial, y final].
static const float AMB_MOTIONS[7][6] = {
  { 1.00f, 1.06f,  0.000f,  0.000f,  0.000f,  0.000f },
  { 1.07f, 1.01f,  0.000f,  0.000f,  0.000f,  0.000f },
  { 1.06f, 1.06f, -0.025f,  0.025f,  0.000f,  0.000f },
  { 1.06f, 1.06f,  0.025f, -0.025f,  0.000f,  0.000f },
  { 1.06f, 1.06f,  0.000f,  0.000f,  0.020f, -0.020f },
  { 1.02f, 1.08f,  0.000f, -0.025f,  0.000f, -0.020f },
  { 1.02f, 1.08f,  0.000f,  0.025f,  0.000f,  0.020f }
};

int descanso_ambient_movimentos(void) { return 7; }

void descanso_ambient_movimento(int i, float m[6]) {
  int k;
  if (i < 0 || i >= 7 || !m) return;
  for (k = 0; k < 6; k++) m[k] = AMB_MOTIONS[i][k];
}

// ambientMode.js:387-388: filtra o movimento atual e sorteia entre os 6
// restantes (reindexando). LCG local identico ao sorteio() da fila.
int descanso_ambient_movimento_sortear(int atual, unsigned semente) {
  unsigned e = semente ? semente : 1u;
  int n = descanso_ambient_movimentos(), j;
  e = e * 1664525u + 1013904223u;
  if (atual < 0 || atual >= n) atual = -1;
  j = (int)((e >> 8) % (unsigned)(atual < 0 ? n : n - 1));
  if (atual >= 0 && j >= atual) j++;
  return j;
}

// --- PRELOAD DO PROXIMO SLIDE (gap A10): funcoes puras --------------------
// Ver descanso.h. A metade do slide e a mesma janela que o preload legado
// ja usava (DESC_ITEM_S/2), entao sob a flag o instante do pedido nao muda;
// o que muda e o teto explicito de 1 slide e a exigencia da arte corrente.
int descanso_ambiente_preload_qtd(int filaN) {
  if (filaN <= 1) return 0;   // sem proximo distinto nao ha o que pre-carregar
  return DESC_AMBIENTE_PRELOAD_MAX;
}

int descanso_ambiente_preload_deve(int ambiente, int temArteAtual, int temProximo,
                                   float itemT, float itemS) {
  if (!ambiente || !temArteAtual || !temProximo) return 0;
  if (itemS <= 0.0f || itemT < itemS * 0.5f) return 0;
  return 1;
}

// --- MODO AMBIENTE (checkpoint 31) ------------------------------------------
// Tudo que o teste puro consegue ver sem GL. A VITRINE e a unica superficie
// do modo ambiente; RELOGIO/ESCURECER seguem sendo o descanso do Legacy e nao
// passam por esta fase.
//
// E uma superficie do app Nuvio (paridade 1.4.9). No Legacy puro (fora do TPK)
// a Vitrine continua exatamente como era: sem amostra local, sem portao de
// rota e sem engolir KEYUP. Assim o que o Legacy desenha nao muda.
#ifdef NV_TPK_NUVIO_HOME
#define DESC_AMBIENTE 1
#else
#define DESC_AMBIENTE 0
#endif

static char arteAmostra[512];
static char origens[DESC_AMBIENTE_ORIGENS_MAX][DESC_AMBIENTE_ORIGEM_MAX];
static int nOrigens;
static int engolirKeyup;
static int faseAtual = DESC_AMBIENTE_FORA;

int descanso_ambiente_fase(int ativo, int permitido, int estilo,
                           int temTitulo, int temAmostra) {
  if (!ativo || !permitido || estilo != ESM_ESTILO_VITRINE)
    return DESC_AMBIENTE_FORA;
  if (temTitulo) return DESC_AMBIENTE_TITULO;
  if (temAmostra) return DESC_AMBIENTE_AMOSTRA;
  return DESC_AMBIENTE_CARREGANDO;
}
int descanso_ambiente_fase_atual(void) { return faseAtual; }

void descanso_ambiente_dir(const char *dir) {
  arteAmostra[0] = 0;
  if (!DESC_AMBIENTE || !dir || !dir[0]) return;
  // A primeira arte do pacote e local e existe em qualquer tema: e o fundo
  // imediato do modo ambiente enquanto a arte do titulo nao chega. Sem ela o
  // desenho ainda tem o fundo gerado, entao nunca fica preto.
  snprintf(arteAmostra, sizeof arteAmostra, "%s/00.jpg", dir);
}
void descanso_ambiente_selecionar_origens(const char *const *lista, int n) {
  int i, total = n < 0 ? 0 : n;
  if (total > DESC_AMBIENTE_ORIGENS_MAX) total = DESC_AMBIENTE_ORIGENS_MAX;
  nOrigens = 0;
  for (i = 0; i < total; i++) {
    if (!lista || !lista[i] || !lista[i][0]) continue;
    snprintf(origens[nOrigens], DESC_AMBIENTE_ORIGEM_MAX, "%s", lista[i]);
    nOrigens++;
  }
}
void descanso_ambiente_marcar_acordou(void) { engolirKeyup = 1; }
void descanso_engolir_keyup_cancelar(void) { engolirKeyup = 0; }
#ifndef DESCANSO_SEM_GFX
static int ambienteKeyupOrfao(void);
#else
static int ambienteKeyupOrfao(void) { return 0; }
#endif
int descanso_engolir_keyup(void) {
  int v = engolirKeyup;
  engolirKeyup = 0;
  if (v) return 1;
  // Sem o aviso explicito: o KEYUP pode chegar no MESMO lote SDL do KEYDOWN
  // que acordou, antes do proximo quadro marcar a saida. A vitrine ainda esta
  // viva daquele quadro e o veu ja voltou a zero — e esse soltar que nao pode
  // agir. Fecha a vitrine aqui mesmo; o proximo descanso_quadro ja veio fora.
  return ambienteKeyupOrfao();
}

#ifndef DESCANSO_SEM_GFX

#define DESC_ARTE_LARG   1920.0f
#define DESC_LOGO_W       820.0f
#define DESC_LOGO_H       220.0f
#define DESC_X            120.0f
#define DESC_BASE        (NV_TELA_H - 132.0f)
#define DESC_TEXTO_W     1080.0f
#define DESC_ESPERA_S       6.0f   // sem a arte seguinte pronta, quanto esperar no preto
#define DESC_ROTA_X        140.0f  // o bloco do relogio anda +-140 x +-80 px
#define DESC_ROTA_Y         80.0f
#define DESC_CICLO_MS      60000u  // o relogio fica num lugar por um minuto
#define DESC_TROCA_MS       1500u  // e leva 1,5 s para apagar e 1,5 s para acender
#define DESC_AMBIENTE_GAP_MS 1500u // pulo de relogio = volta de suspensao

static int   ativoAnt;
static int   estiloAt = ESM_ESTILO_VITRINE;
static int   fonteAt;
static float tempoAtivo;           // segundos desde que a tela de descanso entrou
static int   fila[DESC_FILA_MAX];
static int   filaN, filaPos;
static unsigned filaRev;
static float itemT;                // segundos dentro do item atual
static float esperaT;              // preto esperando a arte seguinte
static int   atual = -1;           // indice de catalogo na tela (ou -1)
static GLuint texArte, texLogo, texProx;
static GLuint texAmostra;          // fundo local do modo ambiente
static int   arteVista;            // a arte do primeiro titulo ja apareceu
static unsigned ultimoQuadroMs;    // detecta volta de suspensao no modo ambiente
static int   pedidoAbrir = -1;
static char  proxLinha[256];       // "Proxima estreia" do relogio, montada ao entrar
// Movimento ambiente do slide corrente (checkpoint 31): so o modo ambiente
// (flag) sorteia e aplica; no Legacy a arte continua parada (05/10).
static float ambMov[6] = { 1.00f, 1.06f, 0.0f, 0.0f, 0.0f, 0.0f };
static int   ambMovIdx = -1;
static int   ambMovTem;

static void avancarMovAmbiente(unsigned agora) {
  if (!DESC_AMBIENTE) { ambMovTem = 0; return; }
  ambMovIdx = descanso_ambient_movimento_sortear(ambMovIdx, agora);
  descanso_ambient_movimento(ambMovIdx, ambMov);
  ambMovTem = 1;
}

static unsigned sorteio(unsigned *e) { *e = *e * 1664525u + 1013904223u; return *e >> 8; }

static int origemAceita(const CatItem *c) {
  int i;
  if (!nOrigens) return 1;
  if (!c) return 0;
  for (i = 0; i < nOrigens; i++)
    if (!strcmp(c->origem, origens[i])) return 1;
  return 0;
}

static int itemServe(int i, int fonte) {
  const CatItem *c = cat_item(i);
  return c && origemAceita(c) &&
         descanso_item_serve(c->backdrop[0] != 0, c->titulo[0] != 0, c->naLista,
                             c->progresso, fonte);
}

// Sorteia a ordem da sessao. "Minha lista e Continuar" com menos de tres
// titulos cai no catalogo inteiro: tres trocas ja repetem.
static void montarFila(unsigned semente) {
  int n = cat_n(), i, fonte = fonteAt;
  filaN = 0; filaPos = 0;
  if (fonte == DESC_FONTE_LISTA) {
    int conta = 0;
    for (i = 0; i < n; i++) if (itemServe(i, fonte)) conta++;
    if (conta < 3) fonte = DESC_FONTE_CATALOGO;
  }
  for (i = 0; i < n && filaN < DESC_FILA_MAX; i++)
    if (itemServe(i, fonte)) fila[filaN++] = i;
  // Fisher-Yates sobre o que entrou.
  for (i = filaN - 1; i > 0; i--) {
    int j = (int)(sorteio(&semente) % (unsigned)(i + 1)), t = fila[i];
    fila[i] = fila[j]; fila[j] = t;
  }
  filaRev = cat_revisao();
}

static int itemDaFila(int pos) {
  int i;
  if (filaN <= 0) return -1;
  i = fila[((pos % filaN) + filaN) % filaN];
  return itemServe(i, DESC_FONTE_CATALOGO) ? i : -1;
}

static void montarProxima(void) {
  int i, n, melhor = 99, achou = -1;
  proxLinha[0] = 0;
  n = agenda_n();
  for (i = 0; i < n; i++) {
    const AgItem *a = agenda_lista(i);
    int d = a && a->dataProx[0] ? agenda_dias(a->dataProx) : AG_SEM_DATA;
    // Sem titulo a linha saia " · T2 E3 · amanha": estreia sem nome nao diz
    // nada a ninguem. A agenda preenche o titulo depois; ate la, fica a proxima.
    if (d >= 0 && d <= 7 && d < melhor && a->titulo[0]) { melhor = d; achou = i; }
  }
  if (achou >= 0) {
    const AgItem *a = agenda_lista(achou);
    char quando[64];
    agenda_falta(a->dataProx, quando, sizeof quando);
    if (a->temporada > 0 && a->episodio > 0)
      snprintf(proxLinha, sizeof proxLinha, i18n("%s · T%d E%d · %s"), a->titulo,
               a->temporada, a->episodio, quando);
    else snprintf(proxLinha, sizeof proxLinha, i18n("%s · %s"), a->titulo, quando);
  }
}

static void entrar(unsigned agora) {
  tempoAtivo = 0.0f;
  itemT = 0.0f; esperaT = 0.0f;
  atual = -1; texArte = texLogo = texProx = texAmostra = 0;
  arteVista = 0;
  montarFila(agora ^ 0x9e3779b9u);
  atual = itemDaFila(0);
  avancarMovAmbiente(agora);   // primeiro slide da sessao ja nasce com movimento
  if (app_na_home() && agenda_n() == 0) agenda_montar();
  montarProxima();
}

int descanso_indice_em_tela(void) {
  if (estiloAt != ESM_ESTILO_VITRINE || atual < 0 || !texArte) return -1;
  if (itemT < 0.6f || itemT > DESC_ITEM_S - DESC_SAI_S) return -1;
  return atual;
}
void descanso_pedir_abrir(void) {
  // No modo ambiente a tecla so acorda (como no app oficial: o OK nao abre o
  // titulo). O Legacy mantem "OK para abrir" na Home.
  if (DESC_AMBIENTE) return;
  pedidoAbrir = descanso_indice_em_tela();
}
int  descanso_pedido_abrir(void) { int v = pedidoAbrir; pedidoAbrir = -1; return v; }

void descanso_quadro(unsigned agora, float dt, int ativo, int estilo, int fonte) {
  const CatItem *c;
  int ambiente = DESC_AMBIENTE && estilo == ESM_ESTILO_VITRINE;
  int permitido = 1;
  if (dt < 0.0f) dt = 0.0f;
  if (dt > 0.1f) dt = 0.1f;
  estiloAt = estilo; fonteAt = fonte;
  if (ambiente) {
    // MODO AMBIENTE: so a VITRINE e a superficie do Nuvio oficial. Player,
    // login, escolha de perfil, setup e modal nunca recebem descanso; neles o
    // relogio de ociosidade e zerado para o veu nao comecar por baixo.
    int salto = ultimoQuadroMs && agora > ultimoQuadroMs + DESC_AMBIENTE_GAP_MS;
    int retomou = salto && (ativoAnt || esmaecer_estagio() != ESM_ACESO);
    permitido = app_ambiente_pode();
    if (retomou || !permitido) {
      if (ativoAnt) {
        printf("[descanso] ambiente sai t=%u motivo=%s dur=%.1fs item=%d\n",
               agora, retomou ? "retomada" : "rota", tempoAtivo, atual);
        fflush(stdout);
      }
      ativoAnt = 0; atual = -1; texArte = texLogo = texProx = texAmostra = 0;
      faseAtual = DESC_AMBIENTE_FORA;
      // Congela o relogio de ociosidade enquanto a rota nao e elegivel (o
      // oficial faz lastInteraction = agora a cada tick bloqueado), sem apagar
      // a marca da tecla que acabou de acordar: a repeticao dela nao age.
      (void)esmaecer_entrada(agora, 0);
      ultimoQuadroMs = agora;
      return;
    }
  }
  ultimoQuadroMs = agora;
  if (!ativo) {
    if (ativoAnt) {
      printf("[descanso] sair t=%u dur=%.1fs estilo=%d item=%d tex=%u/%u/%u pedido=%d\n",
             agora, tempoAtivo, estilo, atual, texArte, texLogo, texProx, pedidoAbrir);
      fflush(stdout);
      // A tecla que acordou tambem tem o KEYUP engolido (app_evento); no
      // Legacy (Relogio/so escurecer) nada muda.
      if (ambiente) descanso_ambiente_marcar_acordou();
    }
    ativoAnt = 0; atual = -1; texArte = texLogo = texProx = texAmostra = 0;
    faseAtual = DESC_AMBIENTE_FORA;
    return;
  }
  if (!ativoAnt) {
    printf("[descanso] entrar t=%u estilo=%d fonte=%d catalogo=%d rev=%u\n",
           agora, estilo, fonte, cat_n(), cat_revisao());
    fflush(stdout);
    entrar(agora);
    printf("[descanso] pronto t=%u fila=%d item=%d\n", agora, filaN, atual);
    fflush(stdout);
  }
  ativoAnt = 1;
  tempoAtivo += dt;
  if (estilo != ESM_ESTILO_VITRINE) { faseAtual = DESC_AMBIENTE_FORA; return; }
  // Catalogo trocado no meio (sync, perfil): sorteia de novo, sem cortar o atual.
  if (filaRev != cat_revisao()) { montarFila(agora); filaPos = 0; }
  if (atual < 0) { atual = itemDaFila(filaPos); itemT = 0.0f; avancarMovAmbiente(agora); }
  c = atual >= 0 ? cat_item(atual) : NULL;
  texArte = c ? tex_obter_larg(c->backdrop, DESC_ARTE_LARG) : 0;
  texLogo = c && c->logo[0] ? tex_obter_logo_larg(c->logo, DESC_LOGO_W) : 0;
  // A arte chegou DEPOIS da amostra local: pula o fade de entrada do preto e
  // entra ja visivel, senao o primeiro segundo da vitrine piscava escuro no
  // meio do fundo local que ja estava na tela.
  if (ambiente && texArte && !arteVista) { arteVista = 1; itemT = DESC_ENTRA_S; }
  // Fundo local imediato enquanto a arte do titulo nao chega. Nao entra na
  // fila nem no "OK abre": e so o que o modo ambiente mostra no primeiro
  // segundo, mesmo sem rede ou sem catalogo. No Legacy nada pede amostra.
  if (ambiente) {
    if (!texArte && arteAmostra[0])
      texAmostra = tex_obter_larg(arteAmostra, DESC_ARTE_LARG);
    else if (texArte) texAmostra = 0;
  }
  faseAtual = ambiente
      ? descanso_ambiente_fase(1, 1, estilo, texArte != 0, texAmostra != 0)
      : DESC_AMBIENTE_FORA;
  // O relogio do item so anda com a arte na tela: sem isto o fade de entrada
  // gastaria o tempo baixando.
  if (texArte || !c) itemT += dt;
  // A arte do PROXIMO ja vai sendo pedida na metade do atual. No modo
  // ambiente (flag) quem decide e a politica limitada do gap A10 (so o
  // proximo slide, so com a arte corrente pronta); o Legacy mantem a regra
  // anterior, palavra por palavra.
  { int prox = itemDaFila(filaPos + 1);
    const CatItem *p = prox >= 0 ? cat_item(prox) : NULL;
    int precarregar = ambiente
        ? (descanso_ambiente_preload_qtd(filaN) > 0 &&
           descanso_ambiente_preload_deve(1, texArte != 0,
                                          p && p->backdrop[0], itemT, DESC_ITEM_S))
        : (p && itemT > DESC_ITEM_S * 0.5f);
    texProx = precarregar ? tex_obter_larg(p->backdrop, DESC_ARTE_LARG) : 0;
    if (precarregar && p->logo[0]) (void)tex_obter_logo_larg(p->logo, DESC_LOGO_W);
    if (itemT >= DESC_ITEM_S) {
      // No preto ate a arte seguinte chegar; sem ela em DESC_ESPERA_S, pula.
      esperaT += dt;
      if (texProx || esperaT > DESC_ESPERA_S || !p) {
        filaPos += (texProx || !p) ? 1 : 2;
        atual = itemDaFila(filaPos);
        itemT = 0.0f; esperaT = 0.0f;
        avancarMovAmbiente(agora);
      }
    }
  }
}

// Ver descanso_engolir_keyup: o KEYUP que chega antes do quadro de saida.
static int ambienteKeyupOrfao(void) {
  if (!DESC_AMBIENTE) return 0;   // Legacy: o soltar nunca era engolido
  if (!ativoAnt || estiloAt != ESM_ESTILO_VITRINE) return 0;
  if (esmaecer_estagio() != ESM_ACESO) return 0;
  printf("[descanso] ambiente keyup t=%u (mesmo lote do acordar)\n",
         ultimoQuadroMs);
  fflush(stdout);
  ativoAnt = 0; atual = -1; texArte = texLogo = texProx = texAmostra = 0;
  faseAtual = DESC_AMBIENTE_FORA;
  return 1;
}

static float suave(float t) {
  if (t <= 0.0f) return 0.0f;
  if (t >= 1.0f) return 1.0f;
  return t * t * (3.0f - 2.0f * t);
}

// Hora "HH:MM" e a data por extenso, recalculadas so quando o minuto vira.
static void horaAgora(char *hora, size_t nh, char *suf, size_t ns, char *data, size_t nd, float *segFrac) {
  static const char *DIA[7] = { "domingo", "segunda-feira", "ter\xc3\xa7" "a-feira", "quarta-feira",
                                "quinta-feira", "sexta-feira", "s\xc3\xa1" "bado" };
  time_t t = time(NULL);
  struct tm lt;
  hora[0] = 0; if (suf && ns) suf[0] = 0; if (data) data[0] = 0;
  if (!localtime_r(&t, &lt)) return;
  hora_tela_partes(hora, nh, suf, ns, &lt);
  if (data) snprintf(data, nd, i18n("%s, %d de %s"), i18n(DIA[lt.tm_wday]), lt.tm_mday,
                     i18n(agenda_mes_nome(lt.tm_mon + 1)));
  if (segFrac) *segFrac = (float)lt.tm_sec / 60.0f;
}

// --- RELOGIO -----------------------------------------------------------------
static void desenharRelogio(unsigned agora, float a) {
  char hora[12], suf[4], data[96];
  float seg, px, py, cx, cy, ar, ag, ab, s = (float)agora / 1000.0f;
  int reduz = ajustes_animacoes_reduzidas();
  TxtLinha lh, ld, lp;
  horaAgora(hora, sizeof hora, suf, sizeof suf, data, sizeof data, &seg);
  // O bloco troca de lugar A CADA CICLO (painel OLED) e fica PARADO dentro
  // dele, em pixel inteiro: andar um pouco a cada quadro deixava o numeral e a
  // data tremendo (texto em posicao fracionaria muda de amostragem todo quadro).
  // A troca nunca e um salto: nos ultimos DESC_TROCA_MS do ciclo o bloco
  // apaga devagar, muda de lugar no escuro e acende devagar no novo. Pedido do
  // dono, 05/10.
  { unsigned n = agora / DESC_CICLO_MS, f = agora % DESC_CICLO_MS;
    descanso_rota((float)n * 7.0f, &px, &py);
    a *= f < DESC_TROCA_MS ? suave((float)f / DESC_TROCA_MS)
       : f > DESC_CICLO_MS - DESC_TROCA_MS ? suave((float)(DESC_CICLO_MS - f) / DESC_TROCA_MS) : 1.0f; }
  cx = floorf(NV_TELA_W * 0.5f + (px * 2.0f - 1.0f) * DESC_ROTA_X);
  cy = floorf(NV_TELA_H * 0.5f + (py * 2.0f - 1.0f) * DESC_ROTA_Y);
  (void)s; (void)reduz;
  ajustes_acento(&ar, &ag, &ab);
  // Aurora: duas manchas muito fracas na cor de destaque, andando devagar.
  { float t = 0.0f;   // parada: so muda de lugar com o bloco
    GfxRect l1 = { cx - 900.0f + sinf(t * 0.11f) * 120.0f, cy - 640.0f, 1300.0f, 1300.0f };
    GfxRect l2 = { cx - 200.0f, cy - 760.0f + cosf(t * 0.09f) * 110.0f, 1200.0f, 1200.0f };
    gfx_rect(l1, 0, GFX_SOMBRA, 1.0f, 0, 0, 0.5f, ar, ag, ab, 0.10f * a);
    gfx_rect(l2, 0, GFX_SOMBRA, 1.0f, 0, 0, 0.5f, ab, ar * 0.6f, ag, 0.06f * a); }
  // Brilho maximo do numeral em ~60% (OLED).
  lh = txt_linha(TXT_DESC_HORA, hora, 236, 238, 244, 255);
  if (lh.tex) {
    float x = floorf(cx - (float)lh.w * 0.5f), y = floorf(cy - (float)lh.h * 0.62f);
    txt_desenhar_alpha(lh, x, y, 0.62f * a);
    // 12 h: o "AM/PM" ao lado do numeral, na fonte comum (a do numeral so tem
    // digitos e ':'), alinhado pelo topo dos digitos. Nao entra na largura do
    // bloco: o numeral continua centrado como em 24 h.
    if (suf[0]) {
      TxtLinha ls = txt_linha(TXT_HEADLINE, suf, 236, 238, 244, 255);
      txt_desenhar_alpha(ls, x + (float)lh.w + 18.0f, y + (float)lh.h * 0.22f, 0.55f * a);
    }
    // A linha do minuto: trilho apagado e o trecho cheio no destaque.
    { float yl = y + (float)lh.h * 0.98f, w = (float)lh.w;
      gfx_cor((GfxRect){ x, yl, w, 2.0f }, 0, 1, 1, 1, 0.10f * a);
      gfx_cor((GfxRect){ x, yl, w * seg, 2.0f }, 0, ar, ag, ab, 0.70f * a);
      ld = txt_linha(TXT_HEADLINE, data, 200, 204, 212, 255);
      txt_desenhar_alpha(ld, floorf(cx - (float)ld.w * 0.5f), yl + 30.0f, 0.62f * a);
      if (proxLinha[0]) {
        TxtLinha k = txt_linha(TXT_CAPTION2, i18n("Próxima estreia"), 150, 154, 164, 255);
        lp = txt_linha_corta(TXT_CALLOUT, proxLinha, 210, 214, 222, 255, 1100.0f);
        txt_desenhar_alpha(k, floorf(cx - (float)k.w * 0.5f), yl + 30.0f + (float)ld.h + 40.0f, 0.5f * a);
        txt_desenhar_alpha(lp, floorf(cx - (float)lp.w * 0.5f),
                           yl + 30.0f + (float)ld.h + 40.0f + (float)k.h + 8.0f, 0.55f * a);
      } }
  }
}

// --- VITRINE -----------------------------------------------------------------
static void metaDe(const CatItem *c, char *dst, size_t n) {
  // "2022 · 3 temporadas · Drama · Mistério": o meta do catalogo e os dois
  // primeiros generos, sem o "Programa de TV"/"Filme" que abre a lista.
  char g[160], *p, *q;
  int k = 0;
  snprintf(dst, n, "%s", c->meta);
  snprintf(g, sizeof g, "%s", c->genero);
  for (p = g; p && *p && k < 2; p = q) {
    size_t z;
    q = strstr(p, "\xc2\xb7");
    if (q) { *q = 0; q += 2; }
    // O catalogo separa com " · " ou "  ·  ": apara os dois lados.
    while (*p == ' ') p++;
    z = strlen(p);
    while (z > 0 && p[z - 1] == ' ') p[--z] = 0;
    if (!*p || !strcmp(p, "Programa de TV") || !strcmp(p, "Filme") || !strcmp(p, "S\xc3\xa9rie")) continue;
    if (dst[0]) strncat(dst, " \xc2\xb7 ", n - strlen(dst) - 1);
    strncat(dst, i18n(p), n - strlen(dst) - 1);
    k++;
  }
}

static void primeiraFrase(const char *s, char *dst, size_t n) {
  const char *f = strstr(s, ". ");
  size_t k = f ? (size_t)(f - s) + 1 : strlen(s);
  if (k >= n) k = n - 1;
  memcpy(dst, s, k); dst[k] = 0;
}

// Fundo local do modo ambiente: a amostra do pacote (00.jpg) quando ela ja
// chegou; antes disso, um gradiente escuro com a cor de destaque. Nunca preto
// absoluto — e o "carregando" do descanso.
static void desenharFundoAmostra(float a) {
  GfxRect tela = { 0, 0, NV_TELA_W, NV_TELA_H };
  float ar, ag, ab;
  if (a <= 0.0f) return;
  ajustes_acento(&ar, &ag, &ab);
  gfx_cor(tela, 0.0f, 0.012f, 0.016f, 0.024f, a);
  gfx_rect((GfxRect){ -240.0f, -140.0f, NV_TELA_W + 480.0f, NV_TELA_H + 280.0f },
           0, GFX_SOMBRA, 1.0f, 0, 0, 0.5f, ar, ag, ab, 0.16f * a);
  if (texAmostra) {
    gfx_tex_aspect_atual = tex_aspecto(arteAmostra);
    gfx_card_forcar_cover_atual = 1.0f;
    gfx_rect(tela, texAmostra, GFX_CARD, 0, 0, 0, 0.0f, 1, 1, 1, 0.92f * a);
    gfx_card_forcar_cover_atual = 0.0f;
    gfx_tex_aspect_atual = 0.0f;
  }
  // Pulso discreto da cor de destaque: diz "carregando" sem texto novo e sem
  // ficar no mesmo pixel (OLED).
  { float p = 0.45f + 0.35f * (0.5f + 0.5f * sinf(tempoAtivo * 1.7f));
    gfx_cor((GfxRect){ DESC_X, NV_TELA_H - 52.0f, 190.0f * p, 3.0f },
            0, ar, ag, ab, 0.85f * a); }
}

static void desenharVitrine(unsigned agora, float a) {
  const CatItem *c = atual >= 0 ? cat_item(atual) : NULL;
  float t = itemT, ent, sai, vis, u;
  int semArte;
  char hora[8];
  (void)agora;
  if (!c) {
    if (filaN <= 0) {
      // Legacy: catalogo sem fundo nenhum cai no relogio. Modo ambiente: o
      // oficial nao tem relogio; mostra so o fundo local, sem numero parado.
      if (DESC_AMBIENTE) desenharFundoAmostra(a);
      else desenharRelogio(agora, a);
    }
    return;
  }
  semArte = !texArte;
  if (semArte && !DESC_AMBIENTE) return;   // Legacy: sem arte, nada na tela
  if (semArte) {
    // A amostra local entra na hora; a arte do titulo troca por cima quando o
    // decoder entrega. O texto tambem entra desde o primeiro quadro.
    if (DESC_AMBIENTE) desenharFundoAmostra(a);
    t = tempoAtivo;
  }
  ent = suave(t / DESC_ENTRA_S);
  sai = !semArte && t > DESC_ITEM_S - DESC_SAI_S
      ? suave((t - (DESC_ITEM_S - DESC_SAI_S)) / DESC_SAI_S) : 0.0f;
  vis = ent * (1.0f - sai) * a;
  u = 0.0f;
  // A arte PARADA no Legacy, so com o cruzamento na troca. O Ken Burns
  // tremia na TV: a capa reamostrada em posicao fracionaria a cada quadro.
  // Pedido do dono, 05/10. No modo ambiente (flag) vale o movimento oficial
  // (ambient-motion, 12950 ms LINEAR): a caixa expande pela escala e anda
  // pelo translate, sempre cobrindo a tela (em todos os 7 movimentos a
  // margem da escala supera o deslocamento).
  if (texArte) { GfxRect r = { 0, 0, NV_TELA_W, NV_TELA_H };
    int modo = GFX_CARD;
    (void)u;
    if (DESC_AMBIENTE && ambMovTem) {
      float esc, dx, dy;
      descanso_ambient_transform(t * 1000.0f, ambMov, &esc, &dx, &dy);
      r.w = NV_TELA_W * esc; r.h = NV_TELA_H * esc;
      r.x = (NV_TELA_W - r.w) * 0.5f + dx * NV_TELA_W;
      r.y = (NV_TELA_H - r.h) * 0.5f + dy * NV_TELA_H;
      modo = GFX_SNAP;   // arte oficial sem o escurecer de capa nao focada
    }
    gfx_tex_aspect_atual = tex_aspecto(c->backdrop);
    gfx_card_forcar_cover_atual = 1.0f;
    gfx_rect(r, texArte, modo, 0, 0, 0, 0.0f, 1, 1, 1, vis);
    gfx_card_forcar_cover_atual = 0.0f;
    gfx_tex_aspect_atual = 0.0f; }
  // Veus: base forte (texto), topo leve (hora), e a sombra no canto do texto.
  // Cena clara nao pode apagar o titulo.
  gfx_rect((GfxRect){ -700.0f, 260.0f, 2300.0f, 1500.0f }, 0, GFX_SOMBRA, 1.0f, 0, 0, 0.5f,
           0, 0, 0, 0.80f * vis);
  gfx_rect((GfxRect){ 0, NV_TELA_H - 640.0f, NV_TELA_W, 640.0f }, 0, GFX_VEU_BAIXO,
           0, 0, 0, 0, 0, 0, 0, 0.94f * vis);
  gfx_rect((GfxRect){ 0, 0, NV_TELA_W, 240.0f }, 0, GFX_VEU_TOPO,
           0, 0, 0, 0, 0, 0, 0, 0.55f * vis);

#if DESC_AMBIENTE
  {
    // Official ambient copy (ambientMode.js nextSlide + components-61.css):
    // logo-or-title centered in the 58.33vw box (left 7.5vw), copy bottom
    // at 11.85vh, genres line only below (margin-top 2.59vh). No source
    // label, meta line, synopsis or progress dash in ambient mode.
    float caixaW = NV_TELA_W * .5833f;
    float centro = NV_TELA_W * .075f + caixaW * .5f;
    float yBase = NV_TELA_H - NV_TELA_H * .1185f;
    char gen[160] = "";
    {
      char g2[160], *p, *q;
      int k2 = 0;
      snprintf(g2, sizeof g2, "%s", c->genero);
      for (p = g2; p && *p && k2 < 2; p = q) {
        size_t z;
        q = strstr(p, "\xc2\xb7");
        if (q) { *q = 0; q += 2; }
        while (*p == ' ') p++;
        z = strlen(p);
        while (z > 0 && p[z - 1] == ' ') p[--z] = 0;
        if (!*p || !strcmp(p, "Programa de TV") || !strcmp(p, "Filme") || !strcmp(p, "S\xc3\xa9rie")) continue;
        if (gen[0]) strncat(gen, "  \xc2\xb7  ", sizeof gen - strlen(gen) - 1);
        strncat(gen, i18n(p), sizeof gen - strlen(gen) - 1);
        k2++;
      }
    }
    TxtLinha lg = gen[0] ? txt_linha_corta(TXT_G28R, gen, 255, 255, 255, (int)(.85f * 255.0f), caixaW) : (TxtLinha){ 0 };
    float topoCopy = yBase - (lg.tex ? (float)lg.h : 0.0f);
    float respiro = lg.tex ? NV_TELA_H * .0259f : 0.0f;
    if (texLogo) {
      float ap = tex_aspecto(c->logo), w, h;
      if (ap <= 0.0f) ap = 4.0f;
      w = NV_TELA_W * .4792f; h = w / ap;
      if (h > NV_TELA_H * .2778f) { h = NV_TELA_H * .2778f; w = h * ap; }
      GfxModo m = tex_marca_escura(c->logo) ? GFX_MARCA : GFX_TEXTO;
      gfx_rect((GfxRect){ centro - w * .5f, topoCopy - respiro - h, w, h }, texLogo, m,
               0, 0, 0, 0.0f, 1, 1, 1, vis);
    } else {
      TxtLinha lt = txt_linha_corta(TXT_TITULO1, c->titulo, 255, 255, 255, 255, caixaW);
      txt_desenhar_alpha(lt, centro - (float)lt.w * .5f, topoCopy - respiro - (float)lt.h, vis);
    }
    if (lg.tex) txt_desenhar_alpha(lg, centro - (float)lg.w * .5f, yBase - (float)lg.h, vis);
  }
#else
  // O texto entra em cascata: cada linha 0,45 s depois da anterior.
  { float y = DESC_BASE, k[5];
    int i, okHome = app_na_home();
    char meta[256], sin[400];
    TxtLinha lMeta, lSin, lFonte, lOk = { 0 };
    for (i = 0; i < 5; i++) {
      float e = suave((t - 1.6f - (float)i * 0.45f) / 0.8f);
      k[i] = e * (1.0f - sai) * a;
    }
    metaDe(c, meta, sizeof meta);
    primeiraFrase(c->sinopse, sin, sizeof sin);
    lFonte = txt_linha(TXT_CAPTION2, c->naLista ? i18n("Na sua lista")
                                     : c->progresso > 0 ? i18n("Continuar assistindo")
                                     : i18n("No seu catálogo"), 190, 194, 204, 255);
    lMeta = txt_linha_corta(TXT_HERO_META, meta, 226, 228, 234, 255, DESC_TEXTO_W);
    lSin = sin[0] ? txt_linha_corta(sinopse_estilo(TXT_HERO_SIN), sin, 200, 204, 212, 255, DESC_TEXTO_W)
                  : (TxtLinha){ 0 };
    if (okHome && !DESC_AMBIENTE)
      lOk = txt_linha(TXT_CAPTION2, i18n("OK para abrir"), 240, 242, 246, 255);
    // De baixo para cima: dica, sinopse, meta, titulo, origem.
    if (lOk.tex) {
      float pw = (float)lOk.w + 44.0f, ph = 46.0f;
      GfxRect pill = { DESC_X, y - ph, pw, ph };
      float sobe = (1.0f - k[4]) * 12.0f;
      pill.y += sobe;
      gfx_cor(pill, 0.5f, 1, 1, 1, 0.16f * k[4]);
      txt_desenhar_alpha(lOk, DESC_X + 22.0f, pill.y + (ph - (float)lOk.h) * 0.5f, k[4]);
      y -= ph + 34.0f;
    }
    if (lSin.tex) {
      y -= (float)lSin.h;
      txt_desenhar_alpha(lSin, DESC_X, y + (1.0f - k[3]) * 12.0f, k[3]);
      y -= 16.0f;
    }
    y -= (float)lMeta.h;
    txt_desenhar_alpha(lMeta, DESC_X, y + (1.0f - k[2]) * 12.0f, k[2]);
    y -= 26.0f;
    if (texLogo) {
      float ap = tex_aspecto(c->logo), w, h;
      if (ap <= 0.0f) ap = 4.0f;
      h = DESC_LOGO_H; w = h * ap;
      if (w > DESC_LOGO_W) { w = DESC_LOGO_W; h = w / ap; }
      y -= h;
      { GfxModo m = tex_marca_escura(c->logo) ? GFX_MARCA : GFX_TEXTO;
        gfx_rect((GfxRect){ DESC_X, y + (1.0f - k[1]) * 14.0f, w, h }, texLogo, m,
                 0, 0, 0, 0.0f, 1, 1, 1, k[1]); }
    } else {
      TxtLinha lt = txt_linha_corta(TXT_TITULO1, c->titulo, 255, 255, 255, 255, DESC_TEXTO_W);
      y -= (float)lt.h;
      txt_desenhar_alpha(lt, DESC_X, y + (1.0f - k[1]) * 14.0f, k[1]);
    }
    y -= 22.0f + (float)lFonte.h;
    txt_desenhar_alpha(lFonte, DESC_X, y + (1.0f - k[0]) * 10.0f, 0.8f * k[0]);
  }
#endif

  // Sem hora na Vitrine (05/10, dono): numero parado no mesmo canto por
  // horas e o que marca painel OLED. So o quanto falta para o proximo.
  (void)hora;
#if !DESC_AMBIENTE
  if (semArte) return;   // sem arte ainda nao ha "proximo slide" para medir
  { float w = 150.0f, x = NV_TELA_W - 110.0f - w, y = NV_TELA_H - 92.0f;
    float p = t / DESC_ITEM_S;
    if (p > 1.0f) p = 1.0f;
    gfx_cor((GfxRect){ x, y, w, 3.0f }, 0.5f, 1, 1, 1, 0.14f * a);
    gfx_cor((GfxRect){ x, y, w * p, 3.0f }, 0.5f, 1, 1, 1, 0.70f * a); }
#endif
}

void descanso_desenhar(unsigned agora) {
  // O descanso aparece devagar sobre o preto, nunca de uma vez.
  float a = suave(tempoAtivo / 1.2f);
  if (a <= 0.0f) return;
  if (estiloAt == ESM_ESTILO_VITRINE) desenharVitrine(agora, a);
  else desenharRelogio(agora, a);
}

#endif
