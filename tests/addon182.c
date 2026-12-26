// Cinemeta: normalizar apenas a autoridade exata e preservar credenciais.
#include "../src/addonurl.h"
#include <stdio.h>
#include <string.h>

static int falhas;

static void eq(const char *o_que, const char *obtido, const char *esperado) {
  if (!strcmp(obtido, esperado)) return;
  printf("FALHOU %s: obtido [%s], esperado [%s]\n", o_que, obtido, esperado);
  falhas++;
}

static void chaveIgual(const char *o_que, const char *a, const char *b) {
  char ca[96], cb[96];
  nv_addon_chave(a, ca, sizeof ca);
  nv_addon_chave(b, cb, sizeof cb);
  if (!strcmp(ca, cb) && ca[0]) return;
  printf("FALHOU %s: chaves divergem para [%s] e [%s]\n", o_que, a, b);
  falhas++;
}

static void chaveDiferente(const char *o_que, const char *a, const char *b) {
  char ca[96], cb[96];
  nv_addon_chave(a, ca, sizeof ca);
  nv_addon_chave(b, cb, sizeof cb);
  if (strcmp(ca, cb)) return;
  printf("FALHOU %s: chaves iguais para [%s] e [%s]\n", o_que, a, b);
  falhas++;
}

int main(void) {
  char u[512], c1[96], c2[96];

  // --- canonicalizacao + Cinemeta -----------------------------------------
  nv_addon_base("https://cinemeta-v3.strem.io/manifest.json", u, sizeof u);
  eq("cinemeta https vira o endereco oficial", u, "https://v3-cinemeta.strem.io");
  nv_addon_base("http://CINEMETA-V3.STREM.IO/addon?x=1", u, sizeof u);
  eq("cinemeta http vira https e fica o sufixo", u,
     "https://v3-cinemeta.strem.io/addon?x=1");
  nv_addon_base("https://v3-cinemeta.strem.io/catalog/top.json", u, sizeof u);
  eq("endereco oficial nao e reescrito", u, "https://v3-cinemeta.strem.io/catalog/top.json");
  nv_addon_base("https://cinemeta-v3.strem.io.other.test/x", u, sizeof u);
  eq("outro host", u, "https://cinemeta-v3.strem.io.other.test/x");
  nv_addon_base("http://cinemeta-v3.strem.io@other.test/x", u, sizeof u);
  eq("usuario nao e host", u, "http://cinemeta-v3.strem.io@other.test/x");
  nv_addon_base("http://cinemeta-v3.strem.io", u, sizeof "http://cinemeta-v3.strem.io");
  eq("sem espaco para https", u, "");
  nv_addon_base("http://cinemeta-v3.strem.io?key=AbC/", u, sizeof u);
  eq("query intacta", u, "https://v3-cinemeta.strem.io?key=AbC/");
  nv_addon_base("stremio://cinemeta-v3.strem.io/Manifest.json", u, sizeof u);
  eq("stremio", u, "https://v3-cinemeta.strem.io");
  chaveDiferente("preserva caixa da configuracao", "https://x.test/a?key=A", "https://x.test/a?key=a");
  chaveIgual("os dois Cinemeta sao o mesmo addon",
             "https://cinemeta-v3.strem.io",
             "https://v3-cinemeta.strem.io");
  chaveIgual("http e https do Cinemeta antigo convergem",
             "http://cinemeta-v3.strem.io/addon",
             "https://v3-cinemeta.strem.io/addon");
  chaveDiferente("hosts diferentes nao colidem",
                 "https://x.test/a", "https://y.test/a");
  chaveDiferente("caminhos diferentes nao colidem",
                 "https://x.test/a", "https://x.test/b");

  // A mesma decisao que jaNaLista/sync.c tomam, nas duas formas da URL.
  nv_addon_chave("https://cinemeta-v3.strem.io/manifest.json", c1, sizeof c1);
  nv_addon_chave("https://v3-cinemeta.strem.io", c2, sizeof c2);
  eq("chave do Cinemeta antigo", c1, c2);

  // --- entrada invalida/vazia ----------------------------------------------
  nv_addon_base(NULL, u, sizeof u);            eq("NULL", u, "");
  nv_addon_base("   ", u, sizeof u);           eq("so espaco", u, "");
  nv_addon_base("", u, sizeof u);              eq("vazia", u, "");
  nv_addon_chave(NULL, u, sizeof u);           eq("chave NULL", u, "");
  nv_addon_chave("", u, sizeof u);             eq("chave vazia", u, "");
  // canonicalizeUrl nao exige esquema: "notaurl" canonicaliza para "notaurl".
  // O que nao pode e virar outra URL por corte; aqui ela fica inteira e curta.
  nv_addon_base("notaurl", u, sizeof u);
  eq("sem esquema fica como esta", u, "notaurl");

  // Pedido continua antes da query, agora sobre a base Cinemeta normalizada.
  nv_addon_url(u, sizeof u, "https://v3-cinemeta.strem.io?tok=1", "/catalog/movie/top.json");
  eq("pedido com query", u, "https://v3-cinemeta.strem.io/catalog/movie/top.json?tok=1");

  printf(falhas ? "addon182: FALHOU (%d)\n" : "addon182: ok\n", falhas);
  return falhas ? 1 : 0;
}
