// O SELO DE STATUS DO DESTAQUE (T267): a tabela do web (status cru -> rotulo
// por tipo de obra), a combinacao dos selos da linha secundaria (os dois na
// mesma pilula, um so, nenhum) e as portas de visibilidade (heroi de
// continuacao e 1.4.9/grade nao tem selo nenhum), o parse do "status" da
// raiz da resposta do TMDB e o rotulo em caixa alta pronto para desenhar.
//
//   bash tests/herostatus.sh
#include "../src/ajustes.c"
#include "../src/home.h"
#include "../src/herostatus.h"
#include <assert.h>
#include <string.h>

static int decidir(int c, int s) {
  // As portas que o desenho passa: nada de linha secundaria (1.4.9/grade) e
  // o heroi de continuacao/proximo ("A SEGUIR") nao tem selo.
  return hero_selos_decidir(c, s, 0, 0, 0);
}

int main(void) {
  // Idioma CRAVADO: o rotulo do selo passa por i18n no idioma da interface.
  valor[AJ_IDIOMA] = IDIOMA_PT + 1;

  // --- A TABELA DO WEB (build-hero-display-model.js:158-170 + pt-br.json) ----
  // O genero da palavra segue o TIPO: serie/filme.
  assert(!strcmp(herostatus_chave("Ended", 1), "Encerrada"));
  assert(!strcmp(herostatus_chave("Ended", 0), "Encerrado"));
  assert(!strcmp(herostatus_chave("Returning Series", 1), "Renovada"));
  assert(!strcmp(herostatus_chave("continuing", 1), "Renovada"));
  assert(!strcmp(herostatus_chave("Continuing", 0), "Em Andamento"));
  assert(!strcmp(herostatus_chave("current", 1), "Em Exibição"));
  assert(!strcmp(herostatus_chave("Current", 0), "Em Cartaz"));
  // O TMDB grafia "Canceled" com um L; o web aceita os dois.
  assert(!strcmp(herostatus_chave("Canceled", 1), "Cancelada"));
  assert(!strcmp(herostatus_chave("Cancelled", 0), "Cancelado"));
  assert(!strcmp(herostatus_chave("Released", 1), "Lançada"));
  assert(!strcmp(herostatus_chave("Released", 0), "Lançado"));
  assert(!strcmp(herostatus_chave("Planned", 1), "Planejada"));
  assert(!strcmp(herostatus_chave("Planned", 0), "Planejado"));
  assert(!strcmp(herostatus_chave("Rumored", 1), "Rumores"));
  assert(!strcmp(herostatus_chave("Rumored", 0), "Rumores"));
  assert(!strcmp(herostatus_chave("In Production", 1), "Em Produção"));
  assert(!strcmp(herostatus_chave("Post Production", 0), "Pós-Produção"));
  // Desconhecido sai como veio (o fallback do web): NULL manda o desenho
  // usar o raw; vazio nao tem selo.
  assert(herostatus_chave("Pilot", 1) == NULL);
  assert(herostatus_chave("", 1) == NULL);
  assert(herostatus_chave(NULL, 0) == NULL);

  // --- OS QUATRO CASOS DO SELO (homeHeroBadges.test.mjs) ---------------------
  assert(decidir(1, 1) == 3);   // "VM14" + "USCITO": UMA pilula com traço
  assert(decidir(1, 0) == 1);   // so a classificacao: badge normal
  assert(decidir(0, 1) == 2);   // so o status: badge proprio
  assert(decidir(0, 0) == 0);   // nenhum: nada
  // Portas de visibilidade — o web zera badges no heroi de continuacao e
  // 1.4.9/grade nem tem a linha secundaria.
  assert(hero_selos_decidir(1, 1, 1, 0, 0) == 0);   // continuando
  assert(hero_selos_decidir(1, 1, 0, 1, 0) == 0);   // a seguir
  assert(hero_selos_decidir(1, 1, 0, 0, 1) == 0);   // 1.4.9/grade
  assert(hero_selos_decidir(0, 0, 0, 0, 1) == 0);

  // --- O PARSE DO TMDB (js_texto_raiz: a raiz e a regra) ---------------------
  { char raw[40];
    // Serie com objetos aninhados DEPOIS do status: temporadas nao mandam.
    const char *tv =
      "{"
      "\"name\":\"Arquivo\","
      "\"genres\":[{\"id\":18,\"name\":\"Drama\"}],"
      "\"number_of_seasons\":3,"
      "\"seasons\":[{\"season_number\":1,\"name\":\"Temporada 1\"},"
      "             {\"season_number\":2,\"name\":\"Temporada 2\"}],"
      "\"status\":\"Returning Series\","
      "\"type\":\"Scripted\""
      "}";
    assert(herostatus_parse(tv, raw, sizeof raw) == 1);
    assert(!strcmp(raw, "Returning Series"));
    // Filme: "Released" e o caso comum.
    const char *filme =
      "{\"title\":\"Obra\",\"budget\":0,\"status\":\"Released\"}";
    assert(herostatus_parse(filme, raw, sizeof raw) == 1);
    assert(!strcmp(raw, "Released"));
    // Sem status: nada.
    assert(herostatus_parse("{\"name\":\"Obra\"}", raw, sizeof raw) == 0);
    // Status vazio: nada (o web cai no fallback so com valor).
    assert(herostatus_parse("{\"status\":\"\"}", raw, sizeof raw) == 0);
  }

  // --- O ROTULO DO CACHE: publica cru, obtem caixa alta do idioma ------------
  { char rot[64];
    // Serie: "Ended" -> "ENCERRADA".
    herostatus_publicar("tt0001", 1, "Ended");
    assert(herostatus_obter("tt0001", 1, rot, sizeof rot) == 1);
    assert(!strcmp(rot, "ENCERRADA"));
    // Mesmo id como FILME e outra chave: "Encerrado", nao o rotulo da serie.
    assert(herostatus_obter("tt0001", 0, rot, sizeof rot) == 0);
    herostatus_publicar("tt0001", 0, "Ended");
    assert(herostatus_obter("tt0001", 0, rot, sizeof rot) == 1);
    assert(!strcmp(rot, "ENCERRADO"));
    // Acento sobrevive a caixa alta ("Pós-Produção" -> "PÓS-PRODUÇÃO").
    herostatus_publicar("tt0002", 0, "Post Production");
    assert(herostatus_obter("tt0002", 0, rot, sizeof rot) == 1);
    assert(!strcmp(rot, "P" "\xc3\x93" "S-PRODU" "\xc3\x87" "\xc3\x83" "O"));
    // Desconhecido: o RAW em caixa alta, como o web.
    herostatus_publicar("tt0003", 1, "Pilot");
    assert(herostatus_obter("tt0003", 1, rot, sizeof rot) == 1);
    assert(!strcmp(rot, "PILOT"));
    // Miss: vazio e 0.
    assert(herostatus_obter("tt0004", 1, rot, sizeof rot) == 0);
    assert(rot[0] == 0);
    // Id que nao e IMDb (tmdb:..., kitsu:...) guarda e devolve igual.
    herostatus_publicar("kitsu:41370", 1, "Finished");
    assert(herostatus_obter("kitsu:41370", 1, rot, sizeof rot) == 1);
    assert(!strcmp(rot, "FINISHED"));
    // A publicacao vazia nao cria entrada.
    herostatus_publicar("tt0005", 1, "");
    assert(herostatus_obter("tt0005", 1, rot, sizeof rot) == 0);
  }

  // --- O CACHE E LRU: sobra o recente, o antigo sai --------------------------
  { char rot[64]; int i;
    char id[24];
    for (i = 0; i < 140; i++) {          // 140 > HS_MAX (128)
      snprintf(id, sizeof id, "tt9%04d", i);
      herostatus_publicar(id, 1, "Ended");
    }
    // O primeiro foi despachado...
    snprintf(id, sizeof id, "tt9%04d", 0);
    assert(herostatus_obter(id, 1, rot, sizeof rot) == 0);
    // ...e o ultimo esta la.
    snprintf(id, sizeof id, "tt9%04d", 139);
    assert(herostatus_obter(id, 1, rot, sizeof rot) == 1);
    // Republicar um recente o manteve (o hit nao despacha).
    herostatus_publicar("tt0002", 0, "Post Production");
    assert(herostatus_obter("tt0002", 0, rot, sizeof rot) == 1);
    // A troca de idioma re-traduz na hora (o i18n e do desenho): ingles.
    // O tt0001|tv saiu no despacho do lote de cima; publica de novo.
    herostatus_publicar("tt0001", 1, "Ended");
    valor[AJ_IDIOMA] = IDIOMA_EN + 1;
    assert(herostatus_obter("tt0001", 1, rot, sizeof rot) == 1);
    assert(!strcmp(rot, "ENDED"));
    valor[AJ_IDIOMA] = IDIOMA_PT + 1;
    assert(herostatus_obter("tt0001", 1, rot, sizeof rot) == 1);
    assert(!strcmp(rot, "ENCERRADA"));
  }

  // --- O GATE: sem chave do TMDB, pedir nao faz nada -------------------------
  herostatus_pedir("tt0001", 1, 0);   // chave vazia por padrao no teste
  herostatus_pedir(NULL, 1, 0);
  herostatus_pedir("", 0, 0);

  puts("herostatus: ok");
  return 0;
}
