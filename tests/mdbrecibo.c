// T136: decodeMdbHistoryReceipt (mdbListHistoryReceiptDisjointIds.test.mjs)
// — recibos disjuntos casam, conflitantes/ambiguos rejeitam tudo.
#include "../src/mdbrecibo.h"
#include "../src/idirmaos.h"
#include <stdio.h>
#include <string.h>
#include <assert.h>

static int falhas;
static void confere(const char *oQue, int ok) {
  printf("%s %s\n", ok ? "ok   " : "FALHA", oQue);
  if (!ok) falhas++;
}
static MdbAlvo episodio(const char *imdb, int ep) {
  MdbAlvo a;
  memset(&a, 0, sizeof a);
  a.episodio = 1;
  snprintf(a.ids.imdb, sizeof a.ids.imdb, "%s", imdb);
  a.season = 1;
  a.episode = ep;
  a.watchedAtMs = 1765332060000LL;
  return a;
}
static MdbAlvo filme(const char *imdb, long tmdb) {
  MdbAlvo a;
  memset(&a, 0, sizeof a);
  snprintf(a.ids.imdb, sizeof a.ids.imdb, "%s", imdb);
  a.ids.tmdb = tmdb;
  a.season = a.episode = -1;
  a.watchedAtMs = 1765332060000LL;
  return a;
}
#define W "2026-12-10T03:01:00.838Z"

