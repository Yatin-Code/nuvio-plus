// Colecoes da conta no shape do web -> ColFolder, e a chave de fileira por id.
#include "../src/colecoes.h"
#include "nvtmp.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
const char *addons_base_por_id(const char *id) { return id && !strcmp(id, "org.x") ? "https://resolvido" : ""; }
// Persistencia dos nomes locais no teste: um arquivo por perfil, em memoria.
// O nome real e colecoes-nomes-p<N>.txt; o perfil sai do proprio nome para o
// teste provar o isolamento sem tocar em disco.
static int perfilTeste = 1;
#ifdef NV_TPK_NUVIO_HOME
static int falharGravacaoLocal;
#endif
static char *nomesGravados[3];
static char *formasGravadas[3], *locaisGravados[3];
static int perfilDoArquivo(const char *nome) {
  int p = 0;
  if (nome && sscanf(strstr(nome, "-p") ? strstr(nome, "-p") : "", "-p%d", &p) == 1 &&
      p >= 1 && p <= 2) return p;
  return 0;
}
// Cada arquivo do store tem a sua tela por perfil, como no disco real:
// nomes, formas e escrita local nao se atropelam (o slot unico antigo
// guardava so o ultimo gravado e escondia esse desenho).
static int tipoDoArquivo(const char *nome) {
  if (!nome) return -1;
  if (strstr(nome, "colecoes-formas-")) return 1;
  if (strstr(nome, "colecoes-local-")) return 2;
  if (strstr(nome, "colecoes-nomes-")) return 0;
  return -1;
}
char *dados_ler(const char *nome) {
  int p = perfilDoArquivo(nome), t = tipoDoArquivo(nome);
  char *slot = NULL;
  if (!p || t < 0) return NULL;
  slot = t == 0 ? nomesGravados[p] : t == 1 ? formasGravadas[p] : locaisGravados[p];
  return slot ? strdup(slot) : NULL;
}
int dados_gravar(const char *nome, const char *conteudo) {
  int p = perfilDoArquivo(nome), t = tipoDoArquivo(nome);
  char *novo;
  if (!p || t < 0) return 0;
#ifdef NV_TPK_NUVIO_HOME
  if (t == 2 && falharGravacaoLocal) return 0;
#endif
  novo = strdup(conteudo ? conteudo : "");
  if (!novo) return 0;
  if (t == 0) { free(nomesGravados[p]); nomesGravados[p] = novo; }
  else if (t == 1) { free(formasGravadas[p]); formasGravadas[p] = novo; }
  else { free(locaisGravados[p]); locaisGravados[p] = novo; }
  return 1;
}
int salvos_perfil_atual(void) { return perfilTeste; }
static const ColFolder *acharCol(const char *gid, const char *fid) {
  int i;
  for (i = 0; i < col_n(); i++) {
    const ColFolder *f = col_folder(i);
    if (f && !strcmp(f->groupId, gid) && !strcmp(f->id, fid)) return f;
  }
  return NULL;
}
int main(void) {
  const char *web =
    "[{\"collections_json\":{\"collections\":[{\"id\":\"c1\",\"title\":\"Streaming\",\"backdropImageUrl\":\"https://img/bg.jpg\","
    "\"folders\":[{\"id\":\"f1\",\"title\":\"Netflix\",\"coverImageUrl\":\"https://img/nf.jpg\",\"titleLogoUrl\":\"https://img/nf.png\",\"hideTitle\":true,"
    "\"sources\":[{\"provider\":\"addon\",\"addonId\":\"x\",\"addonBaseUrl\":\"https://addon/abc/manifest.json\",\"type\":\"movie\",\"catalogId\":\"nf_movies\",\"title\":\"Movies\",\"genre\":\"None\"},"
    "{\"provider\":\"tmdb\",\"tmdbSourceType\":\"DISCOVER\"},"
    "{\"addonBaseUrl\":\"https://addon/abc\",\"type\":\"series\",\"catalogId\":\"nf_series\",\"catalogName\":\"Series\"}]},"
    "{\"id\":\"f2\",\"title\":\"Vazia\",\"sources\":[]}]}]}}]";
  assert(col_definir_json(web) == 1);
  const ColFolder *f = col_folder(0);
  assert(f && !strcmp(f->group, "Streaming") && !strcmp(f->groupId, "c1") && !strcmp(f->id, "f1"));
  assert(!strcmp(f->cover, "https://img/nf.jpg") && f->hideTitle == 1);
  // BANNER na ordem do web: heroBackdropUrl > coverImageUrl > backdropImageUrl
  // da colecao. A pasta nao trouxe heroBackdropUrl, entao o hero fica vazio e o
  // backdrop da colecao e so o ultimo recurso.
  assert(!f->hero[0] && !strcmp(f->groupBackdrop, "https://img/bg.jpg"));
  assert(!strcmp(col_banner(f), "https://img/nf.jpg") && !strcmp(col_capa(f), "https://img/nf.jpg"));
  assert(f->nSources == 3);
  assert(!strcmp(f->sources[0].base, "https://addon/abc") && !strcmp(f->sources[0].catId, "nf_movies") && !f->sources[0].genre[0]);
  // A fonte tmdb ENTRA (issue #44): antes ela era descartada e uma pasta so
  // de fontes tmdb/trakt sumia inteira — a colecao "instalada no site" que
  // nunca aparecia na TV.
  assert(!strcmp(f->sources[1].prov, "tmdb") && !strcmp(f->sources[1].tmdbTipo, "DISCOVER"));
  assert(!strcmp(f->sources[2].title, "Series") && !strcmp(f->sources[2].type, "series"));
  // Cadeia de arte da pasta, na ordem do web, ate o ultimo campo.
  const char *arte = "{\"collections\":[{\"id\":\"cc\",\"title\":\"C\",\"backdropImageUrl\":\"https://img/grupo.jpg\",\"folders\":["
    "{\"id\":\"a\",\"title\":\"So grupo\",\"sources\":[{\"addonId\":\"a\",\"type\":\"movie\",\"catalogId\":\"k\"}]},"
    "{\"id\":\"b\",\"title\":\"Com hero\",\"heroBackdropUrl\":\"https://img/h.jpg\",\"coverImageUrl\":\"https://img/c.jpg\","
      "\"sources\":[{\"addonId\":\"a\",\"type\":\"movie\",\"catalogId\":\"k\"}]},"
    "{\"id\":\"n\",\"title\":\"So hero\",\"heroBackdropUrl\":\"https://img/hero.jpg\","
      "\"sources\":[{\"addonId\":\"a\",\"type\":\"movie\",\"catalogId\":\"k\"}]}]},"
    "{\"id\":\"cd\",\"title\":\"D\",\"folders\":[{\"id\":\"z\",\"title\":\"Zero\","
      "\"sources\":[{\"addonId\":\"a\",\"type\":\"movie\",\"catalogId\":\"k\"}]}]}]}";
  assert(col_definir_json(arte) == 4);
  assert(!strcmp(col_capa(col_folder(0)), "https://img/grupo.jpg") && !strcmp(col_banner(col_folder(0)), "https://img/grupo.jpg"));
  assert(!strcmp(col_banner(col_folder(1)), "https://img/h.jpg") && !strcmp(col_capa(col_folder(1)), "https://img/c.jpg"));
  assert(!col_banner(col_folder(3))[0] && !col_capa(col_folder(3))[0]);   // sem campo nenhum: nada inventado
  puts("ok  banner: heroBackdropUrl > coverImageUrl > backdropImageUrl da colecao; capa: cover > backdrop; vazio fica vazio");
#ifdef NV_TPK_NUVIO_HOME
  {
    unsigned rev = col_revisao();
    int glow, view, showAll;
    char backdrop[512];
    assert(col_local_disp_definir("cc", "https://img/local.jpg", 0, 2, 0));
    assert(col_revisao() != rev);
    assert(!strcmp(col_banner(col_folder(0)), "https://img/local.jpg"));
    assert(!strcmp(col_capa(col_folder(0)), "https://img/local.jpg"));
    assert(!strcmp(col_folder(0)->groupBackdrop, "https://img/grupo.jpg"));
    assert(!strcmp(col_banner(col_folder(1)), "https://img/h.jpg") && !strcmp(col_capa(col_folder(1)), "https://img/c.jpg"));
    assert(!strcmp(col_banner(col_folder(2)), "https://img/hero.jpg") && !strcmp(col_capa(col_folder(2)), "https://img/local.jpg"));
    assert(!col_banner(col_folder(3))[0] && !col_capa(col_folder(3))[0]);
    falharGravacaoLocal = 1;
    rev = col_revisao();
    assert(!col_local_disp_definir("cc", "https://img/falhou.jpg", 1, 0, 1));
    assert(!col_local_disp_definir("cd", "https://img/falhou.jpg", 1, 0, 1));
    assert(!col_local_disp("cd", NULL, 0, NULL, NULL, NULL));
    assert(col_revisao() == rev && !strcmp(col_banner(col_folder(0)), "https://img/local.jpg"));
    falharGravacaoLocal = 0;
    assert(col_local_disp("cc", backdrop, sizeof backdrop, &glow, &view, &showAll));
    assert(!strcmp(backdrop, "https://img/local.jpg") && !glow && view == 2 && !showAll);
    assert(col_definir_json(arte) == 4 && col_revisao() == rev);
    assert(!strcmp(col_banner(col_folder(0)), "https://img/local.jpg"));
    assert(col_local_disp_definir("cc", "", 0, 2, 0));
    assert(!col_banner(col_folder(0))[0] && !col_capa(col_folder(0))[0]);
    assert(!strcmp(col_banner(col_folder(1)), "https://img/h.jpg") && !strcmp(col_capa(col_folder(1)), "https://img/c.jpg"));
    perfilTeste = 2;
    col_esquecer_perfil();
    assert(col_definir_json(arte) == 4);
    assert(!strcmp(col_banner(col_folder(0)), "https://img/grupo.jpg"));
    perfilTeste = 1;
    col_esquecer_perfil();
    assert(col_definir_json(arte) == 4);
    assert(!col_banner(col_folder(0))[0] && !col_capa(col_folder(2))[0]);
    assert(col_local_disp("cc", backdrop, sizeof backdrop, &glow, &view, &showAll));
    assert(!backdrop[0] && !glow && view == 2 && !showAll);
    puts("ok  backdrop local: fallback, precedencia da pasta, escrita falha, sync, perfil e remocao explicita");
  }
#else
  {
    char backdrop[512];
    int glow, view, showAll;
    assert(col_local_disp_definir("cc", "https://img/local.jpg", 0, 2, 0));
    assert(!strcmp(col_banner(col_folder(0)), "https://img/grupo.jpg"));
    assert(!strcmp(col_capa(col_folder(2)), "https://img/grupo.jpg"));
    col_esquecer_perfil();
    assert(col_definir_json(arte) == 4);
    assert(col_local_disp("cc", backdrop, sizeof backdrop, &glow, &view, &showAll));
    assert(!strcmp(backdrop, "https://img/local.jpg") && !glow && view == 2 && !showAll);
    assert(!strcmp(col_banner(col_folder(0)), "https://img/grupo.jpg"));
    assert(col_local_disp_definir("cc", "", 0, 2, 0));
    assert(!strcmp(col_banner(col_folder(0)), "https://img/grupo.jpg"));
    puts("ok  backdrop legado: a arte da conta continua com ou sem uma preferencia local gravada");
  }
#endif
  assert(col_definir_json(web) == 1);
  puts("ok  shape do web: linha da RPC, manifest.json cortado, fonte tmdb entra, genre None vazio");

  char chave[192];
  col_chave_grupo("Streaming", chave, sizeof chave); assert(!strcmp(chave, "collection_c1"));
  col_chave_grupo("Outro", chave, sizeof chave);     assert(!strcmp(chave, "collection_Outro"));
  puts("ok  chave por id da colecao, nome quando nao ha id");

  // Fonte trakt do editor do site: lista publica por id, com ordenacao.
  assert(col_definir_json("{\"collections\":[{\"id\":\"ct\",\"title\":\"T\",\"folders\":[{\"id\":\"g\",\"title\":\"G\",\"sources\":["
    "{\"provider\":\"trakt\",\"traktListId\":1234,\"mediaType\":\"MOVIE\",\"sortBy\":\"rank\",\"sortHow\":\"asc\",\"title\":\"Top filmes\"},"
    "{\"provider\":\"tmdb\",\"tmdbSourceType\":\"PERSON\",\"tmdbId\":6384,\"mediaType\":\"MOVIE\",\"filters\":{\"withGenres\":\"28\"}},"
    "{\"provider\":\"desconhecido\",\"catalogId\":\"x\"}]}]}]}") == 1);
  f = col_folder(0);
  assert(f->nSources == 2);   // provedor desconhecido continua fora
  assert(!strcmp(f->sources[0].prov, "trakt") && f->sources[0].traktLista == 1234
         && !strcmp(f->sources[0].ordenar, "rank") && !strcmp(f->sources[0].ordem, "asc"));
  assert(!strcmp(f->sources[1].prov, "tmdb") && !strcmp(f->sources[1].tmdbTipo, "PERSON")
         && f->sources[1].tmdbId == 6384 && strstr(f->sources[1].filtros, "withGenres"));
  puts("ok  fontes trakt e tmdb entram com id, ordenacao e filtros");

  // string escapada, como parseRemoteCollectionsPayload aceita
  const char *esc = "{\"collections_json\":\"{\\\"collections\\\":[{\\\"id\\\":\\\"c9\\\",\\\"title\\\":\\\"T\\\",\\\"folders\\\":[{\\\"id\\\":\\\"g\\\",\\\"title\\\":\\\"G\\\",\\\"sources\\\":[{\\\"addonBaseUrl\\\":\\\"https://a\\\",\\\"type\\\":\\\"movie\\\",\\\"catalogId\\\":\\\"k\\\"}]}]}]}\"}";
  assert(col_definir_json(esc) == 1 && !strcmp(col_folder(0)->groupId, "c9"));
  puts("ok  collections_json como string escapada");

  // Only an explicit complete empty snapshot deletes old account collections.
  unsigned rev = col_revisao();
  const char *invalidas[] = {
    "{\"collections\":[] garbage}",
    "{\"collections\":[],\"broken\":}",
    "{\"collections\":[],\"broken\":[}",
    "{\"collections\":[],}",
    "{\"collections\":[],\"broken\":01}",
    "{\"collections\":[],\"broken\":1e+}",
    "{\"collections\":[],\"broken\":\"\\q\"}",
    "{\"collections\":[],\"broken\":\"\\u123\"}",
    "{\"collections\":[],\"broken\":truex}",
    "{\"collections_json\":\"{\\\"collections\\\":[],\\\"broken\\\":}\"}",
    "{\"collections_json\":\"{\\\"collections\\\":[]}\\u0000garbage\"}",
    "{\"collections_json\":\"{\\\"collections\\\":[],\\\"x\\\":\\\"\\n\\\"}\"}",
    "{\"collections_json\":\"{\\\"collections\\\":[],\\\"x\\\":\\\"\\u000A\\\"}\"}",
    "{\"collections_json\":\"{\\\"collections\\\":[],\\\"x\\\":\\\"\\u000D\\\"}\"}",
    "{\"collections_json\":\"{\\\"collections\\\":[],\\\"x\\\":\\\"\\u0009\\\"}\"}",
    "{\"collections_json\":\"{\\\"collections\\\":[],\\\"x\\\":\\\"\\u0001\\\"}\"}",
    "{\"collections_json\":\"{\\\"collections\\\":[],\\\"x\\\":\\\"\\uD83D\\uDE\"}"
  };
  for (size_t i = 0; i < sizeof invalidas / sizeof invalidas[0]; i++) {
    assert(!col_resposta_valida(invalidas[i]));
    assert(col_definir_json(invalidas[i]) == 0 && col_n() == 1 && col_revisao() == rev);
  }
  assert(col_resposta_valida(" \n{\"collections\":[],\"other\":[-1.25e+3,true,false,null,\"\\u00e1\\n\",{}]}\t"));
  assert(col_resposta_valida("{\"collections_json\":\"\\n{\\\"collections\\\":[],\\\"x\\\":\\\"\\u00e1\\uD83D\\uDE00\\\"}\\t\"}"));
  assert(col_resposta_valida("{\"collections_json\":\"\\u000A\\u000D{\\\"collections\\\":[]}\\u0009\"}"));
  puts("ok  malformed envelope and encoded snapshot retain last-good collections; complete JSON values accepted");
  assert(col_definir_json("[]") == 0 && col_n() == 1 && col_revisao() == rev);
  assert(col_definir_json("{\"collections_json\":null}") == 0 && col_n() == 1);
  assert(col_definir_json("{\"collections\":[{\"id\":\"cut\"") == 0 && col_n() == 1);
  assert(col_definir_json("{\"collections\":[]}") == 0 && col_n() == 0 && col_revisao() != rev);
  rev = col_revisao();
  assert(col_definir_json("{\"collections\":[]}") == 0 && col_revisao() == rev);
  puts("ok  explicit empty clears; missing/null/truncated retain; unchanged revision is stable");
  // fonte so com addonId (como a conta manda): entra, e a base resolve no acesso
  assert(col_definir_json("{\"collections\":[{\"id\":\"c\",\"title\":\"T\",\"folders\":[{\"id\":\"g\",\"title\":\"G\",\"sources\":[{\"provider\":\"addon\",\"addonId\":\"org.x\",\"type\":\"movie\",\"catalogId\":\"k\"}]}]}]}") == 1);
  assert(!strcmp(col_folder(0)->sources[0].base, "https://resolvido"));
  puts("ok  addonId sem URL resolve pela sonda");
  // a RPC real: collections_json e o array direto
  assert(col_definir_json("[{\"profile_id\":1,\"collections_json\":[{\"id\":\"r\",\"title\":\"R\",\"folders\":[{\"id\":\"g\",\"title\":\"G\",\"sources\":[{\"addonId\":\"a\",\"type\":\"movie\",\"catalogId\":\"k\"}]}]}],\"updated_at\":\"x\"}]") == 1);
  assert(!strcmp(col_folder(0)->groupId, "r"));
  puts("ok  linha da RPC com o array direto");
  // GIF DE FOCO (#29). O pacote nao guarda URL nenhuma — ele converte o GIF em
  // 001.jpg..090.jpg na importacao —, entao a URL so chega por aqui. Sem esta
  // leitura as colecoes da conta nunca animam, que e o issue inteiro.
  assert(col_definir_json("{\"collections\":[{\"id\":\"c\",\"title\":\"T\",\"folders\":["
    "{\"id\":\"g1\",\"title\":\"Com GIF\",\"focusGifUrl\":\"https://cdn/a.gif\","
      "\"sources\":[{\"addonId\":\"a\",\"type\":\"movie\",\"catalogId\":\"k\"}]},"
    "{\"id\":\"g2\",\"title\":\"Sem campo\","
      "\"sources\":[{\"addonId\":\"a\",\"type\":\"movie\",\"catalogId\":\"k\"}]},"
    "{\"id\":\"g3\",\"title\":\"Desligado\",\"focusGifUrl\":\"https://cdn/c.gif\",\"focusGifEnabled\":false,"
      "\"sources\":[{\"addonId\":\"a\",\"type\":\"movie\",\"catalogId\":\"k\"}]}]}]}") == 3);
  assert(!strcmp(col_folder(0)->focusGif, "https://cdn/a.gif"));
  assert(!col_folder(1)->focusGif[0]);   // campo ausente e o caso comum
  assert(!col_folder(2)->focusGif[0]);   // focusGifEnabled:false desliga
  puts("ok  focusGifUrl entra, campo ausente fica vazio, focusGifEnabled:false desliga");
  // pacote + conta com o mesmo id: fica a arte local, grupo/titulo da conta
  { char dir[NVT_MAX]; nvt_set(dir, sizeof dir, "/nuvio-col-XXXXXX"); char caminho[300]; FILE *f;
    assert(mkdtemp(dir));
    snprintf(caminho, sizeof caminho, "%s/collections.json", dir); f = fopen(caminho, "w");
    fputs("{\"groups\":[{\"id\":\"c1\",\"title\":\"Streaming\",\"viewMode\":\" follow_layout \",\"folders\":[{\"id\":\"f1\",\"title\":\"Netflix\",\"cover\":\"collections/f1/cover.jpg\",\"hero\":\"collections/f1/hero.jpg\",\"frames\":12,\"sources\":[{\"title\":\"Movies\",\"base\":\"https://addon/abc\",\"type\":\"movie\",\"catId\":\"nf_movies\"}]}]}]}", f); fclose(f);
    assert(col_carregar(dir) == 1 && col_folder(0)->local && col_folder(0)->frames == 12);
    assert(col_folder(0)->viewMode == COL_VIEW_FOLLOW_LAYOUT);
    assert(col_definir_json("{\"collections\":[{\"id\":\"c1\",\"title\":\"Streaming Renomeado\",\"folders\":[{\"id\":\"f1\",\"title\":\"Netflix\",\"coverImageUrl\":\"https://cdn/nf.webp\",\"sources\":[{\"addonId\":\"x\",\"type\":\"movie\",\"catalogId\":\"nf_movies\"}]}]},{\"id\":\"c2\",\"title\":\"Nova\",\"viewMode\":\"unrecognized\",\"folders\":[{\"id\":\"f9\",\"title\":\"Nova pasta\",\"coverImageUrl\":\"https://cdn/n.webp\",\"sources\":[{\"addonId\":\"x\",\"type\":\"movie\",\"catalogId\":\"k\"}]}]}]}") == 2);
    assert(col_folder(0)->viewMode == COL_VIEW_TABBED_GRID && col_folder(1)->viewMode == COL_VIEW_TABBED_GRID);
    assert(strstr(col_folder(0)->hero, "/collections/f1/hero.jpg") && col_folder(0)->frames == 12 && col_folder(0)->local);
    assert(!strcmp(col_folder(0)->group, "Streaming Renomeado") &&
           !strcmp(col_folder(0)->sources[0].addonId, "x") && !col_folder(0)->sources[0].base[0]);
    assert(!strcmp(col_folder(1)->cover, "https://cdn/n.webp") && !col_folder(1)->local);
    puts("ok  pasta do pacote guarda arte e quadros; a conta da grupo, titulo e pastas novas"); }
  // "ARTE DAS PASTAS DA CONTA": desligado e o pacote (acima); ligado, capa,
  // fundo e logo da conta vencem campo a campo, e desligar de novo devolve a
  // arte curada na hora (o casamento e refeito com a ultima resposta).
  { char dir[NVT_MAX]; nvt_set(dir, sizeof dir, "/nuvio-colarte-XXXXXX"); char caminho[300]; FILE *f;
    const char *conta =
      "{\"collections\":[{\"id\":\"c1\",\"title\":\"S\",\"backdropImageUrl\":\"https://cdn/grupo.jpg\",\"folders\":["
      "{\"id\":\"f1\",\"title\":\"Netflix\",\"coverImageUrl\":\"https://cdn/nf.webp\","
        "\"heroBackdropUrl\":\"https://cdn/nf-hero.jpg\",\"titleLogoUrl\":\"https://cdn/nf-logo.png\","
        "\"focusGifUrl\":\"https://cdn/nf.gif\","
        "\"sources\":[{\"addonId\":\"x\",\"type\":\"movie\",\"catalogId\":\"k\"}]},"
      "{\"id\":\"f2\",\"title\":\"Prime\",\"titleLogoUrl\":\"https://cdn/pv-logo.png\","
        "\"sources\":[{\"addonId\":\"x\",\"type\":\"movie\",\"catalogId\":\"k\"}]},"
      "{\"id\":\"f3\",\"title\":\"Sem arte\","
        "\"sources\":[{\"addonId\":\"x\",\"type\":\"movie\",\"catalogId\":\"k\"}]}]}]}";
    assert(mkdtemp(dir));
    snprintf(caminho, sizeof caminho, "%s/collections.json", dir); f = fopen(caminho, "w");
    fputs("{\"groups\":[{\"id\":\"c1\",\"title\":\"S\",\"folders\":["
          "{\"id\":\"f1\",\"title\":\"Netflix\",\"cover\":\"c/f1.jpg\",\"hero\":\"c/f1h.jpg\",\"logo\":\"c/f1l.png\",\"frames\":12,"
            "\"sources\":[{\"title\":\"M\",\"base\":\"https://a\",\"type\":\"movie\",\"catId\":\"k\"}]},"
          "{\"id\":\"f2\",\"title\":\"Prime\",\"cover\":\"c/f2.jpg\",\"hero\":\"c/f2h.jpg\",\"logo\":\"c/f2l.png\","
            "\"sources\":[{\"title\":\"M\",\"base\":\"https://a\",\"type\":\"movie\",\"catId\":\"k\"}]},"
          "{\"id\":\"f3\",\"title\":\"Sem arte\","
            "\"sources\":[{\"title\":\"M\",\"base\":\"https://a\",\"type\":\"movie\",\"catId\":\"k\"}]}]}]}", f);
    fclose(f);
    col_arte_conta(0);
    assert(col_carregar(dir) == 3);
    assert(col_definir_json(conta) == 3);
    assert(strstr(col_folder(0)->cover, "c/f1.jpg") && col_folder(0)->frames == 12);
    assert(strstr(col_folder(1)->logo, "c/f2l.png"));
    assert(col_folder(2)->local);
#ifdef NV_TPK_NUVIO_HOME
    assert(!strcmp(col_banner(col_folder(2)), "https://cdn/grupo.jpg") &&
           !strcmp(col_capa(col_folder(2)), "https://cdn/grupo.jpg"));
#else
    assert(!col_banner(col_folder(2))[0] && !col_capa(col_folder(2))[0]);
#endif
    col_arte_conta(1);   // refaz na hora, sem nova resposta da conta
    assert(col_n() == 3 && col_folder(0)->local && col_folder(1)->local);
    assert(!strcmp(col_folder(0)->cover, "https://cdn/nf.webp") && col_folder(0)->frames == 0 &&
           !strcmp(col_folder(0)->focusGif, "https://cdn/nf.gif"));
    assert(!strcmp(col_folder(0)->hero, "https://cdn/nf-hero.jpg") && !col_folder(0)->editorial);
    assert(!strcmp(col_folder(0)->logo, "https://cdn/nf-logo.png"));
    // So o logo na conta: capa e fundo continuam os do pacote.
    assert(strstr(col_folder(1)->cover, "c/f2.jpg") && strstr(col_folder(1)->hero, "c/f2h.jpg") &&
           !strcmp(col_folder(1)->logo, "https://cdn/pv-logo.png"));
    assert(col_definir_json(conta) == 3);   // ciclo de sync com o ajuste ligado: estavel
    assert(!strcmp(col_folder(0)->cover, "https://cdn/nf.webp"));
    col_arte_conta(0);   // desligar devolve a arte curada
    assert(strstr(col_folder(0)->cover, "c/f1.jpg") && col_folder(0)->frames == 12 &&
           strstr(col_folder(0)->hero, "c/f1h.jpg") && strstr(col_folder(1)->logo, "c/f2l.png"));
    remove(caminho); rmdir(dir);
    puts("ok  arte das pastas da conta: desligado o pacote, ligado a conta campo a campo, volta na hora"); }
  // O GIF DA CONTA CONTRA A ARTE DO PACOTE. A regra e "a versao local fica
  // inteira", e o GIF nao a contradiz: o pacote nao TEM focusGif para perder.
  //   frames > 0  — ja anima pela sequencia curada; a URL da conta e ignorada.
  //   frames == 0 — nao ha animacao nenhuma; a URL entra, senao a pasta ficaria
  //                 parada tendo GIF disponivel.
  { char dir[NVT_MAX]; nvt_set(dir, sizeof dir, "/nuvio-colgif-XXXXXX"); char caminho[300]; FILE *f;
    const char *conta =
      "{\"collections\":[{\"id\":\"c1\",\"title\":\"G\",\"folders\":["
      "{\"id\":\"comq\",\"title\":\"Com quadros\",\"focusGifUrl\":\"https://cdn/q.gif\","
        "\"sources\":[{\"addonId\":\"a\",\"type\":\"movie\",\"catalogId\":\"k\"}]},"
      "{\"id\":\"semq\",\"title\":\"Sem quadros\",\"focusGifUrl\":\"https://cdn/s.gif\","
        "\"sources\":[{\"addonId\":\"a\",\"type\":\"movie\",\"catalogId\":\"k\"}]}]}]}";
    assert(mkdtemp(dir));
    snprintf(caminho, sizeof caminho, "%s/collections.json", dir); f = fopen(caminho, "w");
    fputs("{\"groups\":[{\"id\":\"c1\",\"title\":\"G\",\"folders\":["
          "{\"id\":\"comq\",\"title\":\"Com quadros\",\"frames\":12,"
            "\"sources\":[{\"title\":\"M\",\"base\":\"https://a\",\"type\":\"movie\",\"catId\":\"k\"}]},"
          "{\"id\":\"semq\",\"title\":\"Sem quadros\",\"frames\":0,"
            "\"sources\":[{\"title\":\"M\",\"base\":\"https://a\",\"type\":\"movie\",\"catId\":\"k\"}]}]}]}", f);
    fclose(f);
    assert(col_carregar(dir) == 2);
    assert(!col_folder(0)->focusGif[0] && !col_folder(1)->focusGif[0]);
    assert(col_definir_json(conta) == 2);
    assert(col_folder(0)->frames == 12 && !col_folder(0)->focusGif[0]);
    assert(col_folder(1)->frames == 0 && !strcmp(col_folder(1)->focusGif, "https://cdn/s.gif"));
    assert(col_folder(0)->local && col_folder(1)->local);
    remove(caminho); rmdir(dir);
    puts("ok  o GIF da conta so entra na pasta local que nao tem sequencia de quadros"); }
  // OS QUATRO NIVEIS DE col_diagnostico. O que este teste guarda nao e a
  // funcao e sim a CAPACIDADE DE SEPARAR causas: os quatro casos abaixo
  // produzem hoje o mesmo sintoma na tela (fileira solta na home, #18) e o
  // nivel e a unica coisa que diz qual deles aconteceu. Se dois deles voltarem
  // a devolver o mesmo numero, o diagnostico volta a ser inutil e o relator
  // volta a mandar log que nao decide nada.
  { char g[64];
    assert(col_definir_json("{\"collections\":[{\"id\":\"c\",\"title\":\"Streaming\","
           "\"folders\":[{\"id\":\"g\",\"title\":\"G\",\"sources\":["
           "{\"addonBaseUrl\":\"https://x\",\"type\":\"movie\",\"catalogId\":\"top\"}]}]}]}") == 1);
    assert(col_diagnostico("https://outro", "movie", "top", g, sizeof g) == 0);
    assert(col_diagnostico("https://x", "series", "top", g, sizeof g) == 1);
    assert(col_diagnostico("https://x", "movie", "imdbRating", g, sizeof g) == 2);
    assert(col_diagnostico("https://x", "movie", "top", g, sizeof g) == 3);
    // O grupo sai junto: sem ele o nivel 3 diz "casou" e nao diz ONDE, e o
    // nivel 3 e exatamente o caso em que a pessoa precisa ir desocultar algo.
    assert(!strcmp(g, "Streaming"));
    // Base vazia nao casa com nada. Sem esta guarda uma fileira sem base
    // casaria com toda fonte ainda nao resolvida — o falso positivo que
    // col_por_catalogo ja evita, repetido aqui porque sao duas varreduras.
    assert(col_diagnostico("", "movie", "top", g, sizeof g) == 0);
    puts("ok  col_diagnostico separa os quatro motivos de nao engolir"); }

  // FORMA DA PASTA (tileShape do web): POSTER, LANDSCAPE/WIDE, e o resto —
  // inclusive ausente — quadrado. A fileira usa a da maioria.
  { const char *f = "\"sources\":[{\"addonBaseUrl\":\"https://a/x\",\"type\":\"movie\",\"catalogId\":\"k\"}]";
    char js[2000];
    snprintf(js, sizeof js,
      "{\"collections\":[{\"id\":\"cf\",\"title\":\"Formas\",\"folders\":["
      "{\"id\":\"p\",\"title\":\"P\",\"tileShape\":\"POSTER\",%s},"
      "{\"id\":\"w\",\"title\":\"W\",\"tileShape\":\"wide\",%s},"
      "{\"id\":\"l\",\"title\":\"L\",\"posterShape\":\"LANDSCAPE\",%s},"
      "{\"id\":\"s\",\"title\":\"S\",%s}]}]}", f, f, f, f);
    assert(col_definir_json(js) == 4);
    assert(col_folder(0)->forma == COL_FORMA_POSTER);
    assert(col_folder(1)->forma == COL_FORMA_PAISAGEM);
    assert(col_folder(2)->forma == COL_FORMA_PAISAGEM);
    assert(col_folder(3)->forma == COL_FORMA_QUADRADO);
    assert(col_grupo_forma("Formas") == COL_FORMA_PAISAGEM);
    assert(col_grupo_forma("nao existe") == COL_FORMA_PAISAGEM);
    assert(col_forma_texto("square") == COL_FORMA_QUADRADO);
    puts("ok  tileShape da pasta vira a forma do cartao, na regra do web"); }
  // Empty account snapshots remove package rows too. A later nonempty profile
  // snapshot can still recover the curated artwork without reviving old rows.
  { char dir[NVT_MAX], arq[700]; nvt_set(dir, sizeof dir, "/nuvio-col-perfil-XXXXXX");
    FILE *f;
    int i, achou = 0;
    assert(mkdtemp(dir));
    snprintf(arq, sizeof arq, "%s/collections.json", dir);
    f = fopen(arq, "w"); assert(f);
    fputs("{\"groups\":[{\"title\":\"G\",\"id\":\"g1\",\"folders\":[{\"id\":\"f1\",\"title\":\"Netflix\","
          "\"cover\":\"c.jpg\",\"sources\":[{\"base\":\"https://a\",\"type\":\"movie\",\"catId\":\"m\"}]}]}]}", f);
    fclose(f);
    assert(col_carregar(dir) == 1);
    assert(col_definir_json("[{\"collections_json\":[]}]") == 0 && col_n() == 0);
    col_esquecer_perfil();
    assert(col_n() == 0);
    assert(col_definir_json("[{\"collections_json\":[]}]") == 0 && col_n() == 0);
    assert(col_definir_json("[{\"collections_json\":{\"collections\":[]}}]") == 0 && col_n() == 0);
    assert(col_definir_json(web) == 1);
    for (i = 0; i < col_n(); i++)
      if (!strcmp(col_folder(i)->id, "f1")) {
        achou = 1;
        assert(col_folder(i)->local == 1 && strstr(col_folder(i)->cover, "/c.jpg"));
      }
    assert(achou);
    unlink(arq); rmdir(dir);
    puts("ok  troca de perfil: colecoes do anterior saem, arte do pacote volta"); }

  { ColSource s; char n[128];
    memset(&s, 0, sizeof s);
    snprintf(s.catId, sizeof s.catId, "streaming_netflix_movies");
    snprintf(s.title, sizeof s.title, "streaming_netflix_movies");   // conta sem titulo: colecoes.c copia o catId
    col_nome_fonte(&s, "", n, sizeof n); assert(!n[0]);
    col_nome_fonte(&s, NULL, n, sizeof n); assert(!n[0]);
    col_nome_fonte(&s, "streaming_netflix_movies", n, sizeof n); assert(!n[0]);
    col_nome_fonte(&s, "outro_id_cru", n, sizeof n); assert(!n[0]);
    col_nome_fonte(&s, "Netflix", n, sizeof n); assert(!strcmp(n, "Netflix"));
    snprintf(s.title, sizeof s.title, "Originais");
    col_nome_fonte(&s, "Netflix", n, sizeof n); assert(!strcmp(n, "Originais"));
    snprintf(s.title, sizeof s.title, "mdblist.13914"); snprintf(s.catId, sizeof s.catId, "mdblist.13914");
    col_nome_fonte(&s, "Top 2024", n, sizeof n); assert(!strcmp(n, "Top 2024"));
    puts("ok  nome da aba: titulo da conta, senao manifesto, nunca id cru"); }

  // NOME LOCAL DA COLECAO (checkpoint 25). O store nativo nao escreve na
  // conta; o override e por perfil, aplicado depois de cada montagem, e a Home
  // le o mesmo group. Estes sao os quatro contratos: aplica, sobrevive ao sync,
  // e isolado por perfil, e "Usar o original" devolve o nome da conta.
  { const char *conta =
      "{\"collections\":[{\"id\":\"c1\",\"title\":\"Streaming\",\"viewMode\":\"ROWS\",\"pinToTop\":true,"
      "\"folders\":[{\"id\":\"f1\",\"title\":\"Netflix\",\"tileShape\":\"POSTER\","
      "\"sources\":[{\"addonId\":\"a\",\"type\":\"movie\",\"catalogId\":\"k\",\"futureField\":7}]}]}]}";
    const char *contaRenomeada =
      "{\"collections\":[{\"id\":\"c1\",\"title\":\"Streaming da conta\",\"folders\":["
      "{\"id\":\"f1\",\"title\":\"Netflix\",\"sources\":[{\"addonId\":\"a\",\"type\":\"movie\",\"catalogId\":\"k\"}]}]}]}";
    unsigned rev;
    perfilTeste = 1;
    assert(col_definir_json(conta) == 1);
    assert(col_folder(0)->viewMode == COL_VIEW_ROWS);
    assert(!strcmp(col_folder(0)->group, "Streaming") && !col_nome_tem("c1"));
    rev = col_revisao();
    assert(col_nome_editar("c1", "  Minhas series  "));
    assert(col_revisao() != rev);
    assert(!strcmp(col_folder(0)->group, "Minhas series"));
    assert(col_nome_tem("c1"));
    assert(nomesGravados[1] && strstr(nomesGravados[1], "c1\tMinhas series"));
    // Um titulo vazio nao apaga o que existe; um groupId vazio nao grava nada.
    assert(!col_nome_editar("", "X"));
    assert(!col_nome_editar("c1", "   "));
    assert(!strcmp(col_folder(0)->group, "Minhas series"));
    // Ciclo de sync: a conta manda outro nome, o override deste perfil vence.
    assert(col_definir_json(contaRenomeada) == 1);
    assert(!strcmp(col_folder(0)->group, "Minhas series"));
    // "Usar o original" imediatamente depois do sync usa o nome NOVO da conta,
    // nao o que estava na tela quando o override foi criado.
    rev = col_revisao();
    assert(col_nome_restaurar("c1"));
    assert(col_revisao() != rev);
    assert(!strcmp(col_folder(0)->group, "Streaming da conta") && !col_nome_tem("c1"));
    assert(col_nome_editar("c1", "Minhas series"));
    assert(!strcmp(col_folder(0)->group, "Minhas series"));
    // "Reinicio": solta a memoria e remonta a partir do snapshot + arquivo.
    col_esquecer_perfil();
    assert(col_definir_json(contaRenomeada) == 1);
    assert(!strcmp(col_folder(0)->group, "Minhas series"));
    // Perfil 2 tem o arquivo dele: a colecao volta ao nome da conta.
    perfilTeste = 2;
    col_esquecer_perfil();
    assert(col_definir_json(contaRenomeada) == 1);
    assert(!strcmp(col_folder(0)->group, "Streaming da conta") && !col_nome_tem("c1"));
    // Perfil 1 de novo: o nome local continua la.
    perfilTeste = 1;
    col_esquecer_perfil();
    assert(col_definir_json(contaRenomeada) == 1);
    assert(!strcmp(col_folder(0)->group, "Minhas series"));
    // "Usar o original": devolve o nome da conta e apaga a linha do perfil.
    rev = col_revisao();
    assert(col_nome_restaurar("c1"));
    assert(col_revisao() != rev);
    assert(!strcmp(col_folder(0)->group, "Streaming da conta"));
    assert(!col_nome_tem("c1"));
    assert(!col_nome_restaurar("c1"));
    assert(!nomesGravados[1] || !strstr(nomesGravados[1], "c1\t"));
    puts("ok  nome local: aplica, sobrevive ao sync, isola por perfil, restaura o original"); }

  { // Forma local do bloco (25): override por colecao vence a maioria da conta.
    const char *contaF =
      "{\"collections\":[{\"id\":\"c1\",\"title\":\"Streaming\",\"folders\":["
      "{\"id\":\"f1\",\"title\":\"Netflix\",\"sources\":[{\"addonId\":\"a\",\"type\":\"movie\",\"catalogId\":\"k\"}]}]}]}";
    char chave[192];
    unsigned rev;
    perfilTeste = 1;
    col_esquecer_perfil();
    assert(col_definir_json(contaF) == 1);
    col_chave_pasta(col_folder(0), chave, sizeof chave);
    assert(!col_forma_local_tem("c1") && col_forma_local("c1") == -1);
    assert(col_grupo_forma_chave(chave) == COL_FORMA_QUADRADO);
    rev = col_revisao();
    assert(col_forma_local_definir("c1", COL_FORMA_POSTER));
    assert(col_revisao() != rev);
    assert(col_forma_local_tem("c1") && col_forma_local("c1") == COL_FORMA_POSTER);
    assert(col_grupo_forma_chave(chave) == COL_FORMA_POSTER);
    assert(!col_forma_local_definir("c1", 99));
    perfilTeste = 2;
    col_esquecer_perfil();
    assert(col_definir_json(contaF) == 1);
    assert(col_forma_local("c1") == -1);
    perfilTeste = 1;
    col_esquecer_perfil();
    assert(col_definir_json(contaF) == 1);
    assert(col_forma_local("c1") == COL_FORMA_POSTER);
    assert(col_forma_local_definir("c1", -1));
    assert(col_forma_local("c1") == -1 && col_grupo_forma_chave(chave) == COL_FORMA_QUADRADO);
    puts("ok  forma local: override vence a maioria, isola por perfil, limpa com -1"); }

  // ESCRITA LOCAL (25, resto): cria/renomeia/apaga/restaura colecao, pasta
  // local entra e sai, pasta da conta sai por lapide, reordena dentro do
  // grupo e pin local — tudo reaplicado depois do pull, isolado por perfil.
  { const char *conta2 =
      "{\"collections\":[{\"id\":\"c1\",\"title\":\"Streaming\",\"folders\":["
      "{\"id\":\"f1\",\"title\":\"Netflix\",\"sources\":[{\"addonId\":\"a\",\"type\":\"movie\",\"catalogId\":\"k\"}]},"
      "{\"id\":\"f2\",\"title\":\"Prime\",\"sources\":[{\"addonId\":\"a\",\"type\":\"movie\",\"catalogId\":\"k\"}]}]},"
      "{\"id\":\"c2\",\"title\":\"Cinema\",\"folders\":["
      "{\"id\":\"f3\",\"title\":\"Classicos\",\"sources\":[{\"addonId\":\"a\",\"type\":\"movie\",\"catalogId\":\"k\"}]}]}]}";
    ColSource src; ColFolder t;
    char chave[192]; int idx[8], n;
    perfilTeste = 1;
    col_esquecer_perfil();
    assert(col_definir_json(conta2) == 3);
    // Pin local vale para colecao da conta e e so desta TV/perfil.
    assert(!col_local_pin("c1"));
    assert(col_local_pin_definir("c1", 1) && col_local_pin("c1") == 1);
    assert(!col_local_pin_definir("", 1));
    // Opcoes de exibicao (#25): backdrop/glow/view/showAll por perfil.
    { char bd[512] = ""; int gl = -1, vw = -1, sa = -1;
      assert(!col_local_disp("c1", bd, sizeof bd, &gl, &vw, &sa));
      assert(col_local_disp_definir("c1", "https://img/bd.jpg", 0, 1, 0));
      assert(col_local_disp("c1", bd, sizeof bd, &gl, &vw, &sa) &&
             !strcmp(bd, "https://img/bd.jpg") && gl == 0 && vw == 1 && sa == 0);
      assert(!col_local_disp_definir("", "x", 1, 0, 1)); }
    // Cria a colecao local e acrescenta uma pasta com fonte copiada.
    assert(col_local_criar("minha", "Minha Colecao") && col_local_tem("minha"));
    assert(!col_local_criar("minha", "Outra") && !col_local_criar("", "X") &&
           !col_local_criar("vazia", "  "));
    memset(&src, 0, sizeof src);
    snprintf(src.base, sizeof src.base, "https://addon/loc");
    snprintf(src.type, sizeof src.type, "movie");
    snprintf(src.catId, sizeof src.catId, "loc_k");
    snprintf(src.title, sizeof src.title, "Loc");
    memset(&t, 0, sizeof t);
    snprintf(t.groupId, sizeof t.groupId, "minha");
    snprintf(t.group, sizeof t.group, "Minha Colecao");
    snprintf(t.id, sizeof t.id, "lf1");
    snprintf(t.title, sizeof t.title, "Local F1");
    snprintf(t.cover, sizeof t.cover, "https://img/lf.jpg");
    snprintf(t.coverEmoji, sizeof t.coverEmoji, "\xF0\x9F\x8E\xAC");
    snprintf(t.heroVideo, sizeof t.heroVideo, "https://img/clip.mp4");
    t.focusGifOn = 0;   // desligado de proposito: o reload nao pode virar 1 sozinho
    t.nSources = 1; t.sources = &src;
    assert(col_local_pasta_adicionar(&t));
    assert(acharCol("minha", "lf1") && !strcmp(acharCol("minha", "lf1")->cover, "https://img/lf.jpg") &&
           !strcmp(acharCol("minha", "lf1")->sources[0].base, "https://addon/loc") &&
           !strcmp(acharCol("minha", "lf1")->coverEmoji, "\xF0\x9F\x8E\xAC") &&
           !strcmp(acharCol("minha", "lf1")->heroVideo, "https://img/clip.mp4") &&
           acharCol("minha", "lf1")->focusGifOn == 0);
    assert(!col_local_pasta_adicionar(&t));   // duplicada nao entra duas vezes
    { ColFolder sem = t; snprintf(sem.id, sizeof sem.id, "semfonte"); sem.nSources = 0;
      assert(!col_local_pasta_adicionar(&sem)); }   // sem fonte: regra do snapshot
    // Renomear: a local muda o registro; a da conta cai no nome local.
    assert(col_local_renomear("minha", "Renomeada") &&
           !strcmp(acharCol("minha", "lf1")->group, "Renomeada"));
    assert(col_local_renomear("c1", "Streaming TV") && col_nome_tem("c1") &&
           !strcmp(acharCol("c1", "f1")->group, "Streaming TV"));
    assert(!col_local_renomear("", "X") && !col_local_renomear("c1", "  "));
    assert(col_local_pin_definir("minha", 1) && col_local_pin("minha") == 1);
    // Reordena dentro de c1: f2 sobe uma casa e a ordem fica gravada.
    assert(col_local_mover_pasta("c1", "f2", -1));
    col_chave_pasta(acharCol("c1", "f1"), chave, sizeof chave);
    n = col_grupo_chave(chave, idx, 8);
    assert(n == 2 && !strcmp(col_folder(idx[0])->id, "f2") && !strcmp(col_folder(idx[1])->id, "f1"));
    assert(!col_local_mover_pasta("c1", "f2", -1) &&   // ja esta primeiro
           !col_local_mover_pasta("c1", "f2", 0) && !col_local_mover_pasta("c1", "zz", 1));
    // Pasta da conta sai por lapide e nao volta no proximo pull.
    assert(col_local_pasta_remover("c1", "f1") && !acharCol("c1", "f1"));
    assert(!col_local_pasta_remover("c1", "f1"));
    // Apagar colecao da conta esconde; restaurar traz de volta do snapshot.
    assert(col_local_apagar("c2") && !acharCol("c2", "f3") && col_local_apagado("c2"));
    assert(!col_local_apagar("c2") && !col_local_apagar("naoexiste"));
    assert(col_local_restaurar("c2") && acharCol("c2", "f3") && !col_local_apagado("c2"));
    assert(!col_local_restaurar("c2"));
    // Pull novo: a conta manda o mesmo conjunto, o overlay reaplica tudo.
    assert(col_definir_json(conta2) == 3);
    assert(col_n() == 3 && acharCol("minha", "lf1") && acharCol("c1", "f2") &&
           acharCol("c2", "f3") && !acharCol("c1", "f1"));
    assert(!strcmp(acharCol("minha", "lf1")->group, "Renomeada") &&
           col_local_pin("minha") && col_local_pin("c1"));
    assert(locaisGravados[1] && strstr(locaisGravados[1], "pasta\tminha\tlf1") &&
           strstr(locaisGravados[1], "Renomeada") && strstr(locaisGravados[1], "ord\tc1\t0\tf2"));
    // "Reinicio": memoria solta, overlay volta do arquivo do perfil.
    col_esquecer_perfil();
    assert(col_definir_json(conta2) == 3);
    assert(col_n() == 3 && acharCol("minha", "lf1") && col_local_pin("c1") &&
           !strcmp(acharCol("c1", "f2")->group, "Streaming TV") &&
           !strcmp(acharCol("minha", "lf1")->coverEmoji, "\xF0\x9F\x8E\xAC") &&
           !strcmp(acharCol("minha", "lf1")->heroVideo, "https://img/clip.mp4") &&
           acharCol("minha", "lf1")->focusGifOn == 0);
    puts("ok  campos novos da pasta (#25): coverEmoji/heroVideo/focusGifOn persistem no arquivo do perfil");
    // Substituir (#25 folder Save): edicao da pasta da conta vira registro local que
    // a SOBPOE com o MESMO id (sem lapide, sem duplicar); segunda edicao troca o registro.
    { ColFolder e; ColSource s2;
      assert(acharCol("c1", "f2"));
      memset(&s2, 0, sizeof s2);
      snprintf(s2.prov, sizeof s2.prov, "tmdb");
      snprintf(s2.tmdbTipo, sizeof s2.tmdbTipo, "COMPANY");
      s2.tmdbId = 420;
      snprintf(s2.midia, sizeof s2.midia, "MOVIE");
      snprintf(s2.title, sizeof s2.title, "Marvel Studios");
      memset(&e, 0, sizeof e);
      snprintf(e.groupId, sizeof e.groupId, "c1");
      snprintf(e.group, sizeof e.group, "Streaming TV");
      snprintf(e.id, sizeof e.id, "f2");
      snprintf(e.title, sizeof e.title, "Segunda Editada");
      snprintf(e.coverEmoji, sizeof e.coverEmoji, "\xF0\x9F\x94\xA5");
      snprintf(e.heroVideo, sizeof e.heroVideo, "https://img/clip2.mp4");
      e.focusGifOn = 0; e.hideTitle = 1;
      e.nSources = 1; e.sources = &s2;
      assert(col_local_pasta_substituir("c1", "f2", &e));
      assert(col_n() == 3 && !strcmp(acharCol("c1", "f2")->title, "Segunda Editada") &&
             !strcmp(acharCol("c1", "f2")->coverEmoji, "\xF0\x9F\x94\xA5") &&
             !strcmp(acharCol("c1", "f2")->heroVideo, "https://img/clip2.mp4") &&
             acharCol("c1", "f2")->focusGifOn == 0 && acharCol("c1", "f2")->hideTitle == 1 &&
             !strcmp(acharCol("c1", "f2")->sources[0].prov, "tmdb") &&
             acharCol("c1", "f2")->sources[0].tmdbId == 420);
      assert(!col_local_pasta_substituir("c1", "zz", &e));   // origem inexistente nao entra
      snprintf(e.title, sizeof e.title, "Segunda Rev2");
      assert(col_local_pasta_substituir("c1", "f2", &e) &&
             !strcmp(acharCol("c1", "f2")->title, "Segunda Rev2") && col_n() == 3);
      assert(locaisGravados[1] && strstr(locaisGravados[1], "pasta\tc1\tf2") &&
             strstr(locaisGravados[1], "clip2.mp4"));
      puts("ok  substituir (#25): pasta editada sobrepoe a da conta com id estavel, sem duplicar"); }
    { char bd[512] = ""; int gl = -1, vw = -1, sa = -1;
      assert(col_local_disp("c1", bd, sizeof bd, &gl, &vw, &sa) &&
             !strcmp(bd, "https://img/bd.jpg") && gl == 0 && vw == 1 && sa == 0); }
#ifdef NV_TPK_NUVIO_HOME
    assert(!strcmp(col_banner(acharCol("c1", "f2")), "https://img/bd.jpg"));
#endif
    // Apagar a colecao local esconde sem destruir; restaurar reinjeta.
    assert(col_local_apagar("minha") && !acharCol("minha", "lf1"));
    assert(col_local_restaurar("minha") && acharCol("minha", "lf1"));
    // Remover a pasta local apaga o registro: o pull nao a revive.
    assert(col_local_pasta_remover("minha", "lf1") && !acharCol("minha", "lf1"));
    assert(col_definir_json(conta2) == 3 && !acharCol("minha", "lf1") && col_local_tem("minha"));
    // Perfil 2: nada disto existe la.
    perfilTeste = 2;
    col_esquecer_perfil();
    assert(col_definir_json(conta2) == 3);
    assert(!col_local_tem("minha") && !col_local_pin("minha") && !col_local_pin("c1") &&
           acharCol("c1", "f1") && !strcmp(acharCol("c1", "f1")->group, "Streaming"));
    { char bd[512] = ""; int gl, vw, sa;
      assert(!col_local_disp("c1", bd, sizeof bd, &gl, &vw, &sa)); }
    // Perfil 1 de novo: o overlay continua no arquivo dele.
    perfilTeste = 1;
    col_esquecer_perfil();
    assert(col_definir_json(conta2) == 3);
    assert(col_local_tem("minha") && !acharCol("minha", "lf1") && !acharCol("c1", "f1") &&
           col_local_pin("c1") && acharCol("c1", "f2"));
#ifdef NV_TPK_NUVIO_HOME
    assert(!strcmp(col_capa(acharCol("c1", "f2")), "https://img/bd.jpg"));
#endif
    puts("ok  escrita local: cria/renomeia/apaga/restaura colecao, pasta entra/sai/reordena, pin persiste apos sync e isola por perfil"); }

  { // Export para a conta (#25): o snapshot sai no formato normalizado
    // oficial, com a disp DA CONTA preservada pelo cache do parser (pin/
    // glow/view/showAll que o parser nao lia), a URL crua do GIF mesmo com
    // enabled=false, e os overrides locais (disp/pin/lapide) vencendo.
    static const char *contaExp =
      "{\"collections\":["
      "{\"id\":\"ec1\",\"title\":\"Exporta\",\"backdropImageUrl\":\"https://img/conta-bg.jpg\","
      "\"pinToTop\":true,\"focusGlowEnabled\":false,\"viewMode\":\"ROWS\",\"showAllTab\":false,"
      "\"folders\":[{\"id\":\"ef1\",\"title\":\"Pasta Um\",\"coverImageUrl\":\"https://img/capa.jpg\","
      "\"focusGifUrl\":\"https://img/g.gif\",\"focusGifEnabled\":false,\"coverEmoji\":\"ESTRELA\","
      "\"tileShape\":\"POSTER\",\"hideTitle\":true,\"heroBackdropUrl\":\"https://img/hero.jpg\","
      "\"heroVideoUrl\":\"https://img/v.mp4\",\"titleLogoUrl\":\"https://img/logo.png\","
      "\"sources\":["
      "{\"provider\":\"addon\",\"addonId\":\"org.x\",\"addonBaseUrl\":\"https://addon/base\","
      "\"type\":\"movie\",\"catalogId\":\"nf_movies\",\"title\":\"NF Movies\",\"genre\":\"Drama\"},"
      "{\"provider\":\"tmdb\",\"tmdbSourceType\":\"LIST\",\"title\":\"Minha Lista\",\"tmdbId\":77,"
      "\"mediaType\":\"TV\",\"sortBy\":\"rating.desc\",\"filters\":{\"with_genres\":\"18\"}},"
      "{\"provider\":\"trakt\",\"title\":\"Lista Trakt\",\"traktListId\":1234,"
      "\"mediaType\":\"TV\",\"sortBy\":\"rank\",\"sortHow\":\"desc\"}]}]},"
      "{\"id\":\"ec2\",\"title\":\"Some\",\"folders\":[{\"id\":\"ef2\",\"title\":\"Pasta Dois\","
      "\"sources\":[{\"addonId\":\"a\",\"type\":\"series\",\"catalogId\":\"k\"}]}]}"
      "]}";
    unsigned revExp = 0;
    char *exp1, *exp2, *exp3;
    assert(col_definir_json(contaExp) == 2);
    exp1 = col_exportar_json(&revExp);
    assert(exp1 && revExp == col_rev_local());
    assert(strstr(exp1, "\"id\":\"ec1\""));
    assert(strstr(exp1, "\"pinToTop\":true"));
    assert(strstr(exp1, "\"focusGlowEnabled\":false"));
    assert(strstr(exp1, "\"viewMode\":\"ROWS\""));
    assert(strstr(exp1, "\"showAllTab\":false"));
    assert(strstr(exp1, "\"backdropImageUrl\":\"https://img/conta-bg.jpg\""));
    assert(strstr(exp1, "\"focusGifUrl\":\"https://img/g.gif\""));   // URL crua do cache
    assert(strstr(exp1, "\"focusGifEnabled\":false"));
    assert(strstr(exp1, "\"tileShape\":\"POSTER\""));
    assert(strstr(exp1, "\"hideTitle\":true"));
    assert(strstr(exp1, "\"coverEmoji\":\"ESTRELA\"") != NULL);
    assert(strstr(exp1, "\"tmdbId\":77"));
    assert(strstr(exp1, "\"tmdbSourceType\":\"LIST\""));
    assert(strstr(exp1, "\"with_genres\":\"18\""));
    assert(strstr(exp1, "\"traktListId\":1234"));
    assert(strstr(exp1, "\"sortHow\":\"desc\""));
    assert(strstr(exp1, "\"catalogId\":\"nf_movies\""));
    // catalogSources so tem fontes addon (sem a chave provider): os dois
    // fontes addon do fixture (ec1 + ec2) dao exatamente 2 ocorrencias.
    { const char *p = exp1; int n = 0;
      while ((p = strstr(p, "\"provider\":\"addon\"")) != NULL) { n++; p++; }
      assert(n == 2); }
    free(exp1);
    // Override local vence a conta: disp novo e pin explicito desligado.
    assert(col_local_disp_definir("ec1", "https://img/local-bg.jpg", 1, 2, 1));
    assert(col_local_pin_definir("ec1", 0));
    exp2 = col_exportar_json(NULL);
    assert(exp2);
    assert(strstr(exp2, "\"backdropImageUrl\":\"https://img/local-bg.jpg\""));
    assert(strstr(exp2, "\"focusGlowEnabled\":true"));
    assert(strstr(exp2, "\"viewMode\":\"FOLLOW_LAYOUT\""));
    assert(strstr(exp2, "\"showAllTab\":true"));
    assert(strstr(exp2, "\"pinToTop\":false"));
    free(exp2);
    // Lapide: a colecao some do export (e o push a apaga na conta).
    assert(col_local_apagar("ec2"));
    exp3 = col_exportar_json(NULL);
    assert(exp3 && strstr(exp3, "\"id\":\"ec2\"") == NULL);
    assert(strstr(exp3, "\"id\":\"ec1\""));
    free(exp3);
    assert(col_rev_local() > 0);
    puts("ok  exportar (#25): formato oficial, disp da conta preservada, override local vence, lapide sai do push"); }

  puts("colecoes: tudo ok");
  return 0;
}
