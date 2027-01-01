// O nucleo puro da traducao de numeracao (src/epmapa.c) contra os cenarios do
// web: core/tracking/episodeAirDateMapping.test.mjs (porte de Android
// TraktEpisodeAirDateMappingTest) e as regras de titulo/estrutura do
// episodeMapping.js. Sem rede, sem SDL.
//
//   bash tests/epmapa.sh
#include "../src/epmapa.h"
#include <stdio.h>
#include <string.h>

static int falhas;
#define CHECA(c, msg) do { if (!(c)) { printf("FALHOU: %s (linha %d)\n", msg, __LINE__); falhas++; } } while (0)

#define HORA (60LL * 60 * 1000)
#define SEMANA (7LL * 24 * HORA)
#define INICIO 1365948900000LL

static EmapaEp ep(int temporada, int episodio, long long arMs) {
  EmapaEp e;
  memset(&e, 0, sizeof e);
  e.temporada = temporada; e.episodio = episodio; e.arMs = arMs;
  return e;
}

// weekly() do .mjs: `count` episodios por temporada; `abs` numera ABSOLUTO
// (1..n no show todo); `pular` tira o SLOT DE EXIBICAO (o buraco fica nas
// datas, nao na numeracao) — o slot comeca em 1.
static int weekly(const int *contagens, int nTemp, int abs, const int *pular,
                  int nPular, long long desloc, EmapaEp *saida) {
  int absoluto = 0, slot = 0, n = 0, t;
  for (t = 0; t < nTemp; t++) {
    int dentro = 0;
    while (dentro < contagens[t]) {
      int k, pulado = 0;
      slot++;
      for (k = 0; k < nPular; k++) if (pular[k] == slot) { pulado = 1; break; }
      if (pulado) continue;
      absoluto++;
      dentro++;
      saida[n++] = ep(t + 1, abs ? absoluto : dentro, INICIO + slot * SEMANA + desloc);
    }
  }
  return n;
}

