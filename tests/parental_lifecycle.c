// Ciclo de vida do guia parental (parental_encerrar): fio JUNTAVEL em vez de
// detached, reaproveitamento do fio pronto, troca de alvo com busca em voo,
// encerrar limpa o estado e junta o fio, e pedir depois de encerrar e nulo.
// O modulo inteiro entra aqui (mesmo padrao de tests/agenda_schedule.c) para o
// teste esperar `fioVivo && fioPronto` sem dormir chutando.
#include "../src/parental.c"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

// O gancho de teste substitui a rede; estes esboços so existem para o branch
// sem gancho linkar. Nunca devem rodar.
int rede_pedir(const RedePedido *pedido, RedeResposta *resposta) {
  (void)pedido; (void)resposta;
  fprintf(stderr, "rede real alcancada no teste\n");
  abort();
}
void rede_resposta_limpar(RedeResposta *resposta) { (void)resposta; abort(); }

static const char *GUIA_A =
    "{ \"parentsGuide\": ["
    // Fora da ordem da tela de proposito: a publicacao reordena por CATS.
    "{ \"category\": \"VIOLENCE\", \"severityBreakdowns\": ["
    "  {\"severityLevel\": \"moderate\", \"voteCount\": 10},"
    "  {\"severityLevel\": \"none\", \"voteCount\": 2} ]},"
    "{ \"category\": \"SEXUAL_CONTENT\", \"severityBreakdowns\": ["
    "  {\"severityLevel\": \"severe\", \"voteCount\": 7},"
    "  {\"severityLevel\": \"none\", \"voteCount\": 1} ]},"
    // "none" vence: a categoria NAO vira linha (regra do web).
    "{ \"category\": \"FRIGHTENING_INTENSE_SCENES\", \"severityBreakdowns\": ["
    "  {\"severityLevel\": \"mild\", \"voteCount\": 3},"
    "  {\"severityLevel\": \"none\", \"voteCount\": 9} ]},"
    "{ \"category\": \"PROFANITY\", \"severityBreakdowns\": ["
    "  {\"severityLevel\": \"moderate\", \"voteCount\": 5},"
    "  {\"severityLevel\": \"none\", \"voteCount\": 1} ]},"
    // Empate: dominante descartado tambem.
    "{ \"category\": \"ALCOHOL_DRUGS\", \"severityBreakdowns\": ["
    "  {\"severityLevel\": \"mild\", \"voteCount\": 2},"
    "  {\"severityLevel\": \"none\", \"voteCount\": 2} ]}"
    "] }";

// Um corpo visivelmente diferente, para o teste provar QUAL titulo publicou.
static const char *GUIA_B =
    "{ \"parentsGuide\": ["
    "{ \"category\": \"ALCOHOL_DRUGS\", \"severityBreakdowns\": ["
    "  {\"severityLevel\": \"severe\", \"voteCount\": 9} ]}"
    "] }";

static atomic_int chamadas; // consultas que a "rede" viu
static atomic_int soltar;   // libera o corpo da busca lenta

static long idDa(const char *url) {
  const char *p = strstr(url, "titles/tt");
  return p ? strtol(p + 9, NULL, 10) : 0; // logo apos o "tt"
}

static char *baixar(const char *url, int segundos) {
  long id = idDa(url);
  (void)segundos;
  atomic_fetch_add(&chamadas, 1);
  if (id == 22222222 || id == 44444444) {
    for (int i = 0; i < 150 && !atomic_load(&soltar); i++) usleep(2000);
    if (!atomic_load(&soltar)) return NULL; // rede "lenta" desiste sem corpo
  }
  if (id == 33333333) return strdup(GUIA_B);
  return strdup(GUIA_A);
}

static int esperaN(int want, int timeout_ms) {
  for (int ms = 0; ms < timeout_ms; ms += 2) {
    if (parental_n() >= want) return 1;
    usleep(2000);
  }
  return parental_n() >= want;
}

