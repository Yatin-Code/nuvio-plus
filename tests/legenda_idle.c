/* Regression guard, not a reproduction of webOS issue #484: exercise the
 * public overlay and OLED-idle APIs without player internals or real time. */
#include "legenda.h"
#include "esmaecer.h"
#include <assert.h>
const char *i18n(const char *text) { return text; }
#include <stdio.h>
#include <string.h>

char *rede_baixar(const char *url, int segundos) {
  (void)url; (void)segundos; return NULL;
}
char *rede_baixar_bin(const char *url, int segundos, long *n) {
  (void)url; (void)segundos; (void)n; return NULL;
}

static void cueIndex(void) {
  const char *srt =
    "1\n00:00:02,000 --> 00:00:04,000\nFirst\n\n"
    "2\n00:00:01,000 --> 00:00:03,000\nSecond\n\n"
    "3\n00:00:03,000 --> 00:00:03,001\nBlink\n\n";
  LegendaDocumentoInfo info = {0};
  LegendaDocumento *doc = legenda_documento_criar(srt, &info);
  LegendaCue v[3];
  assert(doc);
  legenda_definir_corpo(srt);
  for (int d = 0; d < 2; d++) {
    for (int ms = 0; ms <= 4000; ms++) {
      const double t = ms / 1000.0;
      int count = d ? legenda_documento_cues(doc, t, 0, v, 3) : legenda_cues(t, 0, v, 3);
      int n = 0;
      if (ms >= 2000 && ms < 4000) assert(n < count && !strcmp(v[n++].texto, "First"));
      if (ms >= 1000 && ms < 3000) assert(n < count && !strcmp(v[n++].texto, "Second"));
      if (ms == 3000) assert(n < count && !strcmp(v[n++].texto, "Blink"));
      assert(count == n);
      if (n > 1) {
        // Capping the output must keep the same first cue as the full lookup.
        LegendaCue one;
        int got = d ? legenda_documento_cues(doc, t, 0, &one, 1) : legenda_cues(t, 0, &one, 1);
        assert(got == 1 && !strcmp(one.texto, v[0].texto));
      }
    }
  }
  legenda_documento_liberar(doc);
  legenda_desligar();
}

static void crowded(void) {
  const char *srt =
    "1\n00:00:05,000 --> 00:00:09,000\nA\n\n"
    "2\n00:00:04,000 --> 00:00:09,000\nB\n\n"
    "3\n00:00:01,000 --> 00:00:09,000\nC\n\n"
    "4\n00:00:02,000 --> 00:00:09,000\nD\n\n"
    "5\n00:00:03,000 --> 00:00:09,000\nE\n\n";
  LegendaDocumentoInfo info = {0};
  LegendaDocumento *doc = legenda_documento_criar(srt, &info);
  assert(doc);
  legenda_definir_corpo(srt);
  for (int d = 0; d < 2; ++d) {
    for (int cap = 0; cap <= 5; ++cap) {
      LegendaCue v[6] = {0};
      int n = d ? legenda_documento_cues(doc, 4.5, 500, v, cap)
                : legenda_cues(4.5, 500, v, cap);
      assert(n == cap && v[cap].texto[0] == 0);
      for (int i = 0; i < n; ++i) assert(v[i].texto[0] == 'A' + i);
    }
  }
  legenda_documento_liberar(doc);
  legenda_desligar();
}

int main(void) {
  crowded();
  cueIndex();
  const char *documents[] = {
    "1\n00:00:01,000 --> 00:00:03,000\nEarly\n\n"
    "2\n00:05:00,000 --> 00:05:02,000\nFive minutes\n\n"
    "3\n00:25:00,000 --> 00:25:02,000\nTwenty five minutes\n\n",
    "WEBVTT\n\n00:00:01.000 --> 00:00:03.000\nEarly\n\n"
    "00:05:00.000 --> 00:05:02.000\nFive minutes\n\n"
    "00:25:00.000 --> 00:25:02.000\nTwenty five minutes\n\n"
  };
  for (unsigned format = 0; format < sizeof documents / sizeof documents[0]; format++) {
    esmaecer_reiniciar();
    esmaecer_escolha(ESM_PADRAO);
    esmaecer_entrada(1000, 0);
    legenda_definir_corpo(documents[format]);
    unsigned generation = legenda_geracao();
    for (unsigned second = 1; second <= 1502; second++) {
      unsigned now = 1000 + second * 1000;
      esmaecer_quadro(now, .1f, 1);
      assert(esmaecer_estagio() == ESM_ACESO && esmaecer_veu() == 0);
      assert(legenda_ligada_em(generation));
      if (second == 2 || second == 301 || second == 1501) {
        const char *expected = second == 2 ? "Early" :
                               second == 301 ? "Five minutes" : "Twenty five minutes";
        char text[768];
        assert(legenda_texto(second, 0, text, sizeof text));
        assert(!strcmp(text, expected));
        printf("%s at %us: '%s'\n", format ? "VTT" : "SRT", second, text);
      }
    }
    char text[768];
    assert(!legenda_texto(1503, 0, text, sizeof text));
    /* Paused playback must still enter OLED protection after its timeout. */
    esmaecer_quadro(1503000 + esmaecer_ms(ESM_PADRAO), .1f, 0);
    assert(esmaecer_estagio() != ESM_ACESO);
    legenda_desligar();
    assert(!legenda_ligada_em(generation));
  }
  puts("PASS: external SRT/VTT and OLED-idle regression guard (not #484 reproduction)");
}
