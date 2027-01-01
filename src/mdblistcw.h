// O leitor da fileira "Continuar assistindo" da fonte MDBList (T135/T136 —
// projectMdbTracking do web, watchProgressRepository.getRecent). O ciclo
// (mdblistciclo) ja puxa e normaliza o retrato; aqui so se projeta em cartoes:
//
//  - So as PAUSAS do /sync/playback viram cartao. As linhas de historico
//    (100%) ficam de fora: no web o que a pessoa terminou chega como
//    mdblist_history e sai do Continuar (shouldTreatAsInProgressForContinueWatching
//    derruba concluido); os seeds de episodio assistido alimentam o calendario,
//    nao esta fileira.
//  - Pausa oculta por dropped ou superada por historico mais novo ja sai no
//    mdbtrack_projetar_playback (o filtro exato do projectMdbTracking).
//  - UMA OBRA, UM CARTAO: pausas de episodios diferentes da mesma serie ficam
//    so com o carimbo mais novo (deduplicateInProgress do web: uma identidade
//    por titulo, o mais recente vence). Apos a normalizacao as linhas da
//    mesma obra compartilham o mesmo conjunto de ids.
//  - Os portoes sao os DA FILEIRA NATIVA (ajustes_cw_minimo/concluido, como
//    trakt_continuar aplica): o web mantem uma pausa de provedor acima do
//    fim (threshold infinito em watchProgress.js), mas aqui o "Concluido"
//    do usuario manda em todas as fontes da fileira — divergencia assumida,
//    igual a do Trakt.
//
// O nucleo e puro (mdblistcw_projetar) para o teste offline; o wrapper
// (mdblist_continuar) copia o retrato em vigor do ciclo e chama o nucleo.
#ifndef NV_MDBLISTCW_H
#define NV_MDBLISTCW_H

#include "catalogo.h"
#include "mdbtrack.h"

// Nucleo puro: projeta pausas em CatItems prontos para a fileira. Devolve o
// numero de cartoes; -1 sem memoria. Sai do mais novo para o mais velho
// (retomadoMs), como o web ordena por updatedAt antes de deduplicar.
int mdblistcw_projetar(const MdbTrackLinha *assistidos, int nAssistidos,
                       const MdbTrackLinha *playback, int nPlayback,
                       const MdbTrackDrop *drops, int nDrops,
                       CatItem *saida, int max);

// A fileira: 0 quando nao ha retrato valido em memoria (nunca sincronizou,
// conta trocada) ou sem memoria. Cartoes sem arte: o MDBList nao traz poster
// na pausa, e a fileira enriquece pelo caminho de sempre (como os da conta).
int mdblist_continuar(CatItem *saida, int max);

#endif