// O fio atual terminou (fioPronto): o proximo pedir o junta e reutiliza.
static void esperaFioPronto(void) {
  for (int i = 0; i < 5000; i++) {
    pthread_mutex_lock(&trava);
    int ok = fioVivo && fioPronto;
    pthread_mutex_unlock(&trava);
    if (ok) return;
    usleep(2000);
  }
  fprintf(stderr, "fio nunca ficou pronto\n");
  exit(2);
}

int main(void) {
  int base;
  parental_rede_teste(baixar);

  // 1) Basico: ordem da tela e a de CATS (nao a da resposta), "none" e empate
  //    nao viram linha, e o par rotulo/gravidade sai do par certo.
  base = atomic_load(&chamadas);
  parental_pedir("tt11111111");
  assert(esperaN(3, 4000));
  assert(!strcmp(parental_rotulo(0), "Nudez"));
  assert(!strcmp(parental_gravidade(0), "Severo"));
  assert(!strcmp(parental_rotulo(1), "Viol\xc3\xaa" "ncia"));
  assert(!strcmp(parental_gravidade(1), "Moderado"));
  assert(!strcmp(parental_rotulo(2), "Linguagem Impr\xc3\xb3" "pria"));
  assert(!strcmp(parental_gravidade(2), "Moderado"));
  assert(atomic_load(&chamadas) == base + 1);

  // 2) Mesmo id nao refaz o pedido (publicado e em voo).
  parental_pedir("tt11111111");
  usleep(30000);
  assert(atomic_load(&chamadas) == base + 1);
  esperaFioPronto();

  // 3) Troca de alvo com busca em voo: o fio no ar descarta o corpo antigo,
  //    refaz o pedido do id novo e publica so o novo.
  base = atomic_load(&chamadas);
  atomic_store(&soltar, 0);
  parental_pedir("tt22222222");
  for (int i = 0; i < 5000 && atomic_load(&chamadas) != base + 1; i++) usleep(2000);
  assert(atomic_load(&chamadas) == base + 1);
  usleep(10000); // o fio ja esta dentro da busca lenta
  assert(parental_n() == 0);
  parental_pedir("tt22222222"); // em voo: tambem nao refaz
  assert(atomic_load(&chamadas) == base + 1);
  parental_pedir("tt33333333"); // novo alvo: fio no ar atende depois
  atomic_store(&soltar, 1);
  assert(esperaN(1, 4000));
  assert(!strcmp(parental_rotulo(0), "Drogas/\xc3\x81" "lcool"));
  assert(!strcmp(parental_gravidade(0), "Severo"));
  assert(atomic_load(&chamadas) == base + 2); // descarte + refazer do novo
  esperaFioPronto();

  // 4) Reaproveitamento: 20 ciclos seguidos, cada pedir junta o fio pronto
  //    anterior. ASan/TSan olham o resto (vazamento de fio, corrida).
  base = atomic_load(&chamadas);
  for (long k = 1; k <= 20; k++) {
    char id[16];
    snprintf(id, sizeof id, "tt%08ld", k);
    parental_pedir(id);
    esperaFioPronto();
  }
  assert(atomic_load(&chamadas) == base + 20);
  // k=20, par -> GUIA_A.
  assert(parental_n() == 3);
  assert(!strcmp(parental_rotulo(0), "Nudez"));

  // 5) Encerrar com fio em voo: junta o fio, zera as linhas e o id; a busca
  //    lenta termina sem publicar; pedir depois de encerrar e nulo.
  base = atomic_load(&chamadas);
  atomic_store(&soltar, 0);
  parental_pedir("tt44444444");
  for (int i = 0; i < 5000 && atomic_load(&chamadas) != base + 1; i++) usleep(2000);
  assert(atomic_load(&chamadas) == base + 1);
  usleep(10000);
  parental_encerrar();
  assert(parental_n() == 0);
  atomic_store(&soltar, 1);
  usleep(60000);
  assert(atomic_load(&chamadas) == base + 1); // fio morto: nada novo
  parental_pedir("tt55555555");               // depois de encerrar: nulo
  usleep(30000);
  assert(atomic_load(&chamadas) == base + 1);
  assert(parental_n() == 0);

  printf("parental lifecycle ok\n");
  return 0;
}