int main(void) {
  MdbAlvo mud[6], conf[8];
  int nConf, completo, snapshot, rc, i;

  // Serie ao vivo: show devolve mdblist+tmdb, sem imdb; 6 plays disjuntos.
  for (i = 0; i < 6; i++) mud[i] = episodio("tt32245002", i + 1);
  rc = mdbrecibo_decodificar(
      "{\"updated\":{\"movies\":0,\"shows\":0,\"seasons\":0,\"episodes\":6},"
      "\"not_found\":{\"movies\":[],\"shows\":[],\"seasons\":[],\"episodes\":[]},"
      "\"plays\":["
      "{\"type\":\"episode\",\"watched_at\":\"" W "\",\"ids\":{\"tmdb\":4135297,\"tvdb\":10484569},\"season\":1,\"number\":1,\"show\":{\"mdblist\":\"3fgeh\",\"tmdb\":217529},\"added\":true},"
      "{\"type\":\"episode\",\"watched_at\":\"" W "\",\"ids\":{\"tmdb\":4135298,\"tvdb\":10484570},\"season\":1,\"number\":2,\"show\":{\"mdblist\":\"3fgeh\",\"tmdb\":217529},\"added\":true},"
      "{\"type\":\"episode\",\"watched_at\":\"" W "\",\"ids\":{\"tmdb\":4135299,\"tvdb\":10484571},\"season\":1,\"number\":3,\"show\":{\"mdblist\":\"3fgeh\",\"tmdb\":217529},\"added\":true},"
      "{\"type\":\"episode\",\"watched_at\":\"" W "\",\"ids\":{\"tmdb\":4135300,\"tvdb\":10484572},\"season\":1,\"number\":4,\"show\":{\"mdblist\":\"3fgeh\",\"tmdb\":217529},\"added\":true},"
      "{\"type\":\"episode\",\"watched_at\":\"" W "\",\"ids\":{\"tmdb\":4135301,\"tvdb\":10484573},\"season\":1,\"number\":5,\"show\":{\"mdblist\":\"3fgeh\",\"tmdb\":217529},\"added\":true},"
      "{\"type\":\"episode\",\"watched_at\":\"" W "\",\"ids\":{\"tmdb\":4135302,\"tvdb\":10484574},\"season\":1,\"number\":6,\"show\":{\"mdblist\":\"3fgeh\",\"tmdb\":217529},\"added\":true}]}",
      mud, 6, 0, conf, 8, &nConf, &completo, &snapshot);
  confere("serie disjunta: rc 0, completo, sem snapshot", rc == 0 && completo && !snapshot);
  confere("serie disjunta: 6 confirmados", nConf == 6);
  confere("serie disjunta: ids mesclados do 1o",
          !strcmp(conf[0].ids.imdb, "tt32245002") && conf[0].ids.tmdb == 217529 &&
              !strcmp(conf[0].ids.mdblist, "3fgeh"));
  confere("serie disjunta: epTmdb/epTvdb do 1o",
          conf[0].epTmdb == 4135297 && conf[0].epTvdb == 10484569);
  confere("serie disjunta: watched_at lido", conf[0].watchedAtMs > 0);

  // Os confirmados alimentam os grupos de irmaos mdblist (T135).
  mdbrecibo_registrar_irmaos(conf, nConf);
  {
    char irmaos[8][IDIRMAOS_ALIAS_MAX];
    int ni = idirmaos_irmaos("mdblist", "tt32245002", irmaos, 8);
    confere("irmaos mdblist registrados", ni == 3);
    idirmaos_limpar("mdblist");
  }

  // Filme disjunto: resposta omite o imdb.
  {
    MdbAlvo m1 = filme("tt1234567", 0);
    rc = mdbrecibo_decodificar(
        "{\"updated\":{\"movies\":1},\"not_found\":{\"movies\":[],\"shows\":[],\"seasons\":[],\"episodes\":[]},"
        "\"plays\":[{\"type\":\"movie\",\"ids\":{\"mdblist\":\"abcde\",\"tmdb\":98765},\"watched_at\":\"" W "\",\"added\":true}]}",
        &m1, 1, 0, conf, 8, &nConf, &completo, &snapshot);
    confere("filme disjunto casa", rc == 0 && nConf == 1 && completo);
    confere("filme disjunto: ids mesclados",
            !strcmp(conf[0].ids.imdb, "tt1234567") && conf[0].ids.tmdb == 98765 &&
                !strcmp(conf[0].ids.mdblist, "abcde"));
  }

  // Conflito: imdb divergente; e tmdb divergente com imdb conhecido.
  {
    MdbAlvo m1 = filme("tt123", 0);
    rc = mdbrecibo_decodificar(
        "{\"updated\":{\"movies\":1},\"plays\":[{\"type\":\"movie\",\"ids\":{\"imdb\":\"tt999\",\"tmdb\":999},\"watched_at\":\"" W "\"}]}",
        &m1, 1, 0, conf, 8, &nConf, &completo, &snapshot);
    confere("conflito de imdb rejeita", rc == -1);
    MdbAlvo m2 = filme("tt123", 123);
    rc = mdbrecibo_decodificar(
        "{\"updated\":{\"movies\":1},\"plays\":[{\"type\":\"movie\",\"ids\":{\"mdblist\":\"xyz\",\"tmdb\":999},\"watched_at\":\"" W "\"}]}",
        &m2, 1, 0, conf, 8, &nConf, &completo, &snapshot);
    confere("conflito de tmdb rejeita", rc == -1);
  }

  // Ambiguos: dois titulos disjuntos, um candidato so nao decide.
  {
    MdbAlvo duas[2];
    duas[0] = episodio("tt111", 1);
    duas[1] = episodio("tt222", 1);
    rc = mdbrecibo_decodificar(
        "{\"updated\":{\"episodes\":1},\"plays\":[{\"type\":\"episode\",\"watched_at\":\"" W "\",\"season\":1,\"number\":1,\"show\":{\"mdblist\":\"x\",\"tmdb\":555}}]}",
        duas, 2, 0, conf, 8, &nConf, &completo, &snapshot);
    confere("ambiguo serie rejeita", rc == -1);
    MdbAlvo doisFilmes[2];
    doisFilmes[0] = filme("tt111", 0);
    doisFilmes[1] = filme("tt222", 0);
    rc = mdbrecibo_decodificar(
        "{\"updated\":{\"movies\":1},\"plays\":[{\"type\":\"movie\",\"ids\":{\"mdblist\":\"x\",\"tmdb\":555},\"watched_at\":\"" W "\"}]}",
        doisFilmes, 2, 0, conf, 8, &nConf, &completo, &snapshot);
    confere("ambiguo filme rejeita", rc == -1);
  }

  // Desambiguacao: uma serie tem tmdb conflitante, a outra casa.
  {
    MdbAlvo duas[2];
    duas[0] = episodio("tt111", 1);
    duas[0].ids.tmdb = 100;
    duas[1] = episodio("tt222", 1);
    rc = mdbrecibo_decodificar(
        "{\"updated\":{\"episodes\":1},\"plays\":[{\"type\":\"episode\",\"watched_at\":\"" W "\",\"season\":1,\"number\":1,\"show\":{\"mdblist\":\"b\",\"tmdb\":200}}]}",
        duas, 2, 0, conf, 8, &nConf, &completo, &snapshot);
    confere("misto desambiguado: tt222", rc == 0 && nConf == 1 &&
            !strcmp(conf[0].ids.imdb, "tt222") && conf[0].ids.tmdb == 200);
  }

  // Fallback episodioTmdbId quando os ids da obra sao disjuntos.
  {
    MdbAlvo alvo = episodio("tt333", 1);
    alvo.epTmdb = 4135297;
    rc = mdbrecibo_decodificar(
        "{\"updated\":{\"episodes\":1},\"plays\":[{\"type\":\"episode\",\"watched_at\":\"" W "\",\"ids\":{\"tmdb\":4135297},\"season\":1,\"number\":1,\"show\":{\"mdblist\":\"3fgeh\",\"tmdb\":217529}}]}",
        &alvo, 1, 0, conf, 8, &nConf, &completo, &snapshot);
    confere("fallback epTmdb casa", rc == 0 && nConf == 1 &&
            !strcmp(conf[0].ids.imdb, "tt333") && conf[0].ids.tmdb == 217529);
    alvo.episode = 7;
    rc = mdbrecibo_decodificar(
        "{\"updated\":{\"episodes\":1},\"plays\":[{\"type\":\"episode\",\"watched_at\":\"" W "\",\"ids\":{\"tmdb\":4135297},\"season\":1,\"number\":1,\"show\":{\"mdblist\":\"3fgeh\",\"tmdb\":217529}}]}",
        &alvo, 1, 0, conf, 8, &nConf, &completo, &snapshot);
    confere("fallback epTmdb usa id mesmo com coordenadas diferentes", rc == 0 && nConf == 1 && conf[0].episode == 7);
  }

  // Receipt timestamps must obey the reference's strict calendar and zone rules.
  {
    MdbAlvo alvo = filme("", 1);
    const char *bad[] = {"2026-02-30T03:01:00Z", "2026-01-01T25:00:00Z",
      "2026-01-01T00:00:00+19:00", "2026-01-01T00:00:00",
      "2026-01-01T00:00:00Zjunk"};
    char json[512];
    for (i = 0; i < (int)(sizeof bad / sizeof bad[0]); ++i) {
      snprintf(json, sizeof json, "{\"updated\":{\"movies\":1},\"plays\":[{\"type\":\"movie\",\"ids\":{\"tmdb\":1},\"watched_at\":\"%s\"}]}", bad[i]);
      rc = mdbrecibo_decodificar(json, &alvo, 1, 0, conf, 8, &nConf, &completo, &snapshot);
      confere("data invalida rejeitada", rc == -1 && nConf == 0);
    }
    rc = mdbrecibo_decodificar("{\"updated\":{\"movies\":1},\"plays\":[{\"type\":\"movie\",\"ids\":{\"tmdb\":1},\"watched_at\":\"2026-01-01T00:00:00Z\\u0000junk\"}]}", &alvo, 1, 0, conf, 8, &nConf, &completo, &snapshot);
    confere("data com nul nao confirma", rc == -1 && nConf == 0);
    rc = mdbrecibo_decodificar("{\"updated\":{\"movies\":1},\"plays\":[{\"type\":\"movie\",\"ids\":{\"tmdb\":1},\"watched_at\":\"1970-01-01T00:00:00Z\"}]}", &alvo, 1, 0, conf, 8, &nConf, &completo, &snapshot);
    confere("epoch zero aceito", rc == 0 && nConf == 1 && conf[0].watchedAtMs == 0);
    {
      const char *valid[] = {"1969-12-31T23:59:59.999Z", "2024-02-29T12:34:56.123456789+05:30", "2026-01-01 00:00:00"};
      const long long expected[] = {-1, 1709190296123LL, 1767225600000LL};
      for (i = 0; i < 3; i++) {
        snprintf(json, sizeof json, "{\"updated\":{\"movies\":1},\"plays\":[{\"type\":\"movie\",\"ids\":{\"tmdb\":1},\"watched_at\":\"%s\"}]}", valid[i]);
        rc = mdbrecibo_decodificar(json, &alvo, 1, 0, conf, 8, &nConf, &completo, &snapshot);
        confere("data valida e instante exato", rc == 0 && nConf == 1 && conf[0].watchedAtMs == expected[i]);
      }
    }
  }

  {
    MdbAlvo dois[2] = {filme("tt1", 1), filme("tt2", 2)};
    rc = mdbrecibo_decodificar("{\"updated\":{\"movies\":2},\"plays\":[]}", dois, 2, 0, conf, 1, &nConf, &completo, &snapshot);
    confere("buffer insuficiente nao confirma recibo", rc == -1 && nConf == 0);
  }

  { MdbAlvo eps[2] = {episodio("tt987", 1), episodio("tt987", 1)};
    eps[1].season = 2;
    rc = mdbrecibo_decodificar("{\"updated\":{\"episodes\":2},\"plays\":[{\"type\":\"episode\",\"show\":{\"imdb\":\"tt987\",\"season\":2},\"season\":1,\"number\":1,\"watched_at\":\"" W "\"}]}", eps, 2, 0, conf, 8, &nConf, &completo, &snapshot);
    confere("direct season wins over nested season", rc == 0 && nConf == 1 && conf[0].season == 1);
    rc = mdbrecibo_decodificar("{\"updated\":{\"episodes\":1},\"plays\":[{\"type\":\"episode\",\"show\":{\"imdb\":\"tt987\"},\"season\":\"1junk\",\"number\":1,\"watched_at\":\"" W "\"}]}", eps, 1, 0, conf, 8, &nConf, &completo, &snapshot);
    confere("invalid season text rejected", rc == -1 && nConf == 0);
    rc = mdbrecibo_decodificar("{\"updated\":{\"episodes\":1},\"plays\":[{\"type\":\"episode\",\"show\":{\"imdb\":\"tt987\"},\"season\":1,\"number\":null,\"episode\":1,\"watched_at\":\"" W "\"}]}", eps, 1, 0, conf, 8, &nConf, &completo, &snapshot);
    confere("null number falls back to episode", rc == 0 && nConf == 1 && conf[0].episode == 1);
  }

  // Regras de compatibilidade do scrobble (recusa so em conflito real).
  {
    MdbAlvo alvo = filme("", 1);
    rc = mdbrecibo_decodificar("{\"updated\":{\"extra\":{\"movies\":1}},\"plays\":[]}", &alvo, 1, 0, conf, 8, &nConf, &completo, &snapshot);
    confere("nested movie count cannot confirm", rc == 0 && !completo && snapshot);
    rc = mdbrecibo_decodificar("{\"updated\":{\"movies\":\"1junk\"},\"plays\":[]}", &alvo, 1, 0, conf, 8, &nConf, &completo, &snapshot);
    confere("count numeric prefix cannot confirm", rc == 0 && !completo && snapshot);
    rc = mdbrecibo_decodificar("{\"updated\":{\"movies\":1.5},\"plays\":[]}", &alvo, 1, 0, conf, 8, &nConf, &completo, &snapshot);
    confere("fractional numeric count matches reference", rc == 0 && completo && !snapshot);
    rc = mdbrecibo_decodificar("{\"updated\":{\"movies\":\"1.5\"},\"plays\":[]}", &alvo, 1, 0, conf, 8, &nConf, &completo, &snapshot);
    confere("fractional text count matches reference", rc == 0 && completo && !snapshot);
    const char *invalidos[] = {"1.5", "9007199254740992", "999999999999999999999999999", "\"01\""};
    char json[512];
    for (i = 0; i < (int)(sizeof invalidos / sizeof invalidos[0]); i++) {
      snprintf(json, sizeof json, "{\"updated\":{\"movies\":1},\"plays\":[{\"type\":\"movie\",\"ids\":{\"tmdb\":%s},\"watched_at\":\"" W "\"}]}", invalidos[i]);
      rc = mdbrecibo_decodificar(json, &alvo, 1, 0, conf, 8, &nConf, &completo, &snapshot);
      confere("id numerico invalido rejeitado", rc == -1);
    }
    rc = mdbrecibo_decodificar("{\"updated\":{\"movies\":1},\"plays\":[{\"type\":\"movie\",\"ids\":{\"tmdb\":1e0},\"watched_at\":\"" W "\"}]}", &alvo, 1, 0, conf, 8, &nConf, &completo, &snapshot);
    confere("id numerico em notacao exponencial", rc == 0 && nConf == 1 && conf[0].ids.tmdb == 1);
    rc = mdbrecibo_decodificar("{\"updated\":{\"movies\":1},\"not_found\":{\"movies\":{}},\"plays\":[]}", &alvo, 1, 0, conf, 8, &nConf, &completo, &snapshot);
    confere("not_found objeto invalido rejeitado", rc == -1 && nConf == 0);
    rc = mdbrecibo_decodificar("{\"updated\":{\"movies\":1},\"not_found\":{\"movies\":\"1\"},\"plays\":[]}", &alvo, 1, 0, conf, 8, &nConf, &completo, &snapshot);
    confere("not_found texto numerico pede snapshot", rc == 0 && !completo && snapshot);
    rc = mdbrecibo_decodificar("{\"updated\":{\"movies\":1},\"not_found\":{\"movies\":\"0x0p0\"},\"plays\":[]}", &alvo, 1, 0, conf, 8, &nConf, &completo, &snapshot);
    confere("not_found hexadecimal C invalido rejeitado", rc == -1 && nConf == 0);
    rc = mdbrecibo_decodificar("{\"updated\":{\"movies\":1},\"not_found\":{\"movies\":\"0b0\"},\"plays\":[]}", &alvo, 1, 0, conf, 8, &nConf, &completo, &snapshot);
    confere("not_found zero binario completa", rc == 0 && completo && !snapshot);
    rc = mdbrecibo_decodificar("{\"updated\":{\"movies\":1},\"not_found\":{\"movies\":\"0o10\"},\"plays\":[]}", &alvo, 1, 0, conf, 8, &nConf, &completo, &snapshot);
    confere("not_found octal positivo pede snapshot", rc == 0 && !completo && snapshot);
    rc = mdbrecibo_decodificar("{\"updated\":{\"movies\":1},\"not_found\":{\"movies\":\"0b2\"},\"plays\":[]}", &alvo, 1, 0, conf, 8, &nConf, &completo, &snapshot);
    confere("not_found binario invalido rejeitado", rc == -1 && nConf == 0);
    rc = mdbrecibo_decodificar("{\"updated\":{\"movies\":1},\"not_found\":{\"movies\":\"0o400000000000000000\"},\"plays\":[]}", &alvo, 1, 0, conf, 8, &nConf, &completo, &snapshot);
    confere("not_found octal acima de safe integer rejeitado", rc == -1 && nConf == 0);
    rc = mdbrecibo_decodificar("{\"updated\":{\"movies\":1},\"not_found\":{\"movies\":\"-0b0\"},\"plays\":[]}", &alvo, 1, 0, conf, 8, &nConf, &completo, &snapshot);
    confere("not_found binario com sinal rejeitado", rc == -1 && nConf == 0);
    rc = mdbrecibo_decodificar("{\"updated\":{\"movies\":1},\"not_found\":{\"movies\":\"\\u0000junk\"},\"plays\":[]}", &alvo, 1, 0, conf, 8, &nConf, &completo, &snapshot);
    confere("not_found nul nao confirma", rc == -1 && nConf == 0);
    rc = mdbrecibo_decodificar("{\"updated\":{\"movies\":1},\"not_found\":{\"movies\":\"\"},\"plays\":[]}", &alvo, 1, 0, conf, 8, &nConf, &completo, &snapshot);
    confere("not_found texto vazio igual a zero", rc == 0 && completo && !snapshot);
    {
      char muito[150], corpo[512];
      memset(muito, '0', sizeof muito - 2); muito[sizeof muito - 2] = 'x'; muito[sizeof muito - 1] = 0;
      snprintf(corpo, sizeof corpo, "{\"updated\":{\"movies\":1},\"not_found\":{\"movies\":\"%s\"},\"plays\":[]}", muito);
      rc = mdbrecibo_decodificar(corpo, &alvo, 1, 0, conf, 8, &nConf, &completo, &snapshot);
      confere("not_found texto longo nao truncado", rc == -1 && nConf == 0);
    }
    nConf = 99;
    rc = mdbrecibo_decodificar("{\"updated\":{\"movies\":1},\"not_found\":{\"movies\":1e300}}", &alvo, 1, 0, conf, 8, &nConf, &completo, &snapshot);
    confere("contagem fora do limite rejeitada sem saida", rc == -1 && nConf == 0);
    rc = mdbrecibo_decodificar("{\"updated\":{\"movies\":1},\"not_found\":{\"other\":1},\"plays\":[]}", &alvo, 1, 0, conf, 8, &nConf, &completo, &snapshot);
    confere("categoria desconhecida positiva pede snapshot", rc == 0 && !completo && snapshot);
    rc = mdbrecibo_decodificar("{\"updated\":{\"movies\":1},\"not_found\":{\"other\":0},\"plays\":[]}", &alvo, 1, 0, conf, 8, &nConf, &completo, &snapshot);
    confere("categoria desconhecida zero completa", rc == 0 && completo && !snapshot);
    rc = mdbrecibo_decodificar("{\"updated\":{\"movies\":1},\"not_found\":{\"other\":[1,\"x\",{}]},\"plays\":[]}", &alvo, 1, 0, conf, 8, &nConf, &completo, &snapshot);
    confere("categoria desconhecida array pede snapshot", rc == 0 && !completo && snapshot);
    rc = mdbrecibo_decodificar("{\"updated\":{\"movies\":1},\"not_found\":{\"other\":-1},\"plays\":[]}", &alvo, 1, 0, conf, 8, &nConf, &completo, &snapshot);
    confere("categoria desconhecida negativa rejeitada", rc == -1 && nConf == 0);
    rc = mdbrecibo_decodificar(" \n{\"updated\":{\"movies\":1},\"plays\":[],\"extra\":[-12.5e+2,\"ok\\u0041\",true,null,{}]} \t", &alvo, 1, 0, conf, 8, &nConf, &completo, &snapshot);
    confere("JSON valido com escape, numero e espaco confirma", rc == 0 && completo && !snapshot);
    { char object[2048];
      for (int members = 64; members <= 65; members++) {
        size_t at = (size_t)snprintf(object, sizeof object, "{\"updated\":{\"movies\":1},\"plays\":[],\"extra\":{");
        for (int j = 0; j < members; j++) at += (size_t)snprintf(object + at, sizeof object - at, "%s\"k%d\":0", j ? "," : "", j);
        assert(at + 3 < sizeof object);
        object[at++] = '}'; object[at++] = '}'; object[at] = 0;
        rc = mdbrecibo_decodificar(object, &alvo, 1, 0, conf, 8, &nConf, &completo, &snapshot);
        confere(members == 64 ? "64 object members accepted" : "65 object members rejected",
                members == 64 ? (rc == 0 && completo) : (rc == -1 && nConf == 0));
      }
    }
    { char deep[400]; size_t at = 0;
      at += (size_t)snprintf(deep + at, sizeof deep - at, "{\"updated\":{\"movies\":1},\"plays\":[],\"x\":");
      for (int j = 0; j < 65; j++) deep[at++] = '[';
      deep[at++] = '0';
      for (int j = 0; j < 65; j++) deep[at++] = ']';
      deep[at++] = '}'; deep[at] = 0;
      rc = mdbrecibo_decodificar(deep, &alvo, 1, 0, conf, 8, &nConf, &completo, &snapshot);
      confere("nesting excessive fails closed", rc == -1 && nConf == 0);
    }
    {
      const char *invalidos_json[] = {
        "{\"updated\":{\"movies\":1},\"plays\":[],\"\\u0078\":1}",
        "{\"updated\":{\"movies\":1},\"not_found\":{},\"not_found\":{\"movies\":[1]},\"plays\":[]}",
        "{\"updated\":{\"movies\":1,\"movies\":0},\"plays\":[]}",
        "{\"updated\":{\"movies\":1},\"not_found\":{\"movies\":0,\"movies\":1},\"plays\":[]}",
        "\v{\"updated\":{\"movies\":1},\"plays\":[]}",
        "{\"updated\":{\"movies\":1},\"plays\":[]}\f",
        "{\"updated\":{\"movies\":1},\"plays\":[],\"x\":\"\\q\"}",
        "{\"updated\":{\"movies\":1},\"plays\":[],\"x\":\"\\u12xz\"}",
        "{\"updated\":{\"movies\":1},\"plays\":[],\"x\":[1,]}",
        "{\"updated\":{\"movies\":1},\"plays\":[],\"x\":1e+}",
        "{\"updated\":{\"movies\":1},\"plays\":[],\"x\":1.}",
        "{\"updated\":{\"movies\":1},\"plays\":[]",
        "{\"updated\":{\"movies\":1},\"plays\":[]} trailing",
        "{\"updated\":{\"movies\":1},\"plays\":[],}",
        "{\"updated\":{\"movies\":01},\"plays\":[]}",
        "{\"updated\":{\"movies\":1},\"plays\":[],\"extra\":tru}",
        "{\"updated\":{\"movies\":1},\"not_found\":false}",
        "{\"updated\":{\"movies\":1},\"errors\":false}",
        "{\"updated\":{\"movies\":1},\"plays\":{}}",
        "{\"updated\":{\"movies\":1},\"plays\":[42]}",
        "{\"updated\":{\"movies\":1},\"plays\":[{\"type\":\"movie\",\"ids\":{\"tmdb\":1},\"watched_at\":\"" W "\"},42]}"
      };
      for (i = 0; i < (int)(sizeof invalidos_json / sizeof invalidos_json[0]); i++) {
        rc = mdbrecibo_decodificar(invalidos_json[i], &alvo, 1, 0, conf, 8, &nConf, &completo, &snapshot);
        confere("estrutura inesperada nao confirma", rc == -1 && nConf == 0);
      }
    }
  }
  {
    MdbAlvo a = episodio("tt987", 1);
    char irmaos[8][IDIRMAOS_ALIAS_MAX];
    memset(a.ids.mdblist, 'x', sizeof a.ids.mdblist - 1);
    a.ids.mdblist[sizeof a.ids.mdblist - 1] = 0;
    idirmaos_limpar("mdblist");
    mdbrecibo_registrar_irmaos(&a, 1);
    i = idirmaos_irmaos("mdblist", "tt987", irmaos, 8);
    confere("alias longo nao e truncado", i == 1 && !strcmp(irmaos[0], "imdb:tt987"));
    idirmaos_limpar("mdblist");
  }
  {
    MdbIds alvo = { "tt123", 0, 0, 0, "" };
    MdbIds disjunto = { "", 217529, 0, 0, "3fgeh" };
    MdbIds conflito = { "tt999", 0, 0, 0, "" };
    MdbIds igual = { "tt123", 0, 0, 0, "" };
    confere("scrobble: disjunto aceito", mdbrecibo_compativel(&alvo, &disjunto));
    confere("scrobble: conflito recusado", !mdbrecibo_compativel(&alvo, &conflito));
    confere("scrobble: igual casa", mdbrecibo_casa(&alvo, &igual));
    confere("scrobble: regra do oficial (!casa && !compativel)",
            (mdbrecibo_casa(&alvo, &disjunto) || mdbrecibo_compativel(&alvo, &disjunto)) &&
                !(mdbrecibo_casa(&alvo, &conflito) || mdbrecibo_compativel(&alvo, &conflito)));
  }

  printf("%s\n", falhas ? "FALHAS" : "PASS");
  return falhas ? 1 : 0;
}
