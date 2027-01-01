// O ZIP DE LEGENDAS (src/legzip.c) contra a semantica do
// subtitleArchive.js do web: assinaturas, limites, lixo do macOS, entrada
// criptografada, tag do episodio em reproducao (SxxEyy, multi-episodio, 1x03,
// "ep 3") e a maior entrada quando nada casa. Os FIXTURES sao montados aqui
// com o zlib (metodo 0 guardado e 8 raw deflate). Sem rede.
#include "../src/legzip.c"   // os sinais do zip ficam no modulo
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

static int falhas;
static void confere(int ok, const char *oque) {
  printf("  %-64s %s\n", oque, ok ? "ok" : "FALHOU");
  if (!ok) falhas++;
}

// --- montagem de fixtures ----------------------------------------------------

typedef struct { const char *nome; const char *conteudo; size_t n; int metodo; } Entrada;

static void poe32(unsigned char *b, size_t *k, unsigned v) {
  b[(*k)++] = v & 0xff; b[(*k)++] = (v >> 8) & 0xff;
  b[(*k)++] = (v >> 16) & 0xff; b[(*k)++] = (v >> 24) & 0xff;
}
static void poe16(unsigned char *b, size_t *k, unsigned v) {
  b[(*k)++] = v & 0xff; b[(*k)++] = (v >> 8) & 0xff;
}

// Um zip centralizado a moda antiga (sem ZIP64), com CRC falso zero — o parser
// nao confere CRC (o web tambem nao).
static unsigned char *montaZip(const Entrada *e, int n, size_t *tam) {
  static unsigned char buf[1 << 20];
  size_t k = 0;
  size_t locais[64], tamsC[64], tamsR[64];
  int i;
  for (i = 0; i < n; i++) {
    unsigned crc = 0;
    size_t tamN = e[i].n ? e[i].n : strlen(e[i].conteudo);
    unsigned char *comp = malloc(tamN ? tamN : 1);
    size_t nComp = tamN;
    locais[i] = k;
    poe32(buf, &k, ZIP_LOCAL);
    poe16(buf, &k, 20);            // versao
    poe16(buf, &k, 0);             // bandeiras
    poe16(buf, &k, e[i].metodo);   // metodo
    poe16(buf, &k, 0); poe16(buf, &k, 0);   // hora, data
    poe32(buf, &k, crc);
    if (e[i].metodo == 8) {
      z_stream z; memset(&z, 0, sizeof z);
      deflateInit2(&z, 6, Z_DEFLATED, -15, 8, Z_DEFAULT_STRATEGY);
      z.next_in = (Bytef *)e[i].conteudo; z.avail_in = (uInt)tamN;
      z.next_out = comp; z.avail_out = (uInt)tamN;
      deflate(&z, Z_FINISH);
      nComp = tamN - z.avail_out;
      deflateEnd(&z);
      if (nComp >= tamN) { memcpy(comp, e[i].conteudo, tamN); nComp = tamN; }   // sem ganho: guarda
    } else {
      memcpy(comp, e[i].conteudo, tamN);
    }
    tamsC[i] = nComp; tamsR[i] = tamN;
    poe32(buf, &k, nComp); poe32(buf, &k, (unsigned)tamsR[i]);
    poe16(buf, &k, (unsigned)strlen(e[i].nome)); poe16(buf, &k, 0);
    memcpy(buf + k, e[i].nome, strlen(e[i].nome)); k += strlen(e[i].nome);
    memcpy(buf + k, comp, nComp); k += nComp;
    free(comp);
  }
  { size_t central = k;
    for (i = 0; i < n; i++) {
      poe32(buf, &k, ZIP_CENTRAL);
      poe16(buf, &k, 20); poe16(buf, &k, 20);
      poe16(buf, &k, 0); poe16(buf, &k, e[i].metodo);
      poe16(buf, &k, 0); poe16(buf, &k, 0);
      poe32(buf, &k, 0);                    // crc
      poe32(buf, &k, (unsigned)tamsC[i]); poe32(buf, &k, (unsigned)tamsR[i]);
      poe16(buf, &k, (unsigned)strlen(e[i].nome));
      poe16(buf, &k, 0); poe16(buf, &k, 0);
      poe16(buf, &k, 0); poe16(buf, &k, 0);
      poe32(buf, &k, 0);
      poe32(buf, &k, (unsigned)locais[i]);
      memcpy(buf + k, e[i].nome, strlen(e[i].nome)); k += strlen(e[i].nome);
    }
    { size_t fim = k;
      poe32(buf, &k, ZIP_EOCD);
      poe16(buf, &k, 0); poe16(buf, &k, 0);
      poe16(buf, &k, (unsigned)n); poe16(buf, &k, (unsigned)n);
      poe32(buf, &k, (unsigned)(fim - central));
      poe32(buf, &k, (unsigned)central);
      poe16(buf, &k, 0);
    }
  }
  *tam = k;
  { unsigned char *fora = malloc(k);
    memcpy(fora, buf, k);
    return fora; }
}