int main(void) {
  // ---- titulos: normalizacao e o numero repetido que nunca casa
  char n[160];
  epmapa_titulo_norm("  Episode   5! ", n, sizeof n);
  CHECA(!strcmp(n, "episode 5"), "normalizacao abaixa e colapsa espacos");
  CHECA(!epmapa_titulo_util("episode 5") && !epmapa_titulo_util("ep 5") &&
        !epmapa_titulo_util("e 5"), "titulo que so repete o numero nao e util");
  CHECA(epmapa_titulo_util("e5") && epmapa_titulo_util("pilot") &&
        epmapa_titulo_util("episode five"), "E5 junto, nome e frase sao uteis");

  // ---- datas: instante com zona e data solta (meia-noite UTC)
  CHECA(epmapa_ar_ms("2013-04-14T14:15:00.000Z") == 1365948900000LL, "instante ISO");
  CHECA(epmapa_ar_ms("2013-04-14") == 1365897600000LL, "data solta = meia-noite UTC");
  CHECA(epmapa_ar_ms("2013-04-14T14:15:00.000+02:00") == 1365941700000LL, "offset -02:00");
  CHECA(epmapa_ar_ms("2013-04-14T14:15:00.000") == 0 && epmapa_ar_ms("soon") == 0,
        "T sem zona e lixo valem 0");

  // ---- estrutura de temporadas
  { EmapaEp a[3], b[3];
    a[0] = ep(1, 1, 0); a[1] = ep(1, 2, 0); a[2] = ep(2, 1, 0);
    b[0] = ep(1, 1, 0); b[1] = ep(1, 2, 0); b[2] = ep(2, 1, 0);
    CHECA(epmapa_mesma_estrutura(a, 3, b, 3), "mesma estrutura");
    CHECA(epmapa_mesmos_numeros(a, 3, b, 3), "mesmos numeros");
    b[1] = ep(1, 3, 0);
    CHECA(epmapa_mesma_estrutura(a, 3, b, 3) && epmapa_mesmos_numeros(a, 3, b, 3),
          "mesma estrutura com contagens iguais (os numeros de episodio nao entram)");
    b[2] = ep(3, 1, 0);
    CHECA(!epmapa_mesma_estrutura(a, 3, b, 3), "temporada 3 em vez de 2 muda a estrutura"); }

  // (1) EPISODIO QUE SO A ALVO NAO TEM: os seguintes NAO deslocam do ar.
  { EmapaEp addon[32], trakt[32];
    int pa = 0, pt = 0;
    int cAddon[2] = { 8, 12 }, cTrakt[1] = { 20 }, pular[1] = { 10 };
    EmapaEp fora;
    pa = weekly(cAddon, 2, 0, pular, 1, 4 * HORA, addon);
    pt = weekly(cTrakt, 1, 1, NULL, 0, 0, trakt);
    CHECA(pa == 20 && pt == 20, "listas do cenario 1 (o slot 10 pula a DATA, nao o episodio)");
    CHECA(epmapa_addon_para_provedor(2, 5, NULL, NULL, addon, pa, trakt, pt, 0, &fora) &&
          fora.temporada == 1 && fora.episodio == 14 && fora.arMs == trakt[13].arMs,
          "S2E5 do add-on vai a S1E14 do provedor (S2E2 nao existe la)"); }

  // (2) SEM DATA PROPRIA: conta a partir do confirmado mais proximo.
  { EmapaEp addon[32], trakt[32];
    int pa, pt, i;
    int cAddon[2] = { 8, 12 }, cTrakt[1] = { 20 }, pular[1] = { 10 };
    EmapaEp fora;
    pa = weekly(cAddon, 2, 0, pular, 1, 0, addon);
    for (i = 0; i < pa; i++)
      if (addon[i].temporada == 2 && addon[i].episodio == 7) addon[i].arMs = 0;
    pt = weekly(cTrakt, 1, 1, NULL, 0, 0, trakt);
    CHECA(epmapa_addon_para_provedor(2, 7, NULL, NULL, addon, pa, trakt, pt, 0, &fora) &&
          fora.episodio == 16, "sem data, ancora no vizinho datado (S1E16)"); }

  // (3) LEITURA DE VOLTA: provedor S1E14 cai no add-on S2E5.
  { EmapaEp addon[32], trakt[32];
    int pa, pt;
    int cAddon[2] = { 8, 12 }, cTrakt[1] = { 20 }, pular[1] = { 10 };
    EmapaEp fora;
    pa = weekly(cAddon, 2, 0, pular, 1, -30 * HORA, addon);
    pt = weekly(cTrakt, 1, 1, NULL, 0, 0, trakt);
    CHECA(epmapa_provedor_para_addon(1, 14, NULL, NULL, addon, pa, trakt, pt, &fora) &&
          fora.temporada == 2 && fora.episodio == 5, "S1E14 do provedor volta a S2E5"); }

  // (4) DATA SOLTA QUE DISCORDA DOS VIZINHOS: ignorada, cai na posicao.
  { EmapaEp addon[16], trakt[16];
    int pa, pt, i;
    int dez[1] = { 10 };
    EmapaEp fora;
    pt = weekly(dez, 1, 1, NULL, 0, 0, trakt);
    pa = weekly(dez, 1, 0, NULL, 0, 0, addon);
    for (i = 0; i < pa; i++) {
      if (i == 3) addon[i].arMs = trakt[4].arMs;   // mentira solta no meio
      if (i == 4) addon[i].arMs = 0;
    }
    CHECA(epmapa_addon_para_provedor(1, 4, NULL, NULL, addon, pa, trakt, pt, 0, &fora) &&
          fora.episodio == 4, "data isolada discordante nao desloca (fica no 4)"); }

  // (5) EPISODIOS DIARIOS: datas perto demais, cai no MESMO NUMERO na escrita.
  { EmapaEp addon[64], trakt[64];
    int pa = 0, pt = 0, i;
    EmapaEp fora;
    const long long dia = 24LL * HORA;
    for (i = 1; i <= 30; i++) addon[pa++] = ep(1, i, INICIO + i * dia);
    for (i = 1; i <= 30; i++) addon[pa++] = ep(2, i, INICIO + (30 + i) * dia);
    for (i = 1; i <= 28; i++) trakt[pt++] = ep(1, i, INICIO + i * dia);
    for (i = 1; i <= 30; i++) trakt[pt++] = ep(2, i, INICIO + (30 + i) * dia);
    CHECA(epmapa_addon_para_provedor(2, 10, NULL, NULL, addon, pa, trakt, pt, 1, &fora) &&
          fora.temporada == 2 && fora.episodio == 10,
          "diarios: mesmo numero vence na escrita (S2E10)"); }

  // (6) TITULO UNICO na alvo vence tudo; o repetido nunca casa.
  { EmapaEp addon[2], trakt[2];
    EmapaEp fora;
    addon[0] = ep(1, 1, INICIO); addon[1] = ep(1, 2, INICIO + SEMANA);
    trakt[0] = ep(1, 1, INICIO + 3 * SEMANA); trakt[1] = ep(1, 2, INICIO + 4 * SEMANA);
    strcpy(trakt[0].titulo, "Winter Is Coming");
    strcpy(trakt[1].titulo, "The Kingsroad");
    strcpy(addon[0].titulo, "Winter  Is Coming!");   // normaliza igual
    CHECA(epmapa_addon_para_provedor(1, 1, NULL, NULL, addon, 2, trakt, 2, 0, &fora) &&
          fora.episodio == 1, "titulo unico da alvo casa apesar das datas");
    strcpy(addon[0].titulo, "Episode 5");
    CHECA(epmapa_addon_para_provedor(1, 1, NULL, NULL, addon, 2, trakt, 2, 0, &fora) &&
          fora.episodio == 1, "titulo repetido nao casa; data/posicao decide"); }

  // (7) SEM CAMINHO: fonte ou alvo vazias e pedido ausente devolvem 0.
  { EmapaEp fora;
    EmapaEp a = ep(1, 1, 0);
    CHECA(!epmapa_remap(1, 1, NULL, NULL, NULL, 0, &a, 1, 0, &fora), "fonte vazia");
    CHECA(!epmapa_remap(1, 1, NULL, NULL, &a, 1, NULL, 0, 0, &fora), "alvo vazia");
    CHECA(!epmapa_remap(3, 3, NULL, NULL, &a, 1, &a, 1, 0, &fora), "pedido sem casamento"); }

  // (8) VIDEOID manda antes da temporada/episodio.
  { EmapaEp addon[2], trakt[2];
    EmapaEp fora;
    addon[0] = ep(1, 1, INICIO); addon[1] = ep(1, 2, INICIO + SEMANA);
    trakt[0] = ep(1, 1, INICIO); trakt[1] = ep(1, 2, INICIO + SEMANA);
    strcpy(addon[1].videoId, "v-abc");
    strcpy(trakt[0].videoId, "v-abc");
    CHECA(epmapa_addon_para_provedor(1, 2, "v-abc", NULL, addon, 2, trakt, 2, 0, &fora) &&
          fora.episodio == 2, "videoId acha o episodio na FONTE (a alvo sai pelas datas)"); }

  printf(falhas ? "epmapa: %d falha(s)\n" : "epmapa: ok\n", falhas);
  return falhas ? 1 : 0;
}
