#ifndef VERTUDO_PAG_H
#define VERTUDO_PAG_H
#ifdef NV_TPK_NUVIO_HOME
// CSS repeat(auto-fill, minmax(card, 1fr)): count full minimum-width cells
// across the available shell width, including the gap between adjacent cards.
static inline int vertudo_seeall_colunas(float largura, float cartaz,
                                        float gap, int max_colunas) {
  int n;
  if (largura <= 0 || cartaz <= 0 || max_colunas <= 0) return 1;
  n = (int)((largura + gap) / (cartaz + gap));
  return n < 1 ? 1 : n > max_colunas ? max_colunas : n;
}
// Match the official See All grid: horizontal edges and missing rows keep
// focus in place; vertical moves retain the column, clamped to a short row.
static inline int vertudo_seeall_movimento(int total, int foco, int colunas,
                                           int delta, int coluna_preferida) {
  int linha, coluna, destino, ultima_coluna;
  if (total <= 0 || colunas <= 0 || foco < 0 || foco >= total) return foco;
  linha = foco / colunas;
  coluna = foco % colunas;
  if (delta == -1) return coluna > 0 ? foco - 1 : foco;
  if (delta == 1) return coluna + 1 < colunas && foco + 1 < total ? foco + 1 : foco;
  if (delta != -2 && delta != 2) return foco;
  destino = linha + (delta < 0 ? -1 : 1);
  if (destino < 0 || destino * colunas >= total) return foco;
  coluna = coluna_preferida < 0 ? 0 : coluna_preferida;
  ultima_coluna = total - destino * colunas - 1;
  if (ultima_coluna >= colunas) ultima_coluna = colunas - 1;
  if (coluna > ultima_coluna) coluna = ultima_coluna;
  return destino * colunas + coluna;
}
#endif
// Quando a tela Ver tudo pede a proxima pagina do catalogo.
// `cronologico`: exibicao ordenada por ano (Linha do tempo, Saga, Decadas).
static inline int vertudo_quer_mais(int cronologico, int n, int foco, int max,
                                    int carregando, int fim, int erro) {
  if (carregando || fim || erro) return 0;
  // Ordenada por ano, a tela so mostra o comeco certo depois de ter tudo.
  if (cronologico) return n < max;
  return foco >= n - 12;
}
#endif