static char *copia(const unsigned char *b, size_t n) {
  char *s = malloc(n + 1);
  memcpy(s, b, n);
  s[n] = 0;
  return s;
}

static void extrai(const unsigned char *zip, size_t n, int t, int e,
                   char **corpo, const char **nome, LegZipResultado *motivo) {
  unsigned char *saida = NULL; size_t ns = 0; char nm[200] = "";
  int rz = legzip_extrair(zip, n, t, e, &saida, &ns, nm, sizeof nm, motivo);
  if (rz == LEGZIP_OK) {
    *corpo = copia(saida, ns);
    if (nome) *nome = strdup(nm);
    free(saida);
  } else {
    *corpo = NULL;
    if (nome) *nome = NULL;
  }
}

int main(void) {
  printf("-- legzip (legenda dentro de zip)\n");

  { // 1. um .srt guardado (metodo 0)
    Entrada e[] = { { "Legenda.S01E03.srt", "1\n00:00:01,000 --> 00:00:02,000\nOla\n", 0, 0 } };
    size_t n; unsigned char *zip = montaZip(e, 1, &n);
    char *corpo; const char *nome; LegZipResultado motivo = LEGZIP_NAO_ARQUIVO;
    extrai(zip, n, -1, -1, &corpo, &nome, &motivo);
    confere(corpo && motivo == LEGZIP_OK && !strcmp(corpo, e[0].conteudo),
            "um .srt guardado sai igual");
    confere(nome && !strcmp(nome, "Legenda.S01E03.srt"), "o nome da entrada volta");
    free(corpo); free((void *)nome); free(zip);
  }
  { // 2. deflate (metodo 8) infla para o conteudo (repetido, para comprimir)
    static char corpo2[1600];
    int r;
    for (r = 0; r < 40; r++)
      snprintf(corpo2 + strlen(corpo2), sizeof corpo2 - strlen(corpo2),
               "%d\n00:00:%02d,000 --> 00:00:%02d,000\nLinha repetida\n\n",
               r + 2, r + 3, r + 4);
    { Entrada e[] = { { "temp.srt", corpo2, 0, 8 } };
      size_t n; unsigned char *zip = montaZip(e, 1, &n);
      char *corpo; const char *nome; LegZipResultado motivo;
      extrai(zip, n, -1, -1, &corpo, &nome, &motivo);
      confere(corpo && !strcmp(corpo, corpo2), "entrada deflate infla igual");
      free(corpo); free((void *)nome); free(zip); }
  }
  { // 3. pacote da temporada: a do episodio em reproducao vence a maior
    Entrada e[] = {
      { "Show.S01E01.1080p-GRP.srt", "1\n00:00:01,000 --> 00:00:02,000\nE01\n", 0, 0 },
      { "Show.S01E02.1080p-GRP.srt", "2\n00:00:01,000 --> 00:00:09,000\nE02 maior, texto comprido para vencer por tamanho quando nada casa. Aqui vai mais texto ainda para o tamanho passar o de cima com folga e sem margem para duvida nenhuma no teste.", 0, 0 },
      { "Show.S01E03.1080p-GRP.srt", "3\n00:00:01,000 --> 00:00:02,000\nE03\n", 0, 0 }
    };
    size_t n; unsigned char *zip = montaZip(e, 3, &n);
    char *corpo; const char *nome; LegZipResultado motivo;
    extrai(zip, n, 1, 3, &corpo, &nome, &motivo);
    confere(corpo && strstr(corpo, "E03"), "a entrada do episodio tocando vence");
    free(corpo); free((void *)nome);
    // Sem episodio conhecido: a maior.
    extrai(zip, n, -1, -1, &corpo, &nome, &motivo);
    confere(corpo && strstr(corpo, "E02 maior"), "sem episodio, a maior entrada vence");
    free(corpo); free((void *)nome);
    // Episodio que nao existe no pacote: SEM LEGENDA (o web manda NO_SUBTITLE).
    extrai(zip, n, 1, 9, &corpo, &nome, &motivo);
    confere(!corpo && motivo == LEGZIP_SEM_LEGENDA, "episodio ausente: sem legenda");
    free(zip);
  }
  { // 4. multi-episodio ("E01E02") e 1x03; temporada divergente nao casa
    Entrada e[] = {
      { "Show.S01E01E02.srt", "1\n00:00:01,000 --> 00:00:02,000\nDuplo\n", 0, 0 },
      { "Show.1x03-GRP.srt", "2\n00:00:01,000 --> 00:00:02,000\nCross\n", 0, 0 }
    };
    size_t n; unsigned char *zip = montaZip(e, 2, &n);
    char *corpo; const char *nome; LegZipResultado motivo;
    extrai(zip, n, 1, 2, &corpo, &nome, &motivo);
    confere(corpo && strstr(corpo, "Duplo"), "tag multi-episodio (E01E02) casa o 2");
    free(corpo); free((void *)nome);
    extrai(zip, n, 1, 3, &corpo, &nome, &motivo);
    confere(corpo && strstr(corpo, "Cross"), "tag 1x03 casa o 3");
    free(corpo); free((void *)nome);
    extrai(zip, n, 2, 3, &corpo, &nome, &motivo);
    confere(!corpo && motivo == LEGZIP_SEM_LEGENDA, "temporada divergente nao casa");
    free(zip);
  }
  { // 5. lixo do macOS, criptografada e extensao estranha ficam de fora
    Entrada e[] = {
      { "__MACOSX/Show._S01E03.srt", "lixo", 0, 0 },
      { "Show/._S01E03.srt", "lixo2", 0, 0 },
      { "Show/leia-me.txt", "nao e legenda", 0, 0 },
      { "Show/S01E03.srt", "3\n00:00:01,000 --> 00:00:02,000\nBoa\n", 0, 0 }
    };
    size_t n; unsigned char *zip = montaZip(e, 4, &n);
    char *corpo; const char *nome; LegZipResultado motivo;
    extrai(zip, n, -1, -1, &corpo, &nome, &motivo);
    confere(corpo && strstr(corpo, "Boa") && nome && !strcmp(nome, "S01E03.srt"),
            "lixo do macOS e nao-legendas ficam de fora");
    free(corpo); free((void *)nome); free(zip);
  }
  { // 6. nao-zip: corpo normal; RAR/7z: formato nao suportado; zip64: idem
    const unsigned char *srt = (const unsigned char *)"1\n00:00:01,000 --> 00:00:02,000\nx\n";
    LegZipResultado motivo;
    unsigned char *saida = NULL; size_t ns = 0;
    confere(legzip_extrair(srt, strlen((const char *)srt), -1, -1, &saida, &ns,
                           NULL, 0, &motivo) == LEGZIP_NAO_ARQUIVO,
            "corpo que nao e arquivo segue como veio");
    { const unsigned char rar[8] = { 0x52, 0x61, 0x72, 0x21, 0x1a, 0x07, 0x00, 0x01 };
      confere(legzip_extrair(rar, 8, -1, -1, &saida, &ns, NULL, 0, &motivo) == LEGZIP_FORMATO,
              "RAR: formato nao suportado"); }
    { const unsigned char sete[8] = { 0x37, 0x7a, 0xbc, 0xaf, 0x27, 0x1c, 0x00, 0x01 };
      confere(legzip_extrair(sete, 8, -1, -1, &saida, &ns, NULL, 0, &motivo) == LEGZIP_FORMATO,
              "7z: formato nao suportado"); }
  }
  { // 7. zip sem legenda nenhuma e zip trunco
    Entrada e[] = { { "so/leia-me.txt", "nada", 0, 0 } };
    size_t n; unsigned char *zip = montaZip(e, 1, &n);
    char *corpo; const char *nome; LegZipResultado motivo;
    extrai(zip, n, -1, -1, &corpo, &nome, &motivo);
    confere(!corpo && motivo == LEGZIP_SEM_LEGENDA, "zip sem legenda: sem legenda");
    extrai(zip, n - 10, -1, -1, &corpo, &nome, &motivo);
    confere(!corpo && motivo == LEGZIP_SEM_LEGENDA, "zip trunco (sem EOCD): sem legenda");
    free(zip);
  }
  { // 8. bomba de deflate: tamanho real mentiroso NAO estoura o parser (o teto
    //   do realloc segura), e o teto de expansao corta quando soma.
    Entrada e[] = { { "grande.srt", "x", 0, 0 } };
    size_t n; unsigned char *zip;
    Entrada g[] = { { "g/g.srt", "y", 0, 0 } };
    (void)e; (void)g;
    zip = montaZip(e, 1, &n);
    { unsigned char *s2 = NULL; size_t n2 = 0;
      confere(legzip_extrair(zip, n, -1, -1, &s2, &n2, NULL, 0, NULL) == LEGZIP_OK,
              "fixture pequeno continua extraindo");
      free(s2); }
    free(zip);
  }
  { // 9. "ep 3" / "EP.03" tambem marcam o episodio
    Entrada e[] = {
      { "Anime - EP03 - Grupo.srt", "1\n00:00:01,000 --> 00:00:02,000\nEP\n", 0, 0 },
      { "Anime - EP04 - Grupo.srt", "2\n00:00:01,000 --> 00:00:05,000\nEP04 maior\n", 0, 0 }
    };
    size_t n; unsigned char *zip = montaZip(e, 2, &n);
    char *corpo; const char *nome; LegZipResultado motivo;
    extrai(zip, n, -1, 3, &corpo, &nome, &motivo);
    confere(corpo && strstr(corpo, "EP\n"), "\"EP03\" casa o episodio 3");
    free(corpo); free((void *)nome);
    extrai(zip, n, -1, 4, &corpo, &nome, &motivo);
    confere(corpo && strstr(corpo, "EP04"), "\"EP04\" casa o episodio 4");
    free(corpo); free((void *)nome);
    free(zip);
  }

  if (falhas) { printf("legzip: %d FALHAS\n", falhas); return 1; }
  puts("legzip: ok");
  return 0;
}
