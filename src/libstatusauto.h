// Automacao do estado local da biblioteca: 1,5 s depois de mudar biblioteca,
// progresso ou vistos, move os titulos salvos para Assistindo/Concluido pela
// atividade registrada. Espelho de core/library/libraryStatusAutomation.js
// (Android LibraryStatusAutomation): o disparo e ADIADO (debounce), a passada
// so SOBE estado e nunca rebaixa (libstatus_auto_mudar), cada mudanca entra
// pelo caminho duravel com dono (salvos_status_aplicar_auto_conta) e a passada
// inteira e idempotente — repetir nao muda nada.
//
// QUEM MARCA: prog_gravar_local / prog_aplicar_remoto (progresso local e puxado),
// vistoep_definir / vistoep_fonte (visto local e de fonte) e contalib_ler_vistos
// (vistos da conta). QUEM CONSOME: app_atualizar chama libstatusauto_tocar por
// quadro; a passada roda no fio principal, com as lojas do PERFIL ATIVO.
//
// A passada le o progresso e os vistos com instante (lastWatchedMs / vistoMs).
// O que nao tem instante (o historico de titulo do catalogo, o mapa de
// episodios do vistoep) nao alimenta a monotonia ainda: ver T021 em
// evidence/C02/T021.md. A projecao de "serie totalmente vista" derivada de
// episodios (watchedTitleStateRepository no web) tambem nao existe aqui; o
// marcador de raiz (linha 0/0) da conta e a fonte de fabrica.
#ifndef NV_LIBSTATUSAUTO_H
#define NV_LIBSTATUSAUTO_H

#define LIBSTATUSAUTO_DEBOUNCE_MS 1500

// Uma linha de visto com identidade e instante. O app copia para ca (a loja de
// vistos pode ser trocada por outro fio; ponteiro nenhum atravessa a passada).
typedef struct {
  char id[24];             // id base do titulo ("tt123", "kitsu:41370")
  char tipo[8];            // "movie" | "series"
  int  temporada, episodio; // 0/0 = o TITULO INTEIRO: marcador de raiz
  long long vistoMs;
} LibStatusVistoLinha;

// Fonte de vistos: copia ate `max` linhas e devolve quantas copiou. Devolver
// == max significa "pode haver mais" e a passada repete com o dobro do espaco.
// Negativo = fonte falhou; a passada segue so com o progresso.
typedef int (*LibStatusVistoFonte)(LibStatusVistoLinha *saida, int max);

// Fonte do dono do jornal: o usuario da sessao ativa, ou "" deslogado.
typedef const char *(*LibStatusDonoFonte)(void);

// Fonte da projecao de episodios (T158, watchedTitleStateRepository):
//  1 = serie completa pelos episodios principais (temporada >= 1)
//  0 = serie sabidamente incompleta (descarta marcador de raiz obsoleto)
// -1 = desconhecido (mantem fallback para marcador 0/0 da conta)
typedef int (*LibStatusSerieCompletaFonte)(const char *imdb);

// Fonte do limiar de conclusao do MDBList (S256):
//  1 = item vindo de tracking MDBList (limiar 80%)
//  0 = demais fontes (limiar padrao 90%)
typedef int (*LibStatusMdbListFonte)(const char *base);

// Entrada mudou (biblioteca, progresso ou vistos). Qualquer fio; custa uma
// trava e um carimbo de tempo.
void libstatusauto_marcar(void);

// Tick do app (app_atualizar). Passa no maximo UMA vez por chamada e so
// dispara marcas com LIBSTATUSAUTO_DEBOUNCE_MS; uma marca que chegar durante
// a passada rearma o proximo tick. Nenhuma marca se perde: a passada so
// consome a marca que leu, e marca mais nova reinicia a janela.
void libstatusauto_tocar(void);

// Ligacao das fontes (app.c, no arranque). NULL desliga a fonte: a passada
// segue so com o progresso e, sem fonte de dono, grava so local.
void libstatusauto_fontes(LibStatusVistoFonte vistos, LibStatusDonoFonte dono);

// Liga a projecao de episodios completos (vistoep_serie_completa ou teste).
// NULL desliga e mantem apenas o marcador 0/0 da conta.
void libstatusauto_fonte_serie_completa(LibStatusSerieCompletaFonte f);

// Liga a identificacao de itens rastreados pelo MDBList (S256, limiar 80%).
// NULL desliga e mantem o limiar padrao de 90%.
void libstatusauto_fonte_mdblist(LibStatusMdbListFonte f);

// Testes: congela o relogio do modulo (ms monotonicos) para o debounce ser
// deterministico. ms < 0 volta ao relogio real.
void libstatusauto_teste_relogio(long long ms);

#endif
