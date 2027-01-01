// Recibo de historico do MDBList (T136): decodeMdbHistoryReceipt do oficial
// (mdbListTrackingCodec.js), com as regras de falha fechada para IDs.
//
// O servidor responde a um /sync/watched (ou remocao) com contadores, uma
// lista not_found e os "plays" aceitos. Cada play pode vir SEM o imdb da
// obra (ids disjuntos dos que foram pedidos) — so mdblist/tmdb, por exemplo.
// Casar por qualquer id em comum aceita o recibo; quando nao ha interseccao,
// o casamento so vale se houver exatamente um candidato compativel (mesmo
// tipo e coordenadas, nenhum id divergente) — divergencia ou ambiguidade
// rejeita a resposta inteira (mdblist_invalid_response), porque gravar um
// assistido errado e pior do que pedir um snapshot novo.
//
// O nativo ainda NAO tem o subsistema de tracking do MDBList (conta,
// /sync/watched, /v2/scrobble) — so as notas em extras.c. Este modulo e o
// decodificador puro que esse caminho vai usar; os confirmados ja alimentam
// os grupos de irmaos do calendario (idirmaos, fonte "mdblist").
#ifndef NV_MDBRECIBO_H
#define NV_MDBRECIBO_H

typedef struct {
  char imdb[24];
  long tmdb, tvdb, trakt;
  char mdblist[48];
} MdbIds;

typedef struct {
  int episodio;              // 1 = episodio de serie, 0 = filme ou serie inteira
  int serie;                 // 1 = linha de SERIE INTEIRA (shows[{ids,watched_at}],
                             //     mdbMutationTarget com allowWholeSeries); so com
                             //     episodio 0. 0 = filme (array movies).
  MdbIds ids;
  int season, episode;       // -1 nos filmes
  long epTmdb, epTvdb;       // ids do episodio (fallback de casamento)
  long long watchedAtMs;     // mudanca: quando assistiu; confirmado: updated_at do recibo
} MdbAlvo;

// 1 se algum id presente nos dois e igual (mdbMatches); 0 se nao.
int mdbrecibo_casa(const MdbIds *a, const MdbIds *b);

// Instante ISO-8601 estrito do MDBList (mdbTime do web) em ms desde a epoca;
// 0 quando invalido. Regras do web: separador "T" EXIGE zona (Z ou +hh:mm),
// separador " " PROIBE zona; fracao de 1 a 9 digitos; offset no maximo 18:00.
// O mesmo parser fechado do recibo, agora publico para o sync de tracking.
long long mdbrecibo_tempo(const char *s);
// 1 se nenhum id presente nos dois diverge (mdbIdsCompatible). Conjuntos
// disjuntos sao compativeis — e esse o caso que o recibo disjunto resolve.
int mdbrecibo_compativel(const MdbIds *a, const MdbIds *b);

// Decodifica o payload JSON do /sync/watched. Devolve 0 ok (com
// `*completo`/`*precisaSnapshot` preenchidos como no oficial) ou -1 para
// mdblist_invalid_response: nao gravar nada a partir da resposta.
int mdbrecibo_decodificar(const char *json, const MdbAlvo *mudancas, int nMud,
                          int remove, MdbAlvo *out, int maxOut, int *nOut,
                          int *completo, int *precisaSnapshot);

// Registra os grupos de irmaos (forma mdbAliases: imdb puro e "imdb:tt...",
// os demais "fonte:valor") dos confirmados, so series com 2+ aliases.
void mdbrecibo_registrar_irmaos(const MdbAlvo *conf, int n);

#endif
