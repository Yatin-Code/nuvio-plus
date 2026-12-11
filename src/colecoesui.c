// Collections route, backed by the synchronized native collection snapshot.
// Visual measurements follow collectionsScreen.js and components-63.css.
//
// MANAGEMENT SLICE (checkpoint 25 + #23): the native store has no account
// write, so the supported edits are LOCAL per collection, persisted in the
// active profile: display name (colecoes.c col_nome_* / col_local_*), tile
// shape (col_forma_local_*), pin-to-top (col_local_pin_*), collection order
// (col_local_ordem_*) and delete/restore (col_local_apagar/restaurar).
// Focus follows the official focusables in DOM order: "+ New Collection"
// first (the official mount default), then each card's reorder / edit /
// delete icon buttons. OK on reorder starts the move session (Up/Down move,
// OK Done confirms, Back cancels — collectionsScreen.js); edit opens the
// local editor; delete opens the official confirm dialog. The editor keeps
// the native-only fields (Use original name, Folders) that the local store
// needs; the official editor's folder/source management stays a #25 gap.
#ifdef NV_TPK_NUVIO_HOME
#include "colecoesui.h"
#include "colecoes.h"
#include "vertudo.h"
#include "addons.h"
#include "fileiras.h"
#include "tex_cache.h"
#include "teclado.h"
#include "gfx.h"
#include "text.h"
#include "layout.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

#define C_BG .051f
#define C_CARD .133f
#define C_FOCUS .188f
#define C_SEC .702f   /* --text-secondary #b3b3b3 medido na captura */
#define LIST_TOP 216.0f
#define LIST_BOTTOM (NV_TELA_H-32.0f)   /* 5o cartao inteiro ate y1041 na captura */
#define CARD_H 146.0f
#define CARD_STEP 170.0f
static int opened, leave, focus, groups[COL_MAX], ngroups;
static int folderMode, folderFocus, folders[COL_MAX], nFolders;
static float scrollY;
static unsigned collectionRevision;
static int snapshotReady;
/* collection_ + the full 63-byte account groupId + NUL. */
#define COLECOESUI_KEY_SIZE 80
static char keys[COL_MAX][COLECOESUI_KEY_SIZE], titles[COL_MAX][128];
static char grupoIds[COL_MAX][COL_NOME_MAX];   // groupId do grupo ("" sem id)
/* Official focus starts on "+ New Collection" (collectionsScreen mount:
   focusKey || "new"); foco()==-1 while it holds. */
static int focusOnNew, iniciado;
/* Card actions in official card order: reorder, edit, delete — always-drawn
   icon buttons (components-63 .collections-action). */
enum { ACAO_REORDER = 0, ACAO_EDIT, ACAO_DELETE, ACAO_N };
static int actionSel;
/* Reorder session: Up/Down swap the moving card, OK confirms (persisted via
   col_local_ordem_definir), Back cancels restoring the saved order. */
static int reorderMode;
static char reorderChave[COLECOESUI_KEY_SIZE];
static char salvoKeys[COL_MAX][COLECOESUI_KEY_SIZE], salvoTitles[COL_MAX][128];
static char salvoGrupoIds[COL_MAX][COL_NOME_MAX];
static int salvoGroups[COL_MAX];
/* Delete confirmation dialog (NuvioDialog, collectionsScreen.confirmDelete):
   Delete (danger) first and focused, Cancel second. */
static int deleteMode, deleteFocus;
static char deleteChave[COL_NOME_MAX], deleteTitulo[128];
/* Collection editor (#25, collectionEditorScreen.js renderMainEditor).
   `editorKey` is the collection groupId, the same identity the store uses, so
   a sync that rebuilds the snapshot keeps the edit on the same collection.
   The editor edits a DRAFT (title, backdrop, pin, focus glow, view mode,
   show-all tab, tile-shape override, folders list); nothing reaches the
   store until Save, and leaving dirty opens the official unsaved dialog.
   Focus follows the official focusables in DOM order: Row Title, Backdrop
   Image, Pin Above Catalogs, Focus Glow, View Mode, Show "All" Tab (Tabs
   only), then the native Tile Shape / Use-original-name rows, then each
   folder card's reorder/edit/delete icons, Add Folder, Save, Back.
   editorFocus is the sequential index into that dynamic list. */
static int editorMode, editorFocus, editorForma, editorPin, editorNovo;
static char editorKey[COL_NOME_MAX], editorBuf[COL_NOME_MAX];
static char editorBackdrop[512];
static int editorGlow, editorView, editorShowAll, editorUsarOriginal;
static char editorTituloOriginal[128];
static float editorScroll;
enum { EDK_TITULO = 0, EDK_BACKDROP, EDK_PIN, EDK_GLOW, EDK_VIEW, EDK_SHOWALL,
       EDK_FORMA, EDK_ORIGINAL, EDK_REORDER, EDK_EDIT, EDK_DELETE,
       EDK_ADD, EDK_SAVE, EDK_BACK, EDK_N };
/* Draft folder (#25 folder editor): the FULL official folder draft
   (createEmptyFolderDraft): title, cover (image URL or emoji), focus GIF
   (+enabled flag), hero backdrop/video, title logo, tile shape, hide-title
   and the source list. `fonteIdx` is the snapshot origin (-1 for a folder
   created in this editor session); `adicionada` marks those new folders and
   `editada` marks an existing one whose draft differs from the snapshot, so
   Save can route each folder to adicionar/substituir/nada. `fontes` is a
   heap block of COL_SOURCE_MAX entries owned by the entry. */
#define ED_PASTAS_MAX 256
typedef struct {
  char id[96], titulo[128];
  int fonteIdx, adicionada, editada;
  char cover[512], hero[512], logo[512], focusGif[512], coverEmoji[32];
  char heroVideo[512], groupBackdrop[512];
  int focusGifOn, hideTitle, forma;
  ColSource *fontes;
  int nFontes;
  unsigned hashBase;
} EdPasta;
static unsigned edp_hash(const EdPasta *e);
static void edp_liberar(EdPasta *e);
static void edp_clonar(EdPasta *d, const EdPasta *o);
static void edp_de_snapshot(EdPasta *e, const ColFolder *f, int fonteIdx);
static EdPasta editorPastas[ED_PASTAS_MAX], editorPastasSalvo[ED_PASTAS_MAX];
static char editorPastasOrig[ED_PASTAS_MAX][96];
static int editorNPastas, editorNPastasOrig, editorReordena = -1, editorNPastasReord;
static unsigned editorHashInicial;
static int editorCampo;   /* teclado: 0 titulo, 1 backdrop */
/* Editor dialogs: 1 unsaved changes, 2 delete folder (NuvioDialog). */
enum { EDLG_NENHUM = 0, EDLG_SALVAR, EDLG_APAGAR_PASTA };
static int editorDlg, editorDlgFoco, editorDlgPasta;
static int pickMode, pickFocus, pickList[COL_MAX], nPick;
static float pickScroll;
/* Sub-editor de pasta (#25): vista separada DENTRO do editor da colecao
   (renderFolderEditor + pickers oficiais). edSubVista: 0 principal,
   1 pasta, 2 catalogos, 3 genero, 4 emoji, 5 TMDB, 6 Trakt. O draft em
   edicao vive em edPastaEd (copia); so o Save da pasta o devolve ao draft
   da colecao, e so o Save da colecao grava no store — igual ao oficial. */
enum { EDV_PRINCIPAL = 0, EDV_PASTA, EDV_CATALOGO, EDV_GENERO, EDV_EMOJI, EDV_TMDB, EDV_TRAKT };
enum { EDLG_SALVAR_PASTA = 3, EDLG_APAGAR_PASTA_ED = 4 };
static int edSubVista, edPastaIdx = -1, edPastaNova, edPastaFoco;
static float edPastaScroll;
static EdPasta edPastaEd;
static unsigned edPastaHashIni;
static int edSrcReordena = -1, edSrcEditIdx = -1;
static ColSource edSrcSalvo[COL_SOURCE_MAX];
static int edSrcNReord;
static int edSrcPodeEdit[COL_SOURCE_MAX];
static int edTecladoRetorno;
int colecoesui_editor_subvista(void);
int colecoesui_editor_pasta_foco(void);
int colecoesui_editor_pasta_fontes(void);
int colecoesui_editor_foco(void) { return editorFocus; }
int colecoesui_editor_dialogo(void) { return editorDlg; }
int colecoesui_editor_pastas(void) { return editorNPastas; }
static const char *VIEW_NOMES[3] = { "Tabs", "Rows", "Follow Layout" };
/* Ordem oficial do seletor de formato (Poster/Wide/Square); Left/Right e o
   OK sobre o campo ciclam nela. */
static const int FORMA_ORDEM[3] = { COL_FORMA_POSTER, COL_FORMA_PAISAGEM, COL_FORMA_QUADRADO };
static const char *formaNomeEditor(int f) {
  return f == COL_FORMA_POSTER ? "Poster" : f == COL_FORMA_QUADRADO ? "Square" : "Wide";
}
static void cicloFormaEditor(int delta) {
  int i;
  for (i = 0; i < 3; i++) if (FORMA_ORDEM[i] == editorForma) break;
  if (i == 3) i = 1;
  i = (i + delta + 3) % 3;
  editorForma = FORMA_ORDEM[i];
}
static void keepVisible(int row, int n);
static void traco(float x0, float y0, float x1, float y1, float esp, float r, float g, float b);
static void botaoAcao(float bx, float by, int qual, int focado);

/* Persisted-order key of a group: its groupId, or the screen key for a
   snapshot folder without one. */
static const char *chavePersist(int i) {
  return grupoIds[i][0] ? grupoIds[i] : keys[i];
}
static void build(void) {
  char focusedKey[COLECOESUI_KEY_SIZE] = "";
  unsigned revision = col_revisao();
  int i, n, changed;
  if (snapshotReady && revision == collectionRevision) return;
  changed = snapshotReady;
  n = col_n();
  if (ngroups && focus < ngroups)
    snprintf(focusedKey, sizeof focusedKey, "%s", keys[focus]);
  /* The picker stores snapshot indices. Close it if a sync changes that
     snapshot so OK cannot silently open a different folder. */
  if (changed && folderMode) { folderMode = 0; folderFocus = 0; }
  if (changed && reorderMode) reorderMode = 0;   // a sessao nao sobrevive a um snapshot novo
  if (changed && deleteMode) deleteMode = 0;
  ngroups = 0;
  for (i = 0; i < n && ngroups < COL_MAX; i++) {
    const ColFolder *f = col_folder(i); char key[COLECOESUI_KEY_SIZE]; int j;
    if (!f) continue;
    col_chave_pasta(f, key, sizeof key);
    for (j = 0; j < ngroups; j++) if (!strcmp(keys[j], key)) break;
    if (j == ngroups) {
      snprintf(keys[j], sizeof keys[j], "%s", key);
      snprintf(titles[j], sizeof titles[j], "%s", f->group[0] ? f->group : f->groupId[0] ? f->groupId : "Collection");
      snprintf(grupoIds[j], sizeof grupoIds[j], "%s", f->groupId);
      groups[j] = i; ngroups++;
    }
  }
  /* Colecoes locais vazias (criadas por "+ New Collection", ainda sem
     pasta) nao estao no snapshot: entram no fim com 0 pastas, salvo se um
     grupo do snapshot ja carrega o mesmo groupId. */
  { int ln = col_local_n(), li;
    for (li = 0; li < ln && ngroups < COL_MAX; li++) {
      char gid[COL_NOME_MAX] = "", tit[128] = "", chave[COLECOESUI_KEY_SIZE];
      const char *g = col_local_id(li), *t = col_local_titulo(li);
      int j;
      if (!g || !g[0]) continue;
      snprintf(gid, sizeof gid, "%s", g);
      if (t) snprintf(tit, sizeof tit, "%s", t);
      if (col_local_apagado(gid)) continue;
      snprintf(chave, sizeof chave, "collection_%s", gid);
      for (j = 0; j < ngroups; j++)
        if (!strcmp(grupoIds[j], gid) || !strcmp(keys[j], chave)) break;
      if (j < ngroups) continue;
      snprintf(keys[ngroups], sizeof keys[ngroups], "%s", chave);
      snprintf(titles[ngroups], sizeof titles[ngroups], "%s", tit[0] ? tit : gid);
      snprintf(grupoIds[ngroups], sizeof grupoIds[ngroups], "%s", gid);
      groups[ngroups] = -1; ngroups++;
    }
  }
  /* Pinned collections first (local pin flag), stable within each part. The
     focused-key restore below runs after this, so focus follows its card. */
  if (ngroups > 1) {
    int *ordem = malloc(sizeof(int) * (size_t)ngroups);
    char (*tempKeys)[COLECOESUI_KEY_SIZE] = malloc(sizeof keys[0] * (size_t)ngroups);
    char (*tempTitles)[128] = malloc(sizeof titles[0] * (size_t)ngroups);
    char (*tempIds)[COL_NOME_MAX] = malloc(sizeof grupoIds[0] * (size_t)ngroups);
    int *tempGroups = malloc(sizeof groups[0] * (size_t)ngroups);
    if (ordem && tempKeys && tempTitles && tempIds && tempGroups) {
      int m = 0, pass, j;
      for (pass = 0; pass < 2; pass++)
        for (i = 0; i < ngroups; i++) {
          int pin = grupoIds[i][0] && col_local_pin(grupoIds[i]);
          if (pin == (pass == 0)) ordem[m++] = i;
        }
      /* Ordem local gravada pelo reorder (#23), estavel dentro de cada parte. */
      for (j = 1; j < m; j++) {
        int v = ordem[j], b = j, pv = col_local_ordem_pos(chavePersist(v));
        while (b > 0 && col_local_ordem_pos(chavePersist(ordem[b - 1])) > pv) {
          ordem[b] = ordem[b - 1]; b--;
        }
        ordem[b] = v;
      }
      for (j = 0; j < m; j++) {
        memcpy(tempKeys[j], keys[ordem[j]], sizeof keys[0]);
        memcpy(tempTitles[j], titles[ordem[j]], sizeof titles[0]);
        memcpy(tempIds[j], grupoIds[ordem[j]], sizeof grupoIds[0]);
        tempGroups[j] = groups[ordem[j]];
      }
      memcpy(keys, tempKeys, sizeof keys[0] * (size_t)ngroups);
      memcpy(titles, tempTitles, sizeof titles[0] * (size_t)ngroups);
      memcpy(grupoIds, tempIds, sizeof grupoIds[0] * (size_t)ngroups);
      memcpy(groups, tempGroups, sizeof groups[0] * (size_t)ngroups);
    }
    free(ordem); free(tempKeys); free(tempTitles); free(tempIds); free(tempGroups);
  }
  if (focusedKey[0] && !focusOnNew) {
    for (i = 0; i < ngroups; i++) if (!strcmp(keys[i], focusedKey)) { focus = i; break; }
  }
  if (ngroups && focus >= ngroups) focus = ngroups - 1;
  collectionRevision = revision;
  snapshotReady = 1;
}

int colecoesui_iniciar(void) {
  opened=1; leave=0; folderMode=0; folderFocus=0;
  editorMode=0; editorFocus=0; editorNovo=0; editorDlg=EDLG_NENHUM; pickMode=0; editorReordena=-1; actionSel=ACAO_REORDER;
  reorderMode=0; deleteMode=0;
  /* A tela oficial e singleton: mount mantem o focusKey entre visitas
     (this.focusKey || "new"); so a primeira montagem cai no New. */
  if (!iniciado) { focusOnNew = 1; iniciado = 1; }
  build();
  if (!focusOnNew) keepVisible(focus,ngroups);
  return 1;
}
int colecoesui_quer_sair(void) { return leave; }
int colecoesui_grupos_n(void) { build(); return ngroups; }
int colecoesui_foco(void) { return focusOnNew ? -1 : focus; }
int colecoesui_foco_novo(void) { return focusOnNew; }
int colecoesui_reordenando(void) { return reorderMode; }
int colecoesui_apagando(void) { return deleteMode; }
int colecoesui_modo_pastas(void) { return folderMode; }
int colecoesui_pastas_n(void) { return nFolders; }
int colecoesui_foco_pasta(void) { return folderFocus; }
int colecoesui_editando(void) { return editorMode; }
int colecoesui_acao(void) { return actionSel; }
float colecoesui_scroll(void) { return scrollY; }
static void keepVisible(int row, int n) {
  float y=LIST_TOP+row*CARD_STEP-scrollY;
  if(y<LIST_TOP) scrollY=LIST_TOP+row*CARD_STEP-LIST_TOP;
  else if(y+CARD_H>LIST_BOTTOM) scrollY=LIST_TOP+row*CARD_STEP+CARD_H-LIST_BOTTOM;
  if(scrollY<0) scrollY=0;
  { float max=LIST_TOP+(n>0?n-1:0)*CARD_STEP+CARD_H-LIST_BOTTOM; if(max<0)max=0; if(scrollY>max) scrollY=max; }
}
/* groupId of the focused collection, or "" for a snapshot folder without one
   (the account editor always sends an id; a package row without one keeps
   its icons but its actions no-op, because a local name keyed by the title
   would move with the edit). */
static const char *grupoIdFoco(void) {
  if (focus < 0 || focus >= ngroups) return "";
  return grupoIds[focus];
}
#define ED_TOPO 208.0f
#define ED_LINHA_H 120.0f
#define ED_LINHA_PITCH 136.0f
#define ED_CARD_H 100.0f
#define ED_CARD_PITCH 116.0f
static int ed_tem_original(void) {
  return !editorNovo && editorKey[0] && col_nome_tem(editorKey);
}
static int ed_base_pastas(void) {
  return 5 + (editorView == 0) + 1 + (ed_tem_original() ? 1 : 0);
}
static int ed_total(void) { return ed_base_pastas() + editorNPastas * 3 + 3; }
static int ed_resolve(int idx, int *pasta) {
  int seq[8], ns = 0, base, rel;
  if (pasta) *pasta = -1;
  seq[ns++] = EDK_TITULO; seq[ns++] = EDK_BACKDROP; seq[ns++] = EDK_PIN;
  seq[ns++] = EDK_GLOW; seq[ns++] = EDK_VIEW;
  if (editorView == 0) seq[ns++] = EDK_SHOWALL;
  seq[ns++] = EDK_FORMA;
  if (ed_tem_original()) seq[ns++] = EDK_ORIGINAL;
  if (idx < ns) return seq[idx];
  base = ns;
  if (idx < base + editorNPastas * 3) {
    rel = idx - base;
    if (pasta) *pasta = rel / 3;
    return rel % 3 == 0 ? EDK_REORDER : rel % 3 == 1 ? EDK_EDIT : EDK_DELETE;
  }
  rel = idx - base - editorNPastas * 3;
  return rel == 0 ? EDK_ADD : rel == 1 ? EDK_SAVE : EDK_BACK;
}
static int ed_texto_tem(const char *s) {
  if (!s) return 0;
  while (*s) { if (*s != ' ' && *s != '\t') return 1; s++; }
  return 0;
}
static int ed_pode_salvar(void) {
  return ed_texto_tem(editorBuf) && editorNPastas > 0;
}
int colecoesui_editor_salvavel(void) { return ed_pode_salvar(); }
int colecoesui_editor_subvista(void) { return edSubVista; }
int colecoesui_editor_pasta_foco(void) { return edPastaFoco; }
int colecoesui_editor_pasta_fontes(void) { return edSubVista ? edPastaEd.nFontes : 0; }
static unsigned ed_hash(void) {
  unsigned h = 2166136261u;
  const char *partes[4];
  int nums[8], i;
  char idbuf[8];
  partes[0] = editorBuf; partes[1] = editorBackdrop;
  partes[2] = editorTituloOriginal; partes[3] = editorUsarOriginal ? "1" : "0";
  for (i = 0; i < 4; i++) { const char *p = partes[i]; while (*p) { h ^= (unsigned char)*p++; h *= 16777619u; } h ^= 0xffu; h *= 16777619u; }
  nums[0] = editorPin; nums[1] = editorGlow; nums[2] = editorView;
  nums[3] = editorShowAll; nums[4] = editorForma; nums[5] = editorNPastas;
  nums[6] = editorNovo; nums[7] = 0;
  for (i = 0; i < 8; i++) { snprintf(idbuf, sizeof idbuf, "%d", nums[i]); { const char *p = idbuf; while (*p) { h ^= (unsigned char)*p++; h *= 16777619u; } h ^= 0xf0u; h *= 16777619u; } }
  for (i = 0; i < editorNPastas; i++) {
    unsigned ph = edp_hash(&editorPastas[i]);
    h ^= ph + (unsigned)(editorPastas[i].adicionada ? 0x51u : 0x61u); h *= 16777619u;
  }
  return h;
}
static int ed_sujo(void) { return ed_hash() != editorHashInicial; }
static float ed_top(int idx) {
  int base = ed_base_pastas();
  float cab;
  if (idx < base) return ED_TOPO + idx * ED_LINHA_PITCH;
  cab = ED_TOPO + base * ED_LINHA_PITCH + 16 + 34 + 16;
  if (idx < base + editorNPastas * 3)
    return cab + ((idx - base) / 3) * ED_CARD_PITCH;
  return cab + editorNPastas * ED_CARD_PITCH +
         (idx - base - editorNPastas * 3) * ED_LINHA_PITCH;
}
static void ed_garantir_visivel(void) {
  float t = ed_top(editorFocus), visTop = ED_TOPO, visBot = NV_TELA_H;
  if (t - editorScroll < visTop) editorScroll = t - visTop;
  else if (t + ED_LINHA_H - editorScroll > visBot) editorScroll = t + ED_LINHA_H - visBot;
  if (editorScroll < 0) editorScroll = 0;
}
static void ed_fechar(void) {
  editorMode = 0; editorNovo = 0; editorFocus = 0; editorDlg = EDLG_NENHUM;
  editorDlgFoco = 0; pickMode = 0; pickFocus = 0; editorReordena = -1;
  editorScroll = 0; pickScroll = 0;
  edSubVista = EDV_PRINCIPAL; edPastaIdx = -1; edPastaFoco = 0; edPastaScroll = 0;
  edSrcReordena = -1; edSrcEditIdx = -1;
  edp_liberar(&edPastaEd);
}
static void edp_liberar(EdPasta *e) {
  if (e && e->fontes) { free(e->fontes); e->fontes = NULL; }
}
static void edp_limpar_tudo(void) {
  int i;
  for (i = 0; i < editorNPastas; i++) edp_liberar(&editorPastas[i]);
  memset(editorPastas, 0, sizeof editorPastas);
  memset(editorPastasSalvo, 0, sizeof editorPastasSalvo);
  editorNPastas = 0; editorNPastasOrig = 0; editorReordena = -1;
}
static unsigned edp_hash_str(unsigned h, const char *p) {
  if (!p) return h;
  while (*p) { h ^= (unsigned char)*p++; h *= 16777619u; }
  return h * 16777619u;
}
static unsigned edp_hash(const EdPasta *e) {
  unsigned h = 2166136261u;
  int i;
  char num[24];
  h = edp_hash_str(h, e->id); h = edp_hash_str(h, e->titulo);
  h = edp_hash_str(h, e->cover); h = edp_hash_str(h, e->hero);
  h = edp_hash_str(h, e->logo); h = edp_hash_str(h, e->focusGif);
  h = edp_hash_str(h, e->coverEmoji); h = edp_hash_str(h, e->heroVideo);
  snprintf(num, sizeof num, "%d/%d/%d/%d", e->focusGifOn, e->hideTitle, e->forma, e->nFontes);
  h = edp_hash_str(h, num);
  for (i = 0; i < e->nFontes && e->fontes; i++) {
    const ColSource *a = &e->fontes[i];
    h = edp_hash_str(h, a->title); h = edp_hash_str(h, a->base);
    h = edp_hash_str(h, a->type); h = edp_hash_str(h, a->catId);
    h = edp_hash_str(h, a->genre); h = edp_hash_str(h, a->addonId);
    h = edp_hash_str(h, a->prov); h = edp_hash_str(h, a->tmdbTipo);
    h = edp_hash_str(h, a->midia); h = edp_hash_str(h, a->ordenar);
    h = edp_hash_str(h, a->ordem); h = edp_hash_str(h, a->filtros);
    snprintf(num, sizeof num, "%ld/%ld", a->tmdbId, a->traktLista);
    h = edp_hash_str(h, num);
  }
  return h;
}
static void edp_clonar(EdPasta *d, const EdPasta *o) {
  edp_liberar(d);
  *d = *o;
  d->fontes = NULL;
  if (o->fontes) {
    d->fontes = calloc((size_t)COL_SOURCE_MAX, sizeof(ColSource));
    if (d->fontes) memcpy(d->fontes, o->fontes, sizeof(ColSource) * (size_t)COL_SOURCE_MAX);
  }
}
static void edp_de_snapshot(EdPasta *e, const ColFolder *f, int fonteIdx) {
  int n;
  memset(e, 0, sizeof *e);
  snprintf(e->id, sizeof e->id, "%s", f->id);
  snprintf(e->titulo, sizeof e->titulo, "%s", f->title);
  e->fonteIdx = fonteIdx;
  snprintf(e->cover, sizeof e->cover, "%s", f->cover);
  snprintf(e->hero, sizeof e->hero, "%s", f->hero);
  snprintf(e->logo, sizeof e->logo, "%s", f->logo);
  snprintf(e->focusGif, sizeof e->focusGif, "%s", f->focusGif);
  snprintf(e->coverEmoji, sizeof e->coverEmoji, "%s", f->coverEmoji);
  snprintf(e->heroVideo, sizeof e->heroVideo, "%s", f->heroVideo);
  snprintf(e->groupBackdrop, sizeof e->groupBackdrop, "%s", f->groupBackdrop);
  e->focusGifOn = f->focusGifOn; e->hideTitle = f->hideTitle; e->forma = f->forma;
  e->fontes = calloc((size_t)COL_SOURCE_MAX, sizeof(ColSource));
  n = f->nSources < 0 ? 0 : f->nSources > COL_SOURCE_MAX ? COL_SOURCE_MAX : f->nSources;
  if (e->fontes && f->sources && n > 0)
    memcpy(e->fontes, f->sources, sizeof(ColSource) * (size_t)n);
  e->nFontes = n;
  e->hashBase = edp_hash(e);
}
/* EdPasta -> ColFolder pronto para o store (fontes copiadas para `buf`). */
static void edp_para_colfolder(const EdPasta *e, ColFolder *out, ColSource *buf) {
  memset(out, 0, sizeof *out);
  snprintf(out->id, sizeof out->id, "%s", e->id);
  snprintf(out->title, sizeof out->title, "%s", e->titulo);
  snprintf(out->group, sizeof out->group, "%s", editorBuf);
  snprintf(out->groupId, sizeof out->groupId, "%s", editorKey);
  snprintf(out->cover, sizeof out->cover, "%s", e->cover);
  snprintf(out->hero, sizeof out->hero, "%s", e->hero);
  snprintf(out->logo, sizeof out->logo, "%s", e->logo);
  snprintf(out->focusGif, sizeof out->focusGif, "%s", e->focusGif);
  snprintf(out->coverEmoji, sizeof out->coverEmoji, "%s", e->coverEmoji);
  snprintf(out->heroVideo, sizeof out->heroVideo, "%s", e->heroVideo);
  snprintf(out->groupBackdrop, sizeof out->groupBackdrop, "%s", e->groupBackdrop);
  out->focusGifOn = e->focusGifOn; out->hideTitle = e->hideTitle; out->forma = e->forma;
  out->nSources = e->nFontes;
  out->sources = buf;
  if (buf && e->fontes)
    memcpy(buf, e->fontes, sizeof(ColSource) * (size_t)(e->nFontes > 0 ? e->nFontes : 0));
}
static void ed_preencher_pastas(int grupo) {
  static int ix[COL_MAX];
  int n = grupo >= 0 ? col_grupo_chave(keys[grupo], ix, COL_MAX) : 0, i;
  edp_limpar_tudo();
  for (i = 0; i < n && editorNPastas < ED_PASTAS_MAX; i++) {
    const ColFolder *f = col_folder(ix[i]);
    if (!f) continue;
    edp_de_snapshot(&editorPastas[editorNPastas++], f, ix[i]);
  }
  editorNPastasOrig = editorNPastas;
  for (i = 0; i < editorNPastasOrig; i++)
    snprintf(editorPastasOrig[i], sizeof editorPastasOrig[i], "%s", editorPastas[i].id);
}
static void abrirEditor(void) {
  const char *chave = grupoIdFoco();
  int i;
  if (!chave[0]) return;
  build();   // current titles[] after any sync
  if (focus < 0 || focus >= ngroups) return;
  snprintf(editorKey, sizeof editorKey, "%s", grupoIds[focus]);
  if (!editorKey[0]) return;
  snprintf(editorBuf, sizeof editorBuf, "%s", titles[focus]);
  editorForma = col_forma_local(editorKey);
  if (editorForma < 0) editorForma = col_grupo_forma_chave(keys[focus]);
  editorPin = col_local_pin(editorKey);
  ed_preencher_pastas(focus);
  editorTituloOriginal[0] = 0;
  for (i = 0; i < editorNPastas; i++) {
    const ColFolder *f = col_folder(editorPastas[i].fonteIdx);
    if (f) {
      snprintf(editorTituloOriginal, sizeof editorTituloOriginal, "%s", f->group[0] ? f->group : titles[focus]);
      break;
    }
  }
  if (!editorTituloOriginal[0]) snprintf(editorTituloOriginal, sizeof editorTituloOriginal, "%s", titles[focus]);
  editorGlow = 1; editorView = 0; editorShowAll = 1; editorBackdrop[0] = 0;
  if (!col_local_disp(editorKey, editorBackdrop, sizeof editorBackdrop, &editorGlow, &editorView, &editorShowAll)) {
    for (i = 0; i < editorNPastas; i++) {
      const ColFolder *f = col_folder(editorPastas[i].fonteIdx);
      if (f && f->groupBackdrop[0]) { snprintf(editorBackdrop, sizeof editorBackdrop, "%s", f->groupBackdrop); break; }
    }
  }
  editorUsarOriginal = 0;
  editorNovo = 0;
  editorFocus = 0;
  editorScroll = 0; editorDlg = EDLG_NENHUM; pickMode = 0; editorReordena = -1;
  editorHashInicial = ed_hash();
  editorMode = 1;
}
/* "+ New Collection": the official route opens the editor for a null id.
   The local store creates the record on Save (col_local_criar); the empty
   collection then lists with 0 folders until it gains one (#25 editor). */
static void abrirEditorNovo(void) {
  static unsigned seq;
  int k;
  for (k = 0; k < 1000; k++) {
    snprintf(editorKey, sizeof editorKey, "local%lu-%u",
             (unsigned long)SDL_GetTicks(), ++seq);
    if (!col_local_tem(editorKey) && !col_local_apagado(editorKey)) break;
  }
  if (k == 1000) return;
  editorBuf[0] = 0;
  editorBackdrop[0] = 0;
  editorForma = COL_FORMA_POSTER;
  editorPin = 0; editorGlow = 1; editorView = 0; editorShowAll = 1;
  editorUsarOriginal = 0; editorTituloOriginal[0] = 0;
  edp_limpar_tudo();
  editorNovo = 1;
  editorFocus = 0;
  editorScroll = 0; editorDlg = EDLG_NENHUM; pickMode = 0; editorReordena = -1;
  editorHashInicial = ed_hash();
  editorMode = 1;
}
static void abrirDialogoApagar(void) {
  const char *chave = grupoIdFoco();
  if (!chave[0] || focus < 0 || focus >= ngroups) return;
  snprintf(deleteChave, sizeof deleteChave, "%s", chave);
  snprintf(deleteTitulo, sizeof deleteTitulo, "%s", titles[focus]);
  deleteFocus = 0;   // Delete primeiro e focado (initialFocusIndex padrao)
  deleteMode = 1;
}
/* Reorder session (collectionsScreen.startReorder/moveCollection): swaps
   entries in place; confirm persists the order, cancel restores it. */
static void trocaGrupo(int a, int b) {
  char tKey[COLECOESUI_KEY_SIZE], tTit[128], tId[COL_NOME_MAX]; int tGr;
  memcpy(tKey, keys[a], sizeof tKey); memcpy(keys[a], keys[b], sizeof tKey); memcpy(keys[b], tKey, sizeof tKey);
  memcpy(tTit, titles[a], sizeof tTit); memcpy(titles[a], titles[b], sizeof tTit); memcpy(titles[b], tTit, sizeof tTit);
  memcpy(tId, grupoIds[a], sizeof tId); memcpy(grupoIds[a], grupoIds[b], sizeof tId); memcpy(grupoIds[b], tId, sizeof tId);
  tGr = groups[a]; groups[a] = groups[b]; groups[b] = tGr;
}
static void iniciarReorder(void) {
  if (focusOnNew || focus < 0 || focus >= ngroups) return;
  memcpy(salvoKeys, keys, sizeof keys);
  memcpy(salvoTitles, titles, sizeof titles);
  memcpy(salvoGrupoIds, grupoIds, sizeof grupoIds);
  memcpy(salvoGroups, groups, sizeof groups);
  snprintf(reorderChave, sizeof reorderChave, "%s", keys[focus]);
  actionSel = ACAO_REORDER;
  reorderMode = 1;
}
static void moverReorder(int delta) {
  int i, j;
  for (i = 0; i < ngroups; i++) if (!strcmp(keys[i], reorderChave)) break;
  j = i + delta;
  if (i >= ngroups || j < 0 || j >= ngroups) return;
  trocaGrupo(i, j);
  focus = j;
  keepVisible(focus, ngroups);
}
static void cancelarReorder(void) {
  int i;
  memcpy(keys, salvoKeys, sizeof keys);
  memcpy(titles, salvoTitles, sizeof titles);
  memcpy(grupoIds, salvoGrupoIds, sizeof grupoIds);
  memcpy(groups, salvoGroups, sizeof groups);
  reorderMode = 0;
  for (i = 0; i < ngroups; i++) if (!strcmp(keys[i], reorderChave)) { focus = i; break; }
}
static void confirmarReorder(void) {
  const char *chaves[COL_MAX];
  int i;
  for (i = 0; i < ngroups; i++) chaves[i] = chavePersist(i);
  reorderMode = 0;
  col_local_ordem_definir(chaves, ngroups);   // revisao++ -> build() reaplica
}
/* ================= Sub-editor de pasta (#25) =================
   Porta de renderFolderEditor + pickers de collectionEditorScreen.js para
   o grid de foco sequencial nativo. O draft da pasta vive em edPastaEd;
   Save da pasta devolve ao draft da colecao, Back sujo abre o dialogo
   oficial da pasta, e Back limpo volta ao Add Folder / cartao editado. */
static void abrirTecladoCampo(int campo);
static int edf_resolve(int idx, int *src, int *act);
static int edf_idx_de(int kind, int src, int act);
static void edf_garantir_visivel(void);
enum { EDF_TITULO = 0, EDF_COVER_MODO, EDF_EMOJI_PICK, EDF_COVER_URL,
       EDF_FOCUS_GIF, EDF_FOCUS_GIF_ON, EDF_HERO_URL, EDF_HERO_VIDEO,
       EDF_LOGO_URL, EDF_TILE_SHAPE, EDF_HIDE_TITLE,
       EDF_SRC_EDIT, EDF_SRC_REORDER, EDF_SRC_REMOVE,
       EDF_ADD_CATALOG, EDF_ADD_TMDB, EDF_ADD_TRAKT,
       EDF_SAVE, EDF_DELETE, EDF_BACK, EDF_N };
static const char *EMOJI_OPCOES[36] = {
  "🎬","🎥","🍿","⭐","🔥","💥","🦸","🧙","👻","🚀","🌌","🧛",
  "❤️","😱","😂","🎭","🎵","🕵️","🐉","⚔️","🏆","🎄","👨‍👩‍👧","🌍",
  "🕒","📺","📼","🎞️","🏰","🧪","🔍","💎","🚗","⚽","🎮","🍕"
};
static const int FORMA_PASTA_ORDEM[3] = { COL_FORMA_QUADRADO, COL_FORMA_POSTER, COL_FORMA_PAISAGEM };
static int edf_cover_modo(const EdPasta *e) {
  return e->coverEmoji[0] ? 1 : e->cover[0] ? 2 : 0;
}
static const char *edf_cover_modo_rotulo(int m) {
  return m == 1 ? "Emoji" : m == 2 ? "Image URL" : "None";
}
static unsigned edf_hash_atual(void) { return edp_hash(&edPastaEd); }
static int edf_sujo(void) { return edf_hash_atual() != edPastaHashIni; }
/* Opcoes de genero derivadas do snapshot da conta (mesmo catalogo com
   genero gravado em alguma pasta). O manifesto nao expoe os extras de
   genero por uma API nativa — lacuna registrada para o Forge. */
static int ed_genero_opcoes(const ColSource *s, char opts[][96], int max) {
  int n = 0, i, j;
  if (!s || s->prov[0]) return 0;
  for (i = 0; i < col_n(); i++) {
    const ColFolder *f = col_folder(i);
    if (!f || !f->sources) continue;
    for (j = 0; j < f->nSources && j < COL_SOURCE_MAX; j++) {
      const ColSource *a = &f->sources[j];
      int k, dup = 0;
      if (a->prov[0] || !a->genre[0]) continue;
      if (strcmp(a->addonId, s->addonId) || strcmp(a->type, s->type) || strcmp(a->catId, s->catId)) continue;
      for (k = 0; k < n; k++) if (!strcmp(opts[k], a->genre)) { dup = 1; break; }
      if (!dup && n < max) snprintf(opts[n++], 96, "%s", a->genre);
    }
  }
  if (s->genre[0]) {
    int k, dup = 0;
    for (k = 0; k < n; k++) if (!strcmp(opts[k], s->genre)) dup = 1;
    if (!dup && n < max) snprintf(opts[n++], 96, "%s", s->genre);
  }
  return n;
}
static int edf_src_editavel(const ColSource *s) {
  char opts[4][96];
  if (!s) return 0;
  if (s->prov[0]) return 1;
  return ed_genero_opcoes(s, opts, 4) > 0;
}
static void edf_recalc_flags(void) {
  int i;
  for (i = 0; i < COL_SOURCE_MAX; i++) edSrcPodeEdit[i] = 0;
  if (!edPastaEd.fontes) return;
  for (i = 0; i < edPastaEd.nFontes; i++) edSrcPodeEdit[i] = edf_src_editavel(&edPastaEd.fontes[i]);
}
static int ed_src_identica(const ColSource *a, const ColSource *b) {
  return !strcmp(a->title, b->title) && !strcmp(a->base, b->base) &&
         !strcmp(a->type, b->type) && !strcmp(a->catId, b->catId) &&
         !strcmp(a->genre, b->genre) && !strcmp(a->addonId, b->addonId) &&
         !strcmp(a->prov, b->prov) && !strcmp(a->tmdbTipo, b->tmdbTipo) &&
         a->tmdbId == b->tmdbId && !strcmp(a->midia, b->midia) &&
         !strcmp(a->ordenar, b->ordenar) && !strcmp(a->ordem, b->ordem) &&
         a->traktLista == b->traktLista && !strcmp(a->filtros, b->filtros);
}
static int ed_src_mesma_identidade(const ColSource *a, const ColSource *b) {
  int ta = !strcmp(a->prov, "tmdb"), tb = !strcmp(b->prov, "tmdb");
  int ra = !strcmp(a->prov, "trakt"), rb = !strcmp(b->prov, "trakt");
  if (ta || tb) return ta && tb && !strcmp(a->tmdbTipo, b->tmdbTipo) && a->tmdbId == b->tmdbId;
  if (ra || rb) return ra && rb && a->traktLista == b->traktLista;
  return !strcmp(a->addonId, b->addonId) && !strcmp(a->type, b->type) && !strcmp(a->catId, b->catId);
}
static int edf_src_adicionar(const ColSource *s) {
  int i;
  if (!edPastaEd.fontes || !s) return -1;
  for (i = 0; i < edPastaEd.nFontes; i++)
    if (ed_src_identica(&edPastaEd.fontes[i], s)) return i;
  if (edPastaEd.nFontes >= COL_SOURCE_MAX) return -1;
  edPastaEd.fontes[edPastaEd.nFontes++] = *s;
  edf_recalc_flags();
  return edPastaEd.nFontes - 1;
}
static void edf_src_remover(int idx) {
  int i;
  if (!edPastaEd.fontes || idx < 0 || idx >= edPastaEd.nFontes) return;
  for (i = idx + 1; i < edPastaEd.nFontes; i++) edPastaEd.fontes[i - 1] = edPastaEd.fontes[i];
  edPastaEd.nFontes--;
  edf_recalc_flags();
}
static void edf_src_substituir(int idx, ColSource *novas, int nn) {
  int rest;
  if (!edPastaEd.fontes || !novas || nn < 1) return;
  if (idx < 0 || idx >= edPastaEd.nFontes) {
    int i; for (i = 0; i < nn; i++) edf_src_adicionar(&novas[i]);
    return;
  }
  if (nn > COL_SOURCE_MAX - (edPastaEd.nFontes - 1)) nn = COL_SOURCE_MAX - (edPastaEd.nFontes - 1);
  rest = edPastaEd.nFontes - 1 - idx;
  memmove(&edPastaEd.fontes[idx + nn], &edPastaEd.fontes[idx + 1],
          sizeof(ColSource) * (size_t)(rest > 0 ? rest : 0));
  memcpy(&edPastaEd.fontes[idx], novas, sizeof(ColSource) * (size_t)nn);
  edPastaEd.nFontes = edPastaEd.nFontes - 1 + nn;
  edf_recalc_flags();
}
static const char *ed_tmdb_tipo_rotulo(const char *t) {
  if (!strcmp(t, "LIST")) return "List";
  if (!strcmp(t, "COLLECTION")) return "Collection";
  if (!strcmp(t, "COMPANY")) return "Company";
  if (!strcmp(t, "NETWORK")) return "Network";
  if (!strcmp(t, "PERSON")) return "Person";
  if (!strcmp(t, "DIRECTOR")) return "Director";
  if (!strcmp(t, "DISCOVER")) return "Discover";
  return t[0] ? t : "Discover";
}
static const char *ed_media_rotulo(const char *m) {
  return (!strcmp(m, "TV") || !strcmp(m, "SERIES") || !strcmp(m, "series")) ? "Series" : "Movie";
}
static void ed_src_rotulo(const ColSource *s, char *dst, unsigned n) {
  if (!s) { snprintf(dst, n, "%s", "Source"); return; }
  if (s->prov[0]) {
    snprintf(dst, n, "%s", s->title[0] ? s->title : "Source");
    return;
  }
  {
    const char *addon = addons_nome_por_id(s->addonId);
    const char *nome = (addon && addon[0]) ? addon : s->addonId;
    const char *cat = s->title[0] ? s->title : s->catId;
    if (nome[0] && cat[0]) snprintf(dst, n, "%s · %s", nome, cat);
    else snprintf(dst, n, "%s", nome[0] ? nome : cat);
  }
}
static void ed_src_subtitulo(const ColSource *s, char *dst, unsigned n) {
  if (!s) { dst[0] = 0; return; }
  if (!strcmp(s->prov, "tmdb")) {
    snprintf(dst, n, "%s · %s", ed_tmdb_tipo_rotulo(s->tmdbTipo), ed_media_rotulo(s->midia));
  } else if (!strcmp(s->prov, "trakt")) {
    snprintf(dst, n, "%s · %s", "Trakt", ed_media_rotulo(s->midia));
  } else {
    snprintf(dst, n, "%s", ed_media_rotulo(s->type));
  }
}
/* ---- Catalog picker: catalogos instalados via fileiras do addon ---- */
typedef struct { char addonId[96], base[600], type[8], catId[96], nome[96], addonNome[64]; } EdCat;
#define ED_CATS_MAX 512
static EdCat edCats[ED_CATS_MAX];
static int edNCats, edCatFoco;
static float edPickerScroll;
static void edf_montar_catalogos(void) {
  int nf = fil_n(), i, a;
  edNCats = 0;
  for (i = 0; i < nf && edNCats < ED_CATS_MAX; i++) {
    const char *chave = fil_chave(i);
    const char *resto = NULL, *tipoFim;
    char aid[96] = "", tipo[8] = "", catId[96] = "";
    int k, dup = 0;
    if (!chave || fil_origem_de(chave) != FIL_ORIGEM_CATALOGO) continue;
    for (a = 0; a < addons_n(); a++) {
      const char *id = addons_id_manifesto(a);
      size_t ln;
      if (!id || !id[0]) continue;
      ln = strlen(id);
      if (!strncmp(chave, id, ln) && chave[ln] == '_') {
        snprintf(aid, sizeof aid, "%s", id);
        resto = chave + ln + 1;
        break;
      }
    }
    if (!resto) continue;
    tipoFim = strchr(resto, '_');
    if (!tipoFim) continue;
    {
      size_t tl = (size_t)(tipoFim - resto);
      if (tl < 1 || tl >= sizeof tipo) continue;
      memcpy(tipo, resto, tl); tipo[tl] = 0;
    }
    snprintf(catId, sizeof catId, "%s", tipoFim + 1);
    if (!tipo[0] || !catId[0]) continue;
    for (k = 0; k < edNCats; k++)
      if (!strcmp(edCats[k].addonId, aid) && !strcmp(edCats[k].type, tipo) &&
          !strcmp(edCats[k].catId, catId)) { dup = 1; break; }
    if (dup) continue;
    {
      EdCat *e = &edCats[edNCats++];
      const char *nm;
      memset(e, 0, sizeof *e);
      snprintf(e->addonId, sizeof e->addonId, "%s", aid);
      snprintf(e->base, sizeof e->base, "%s", addons_base_por_id(aid));
      snprintf(e->type, sizeof e->type, "%s", tipo);
      snprintf(e->catId, sizeof e->catId, "%s", catId);
      snprintf(e->nome, sizeof e->nome, "%s", fil_titulo(i));
      nm = addons_nome_por_id(aid);
      snprintf(e->addonNome, sizeof e->addonNome, "%s", nm && nm[0] ? nm : aid);
    }
  }
}
static int edf_catalogo_marcado(const ColSource *s, int *idx) {
  int i;
  if (!edPastaEd.fontes) return 0;
  for (i = 0; i < edPastaEd.nFontes; i++)
    if (ed_src_mesma_identidade(&edPastaEd.fontes[i], s)) { if (idx) *idx = i; return 1; }
  return 0;
}
static void edf_catalogo_alternar(int ci) {
  ColSource s;
  int idx = -1;
  if (ci < 0 || ci >= edNCats) return;
  memset(&s, 0, sizeof s);
  snprintf(s.title, sizeof s.title, "%s", edCats[ci].nome[0] ? edCats[ci].nome : edCats[ci].catId);
  snprintf(s.base, sizeof s.base, "%s", edCats[ci].base);
  snprintf(s.type, sizeof s.type, "%s", edCats[ci].type);
  snprintf(s.catId, sizeof s.catId, "%s", edCats[ci].catId);
  snprintf(s.addonId, sizeof s.addonId, "%s", edCats[ci].addonId);
  if (edf_catalogo_marcado(&s, &idx)) edf_src_remover(idx);
  else edf_src_adicionar(&s);
}
/* ---- Estado dos pickers TMDB / Trakt ---- */
static int edTmFoco, edTrFoco, edGeneroFoco, edEmojiFoco;
static int edGeneroIdx = -1, edGeneroN;
static char edGeneroOpts[32][96];
static char edPickerErro[128];
static const char *TMDB_MODOS[8] = { "PRESETS","LIST","PRODUCTION","NETWORK","COLLECTION","PERSON","DIRECTOR","DISCOVER" };
static const char *TMDB_TIPOS[8] = { "","LIST","COMPANY","NETWORK","COLLECTION","PERSON","DIRECTOR","DISCOVER" };
static const char *TM_SORTS_GERAL[4] = { "popularity.desc","vote_average.desc","vote_count.desc","primary_release_date.desc" };
static const char *TM_SORTS_LISTA[4] = { "original","vote_average.desc","vote_count.desc","primary_release_date.desc" };
static const char *TM_SORTS_REDE[4] = { "popularity.desc","vote_average.desc","vote_count.desc","first_air_date.desc" };
static const char *TRAKT_SORTS_ED[6] = { "rank","added","title","released","popularity","votes" };
typedef struct { const char *titulo, *tipo, *midia; long id; } EdTmPreset;
static const EdTmPreset TM_PRESETS_ED[11] = {
  {"Marvel Studios","COMPANY","MOVIE",420},{"Walt Disney Pictures","COMPANY","MOVIE",2},
  {"Pixar","COMPANY","MOVIE",3},{"Lucasfilm","COMPANY","MOVIE",1},
  {"Warner Bros.","COMPANY","MOVIE",174},{"Netflix","NETWORK","TV",213},
  {"HBO","NETWORK","TV",49},{"Disney+","NETWORK","TV",2739},
  {"Prime Video","NETWORK","TV",1024},{"Hulu","NETWORK","TV",453},
  {"Apple TV+","NETWORK","TV",2552}
};
static int tmModoIdx, tmBoth, tmMediaTV, tmSortIdx;
static char tmInput[256], tmTitulo[128], tmFiltroGeneros[128];
static int trBoth, trMediaTV, trSortIdx, trHowIdx;
static char trInput[256], trTitulo[128];
static const char **ed_tm_sorts(int *n) {
  *n = 4;
  if (tmModoIdx == 1 || tmModoIdx == 4) return TM_SORTS_LISTA;
  if (tmModoIdx == 3) return TM_SORTS_REDE;
  return TM_SORTS_GERAL;
}
static const char *ed_tm_sort_rotulo(const char *v) {
  if (!strcmp(v, "original")) return "Original";
  if (!strcmp(v, "popularity.desc")) return "Popular";
  if (!strcmp(v, "vote_average.desc")) return "Top Rated";
  if (!strcmp(v, "vote_count.desc")) return "Most Voted";
  return "Recent";
}
static const char *ed_tr_sort_rotulo(const char *v) {
  if (!strcmp(v, "rank")) return "List order";
  if (!strcmp(v, "added")) return "Recently added";
  if (!strcmp(v, "title")) return "Title";
  if (!strcmp(v, "released")) return "Released";
  if (!strcmp(v, "popularity")) return "Popular";
  return "Votes";
}
static long ed_parse_id(const char *s) {
  long v = 0; int achou = 0;
  if (!s) return 0;
  while (*s) {
    if (*s >= '0' && *s <= '9') { v = strtol(s, NULL, 10); achou = 1; while (*s >= '0' && *s <= '9') s++; }
    else s++;
  }
  return achou ? v : 0;
}
static void ed_media_ciclar(int *both, int *tv) {
  int cur = *both ? 0 : *tv ? 2 : 1;
  cur = (cur + 1) % 3;
  *both = cur == 0; *tv = cur == 2;
}
static const char *ed_media_rotulo_idx(int both, int tv) {
  return both ? "Both" : tv ? "Series" : "Movie";
}
static void edf_voltar_main_pasta(int focoIdx) {
  edSubVista = EDV_PASTA;
  edPastaFoco = focoIdx;
  edf_garantir_visivel();
}
static void edf_titulo_padrao_tmdb(char *dst, unsigned n, const char *tipo, long id) {
  if (!strcmp(tipo, "LIST")) snprintf(dst, n, "TMDB List %ld", id);
  else if (!strcmp(tipo, "NETWORK")) snprintf(dst, n, "TMDB Network %ld", id);
  else if (!strcmp(tipo, "COLLECTION")) snprintf(dst, n, "TMDB Collection %ld", id);
  else if (!strcmp(tipo, "COMPANY")) snprintf(dst, n, "TMDB Company %ld", id);
  else if (!strcmp(tipo, "PERSON")) snprintf(dst, n, "%s", "TMDB Person Credits");
  else if (!strcmp(tipo, "DIRECTOR")) snprintf(dst, n, "%s", "TMDB Director Credits");
  else snprintf(dst, n, "%s", "TMDB Discover");
}
static void ed_tm_commit(int presetIdx) {
  ColSource novas[2];
  int nn = 0, i;
  const char *tipo;
  long id;
  edPickerErro[0] = 0;
  memset(novas, 0, sizeof novas);
  if (presetIdx >= 0) {
    const EdTmPreset *pr = &TM_PRESETS_ED[presetIdx];
    ColSource *s = &novas[0];
    snprintf(s->prov, sizeof s->prov, "%s", "tmdb");
    snprintf(s->tmdbTipo, sizeof s->tmdbTipo, "%s", pr->tipo);
    s->tmdbId = pr->id;
    snprintf(s->title, sizeof s->title, "%s", pr->titulo);
    snprintf(s->midia, sizeof s->midia, "%s", pr->midia);
    snprintf(s->ordenar, sizeof s->ordenar, "%s", "popularity.desc");
    snprintf(s->filtros, sizeof s->filtros, "%s", "{}");
    nn = 1;
  } else {
    const char *medias[2]; int nm, ns; const char **sorts;
    char base[128];
    tipo = TMDB_TIPOS[tmModoIdx];
    if (!tipo[0]) return;
    id = ed_parse_id(tmInput);
    if (strcmp(tipo, "DISCOVER") && !id) {
      snprintf(edPickerErro, sizeof edPickerErro, "%s", "Enter a valid TMDB ID or URL");
      return;
    }
    if (!strcmp(tipo, "NETWORK")) { medias[0] = "TV"; nm = 1; }
    else if (!strcmp(tipo, "LIST") || !strcmp(tipo, "COLLECTION")) { medias[0] = "MOVIE"; nm = 1; }
    else if (tmBoth) { medias[0] = "MOVIE"; medias[1] = "TV"; nm = 2; }
    else { medias[0] = tmMediaTV ? "TV" : "MOVIE"; nm = 1; }
    sorts = ed_tm_sorts(&ns);
    if (tmSortIdx < 0 || tmSortIdx >= ns) tmSortIdx = 0;
    if (tmTitulo[0]) snprintf(base, sizeof base, "%s", tmTitulo);
    else edf_titulo_padrao_tmdb(base, sizeof base, tipo, id);
    for (i = 0; i < nm; i++) {
      ColSource *s = &novas[nn++];
      char tit[160];
      const char *sort = sorts[tmSortIdx];
      snprintf(s->prov, sizeof s->prov, "%s", "tmdb");
      snprintf(s->tmdbTipo, sizeof s->tmdbTipo, "%s", tipo);
      s->tmdbId = !strcmp(tipo, "DISCOVER") ? 0 : id;
      if (nm > 1) snprintf(tit, sizeof tit, "%s %s", base, !strcmp(medias[i], "TV") ? "Series" : "Movies");
      else snprintf(tit, sizeof tit, "%s", base);
      snprintf(s->title, sizeof s->title, "%s", tit);
      snprintf(s->midia, sizeof s->midia, "%s", medias[i]);
      if (!strcmp(medias[i], "TV") && !strcmp(sort, "primary_release_date.desc")) sort = "first_air_date.desc";
      snprintf(s->ordenar, sizeof s->ordenar, "%s", sort);
      if (!strcmp(tipo, "DISCOVER") && tmFiltroGeneros[0]) {
        char limpo[128]; int k;
        snprintf(limpo, sizeof limpo, "%s", tmFiltroGeneros);
        for (k = 0; limpo[k]; k++) if (limpo[k] == '"' || limpo[k] == '\\') limpo[k] = ' ';
        snprintf(s->filtros, sizeof s->filtros, "{\"withGenres\":\"%s\"}", limpo);
      } else {
        snprintf(s->filtros, sizeof s->filtros, "%s", "{}");
      }
    }
  }
  if (edSrcEditIdx >= 0) {
    int at = edSrcEditIdx;
    edf_src_substituir(at, novas, nn);
    edSrcEditIdx = -1;
    if (at >= 0 && at < edPastaEd.nFontes && edSrcPodeEdit[at])
      edf_voltar_main_pasta(edf_idx_de(EDF_SRC_EDIT, at, 0));
    else if (at >= 0 && at < edPastaEd.nFontes)
      edf_voltar_main_pasta(edf_idx_de(EDF_SRC_REORDER, at, 1));
    else
      edf_voltar_main_pasta(edf_idx_de(EDF_ADD_TMDB, -1, -1));
  } else {
    for (i = 0; i < nn; i++) edf_src_adicionar(&novas[i]);
    edf_voltar_main_pasta(edf_idx_de(EDF_ADD_TMDB, -1, -1));
  }
}
static void ed_tr_commit(void) {
  ColSource novas[2];
  int nn = 0, i;
  long id;
  const char *medias[2]; int nm;
  char base[128];
  edPickerErro[0] = 0;
  memset(novas, 0, sizeof novas);
  id = ed_parse_id(trInput);
  if (!id) {
    snprintf(edPickerErro, sizeof edPickerErro, "%s", "Could not load the Trakt list");
    return;
  }
  if (trBoth) { medias[0] = "MOVIE"; medias[1] = "TV"; nm = 2; }
  else { medias[0] = trMediaTV ? "TV" : "MOVIE"; nm = 1; }
  if (trTitulo[0]) snprintf(base, sizeof base, "%s", trTitulo);
  else snprintf(base, sizeof base, "Trakt List %ld", id);
  for (i = 0; i < nm; i++) {
    ColSource *s = &novas[nn++];
    char tit[160];
    snprintf(s->prov, sizeof s->prov, "%s", "trakt");
    s->traktLista = id;
    if (nm > 1) snprintf(tit, sizeof tit, "%s %s", base, !strcmp(medias[i], "TV") ? "Series" : "Movies");
    else snprintf(tit, sizeof tit, "%s", base);
    snprintf(s->title, sizeof s->title, "%s", tit);
    snprintf(s->midia, sizeof s->midia, "%s", medias[i]);
    snprintf(s->ordenar, sizeof s->ordenar, "%s", TRAKT_SORTS_ED[trSortIdx]);
    snprintf(s->ordem, sizeof s->ordem, "%s", trHowIdx ? "desc" : "asc");
  }
  if (edSrcEditIdx >= 0) {
    int at = edSrcEditIdx;
    edf_src_substituir(at, novas, nn);
    edSrcEditIdx = -1;
    if (at >= 0 && at < edPastaEd.nFontes && edSrcPodeEdit[at])
      edf_voltar_main_pasta(edf_idx_de(EDF_SRC_EDIT, at, 0));
    else if (at >= 0 && at < edPastaEd.nFontes)
      edf_voltar_main_pasta(edf_idx_de(EDF_SRC_REORDER, at, 1));
    else
      edf_voltar_main_pasta(edf_idx_de(EDF_ADD_TRAKT, -1, -1));
  } else {
    for (i = 0; i < nn; i++) edf_src_adicionar(&novas[i]);
    edf_voltar_main_pasta(edf_idx_de(EDF_ADD_TRAKT, -1, -1));
  }
}
/* ---- Resolucao sequencial do sub-editor (ordem DOM oficial) ---- */
static int edf_resolve(int idx, int *src, int *act) {
  int kinds[16], nk = 0, i, s;
  if (src) *src = -1;
  if (act) *act = -1;
  kinds[nk++] = EDF_TITULO;
  kinds[nk++] = EDF_COVER_MODO;
  if (edf_cover_modo(&edPastaEd) == 1) kinds[nk++] = EDF_EMOJI_PICK;
  else if (edf_cover_modo(&edPastaEd) == 2) kinds[nk++] = EDF_COVER_URL;
  kinds[nk++] = EDF_FOCUS_GIF;
  kinds[nk++] = EDF_FOCUS_GIF_ON;
  kinds[nk++] = EDF_HERO_URL;
  kinds[nk++] = EDF_HERO_VIDEO;
  kinds[nk++] = EDF_LOGO_URL;
  kinds[nk++] = EDF_TILE_SHAPE;
  kinds[nk++] = EDF_HIDE_TITLE;
  if (idx < nk) return kinds[idx];
  idx -= nk;
  for (s = 0; s < edPastaEd.nFontes; s++) {
    int acts[3], na = 0, a;
    if (edSrcReordena >= 0) {
      if (s == edSrcReordena) acts[na++] = 1;
    } else {
      if (edSrcPodeEdit[s]) acts[na++] = 0;
      acts[na++] = 1;
      acts[na++] = 2;
    }
    for (a = 0; a < na; a++) {
      if (idx == 0) {
        if (src) *src = s;
        if (act) *act = acts[a];
        return acts[a] == 0 ? EDF_SRC_EDIT : acts[a] == 1 ? EDF_SRC_REORDER : EDF_SRC_REMOVE;
      }
      idx--;
    }
  }
  {
    static const int tail[7] = { EDF_ADD_CATALOG, EDF_ADD_TMDB, EDF_ADD_TRAKT, EDF_SAVE, EDF_DELETE, EDF_BACK, -1 };
    for (i = 0; tail[i] >= 0; i++) {
      if (idx == 0) return tail[i];
      idx--;
    }
  }
  (void)i;
  return -1;
}
static int edf_total(void) {
  int n = 0;
  while (n < 4096 && edf_resolve(n, NULL, NULL) >= 0) n++;
  return n;
}
static int edf_idx_de(int kind, int src, int act) {
  int i, tot = edf_total();
  for (i = 0; i < tot; i++) {
    int s = -1, a = -1, k = edf_resolve(i, &s, &a);
    if (k == kind && (src < 0 || s == src) && (act < 0 || a == act)) return i;
  }
  return tot > 0 ? tot - 1 : 0;
}
#define EDF_TOPO 152.0f
#define EDF_TOGGLE_H 85.0f
#define EDF_TOGGLE_PITCH (EDF_TOGGLE_H + 16.0f)
#define EDF_PREVIEW_COVER 220.0f
#define EDF_PREVIEW_BACKDROP 180.0f
#define EDF_PREVIEW_LOGO 100.0f
static float edf_top(int idx) {
  float acc = EDF_TOPO;
  int i;
  for (i = 0; i < idx; i++) {
    int s = -1, k = edf_resolve(i, &s, NULL);
    if (k == EDF_SRC_EDIT || k == EDF_SRC_REORDER || k == EDF_SRC_REMOVE) continue;
    acc += k == EDF_FOCUS_GIF_ON ? EDF_TOGGLE_PITCH : ED_LINHA_PITCH;
    if (k == EDF_COVER_URL && edPastaEd.cover[0]) acc += EDF_PREVIEW_COVER + 16;
    if (k == EDF_HERO_URL && edPastaEd.hero[0]) acc += EDF_PREVIEW_BACKDROP + 16;
    if (k == EDF_LOGO_URL && edPastaEd.logo[0]) acc += EDF_PREVIEW_LOGO + 16;
    /* Sources heading and cards occupy space even while reordering hides actions. */
    if (k == EDF_HIDE_TITLE) acc += 16 + 34 + 16 + edPastaEd.nFontes * ED_CARD_PITCH;
  }
  {
    int s = -1, k = edf_resolve(idx, &s, NULL);
    if (k == EDF_SRC_EDIT || k == EDF_SRC_REORDER || k == EDF_SRC_REMOVE)
      acc -= (edPastaEd.nFontes - s) * ED_CARD_PITCH;
  }
  return acc;
}
static void edf_garantir_visivel(void) {
  int s = -1, k = edf_resolve(edPastaFoco, &s, NULL);
  float h = (k == EDF_SRC_EDIT || k == EDF_SRC_REORDER || k == EDF_SRC_REMOVE) ? ED_CARD_H :
            k == EDF_FOCUS_GIF_ON ? EDF_TOGGLE_H : ED_LINHA_H;
  float t = edf_top(edPastaFoco);
  if (t - edPastaScroll < EDF_TOPO) edPastaScroll = t - EDF_TOPO;
  else if (t + h - edPastaScroll > NV_TELA_H) edPastaScroll = t + h - NV_TELA_H;
  if (edPastaScroll < 0) edPastaScroll = 0;
}
static void edf_ciclo_cover(int dir) {
  int m = edf_cover_modo(&edPastaEd);
  int nm = dir >= 0 ? (m + 1) % 3 : (m + 2) % 3;
  int abreTeclado = 0;
  if (m == 0 && nm == 1) {
    if (!edPastaEd.coverEmoji[0]) snprintf(edPastaEd.coverEmoji, sizeof edPastaEd.coverEmoji, "%s", "🎬");
  } else if (m == 1 && nm == 2) {
    edPastaEd.coverEmoji[0] = 0; abreTeclado = 1;
  } else if (m == 2 && nm == 0) {
    edPastaEd.coverEmoji[0] = 0; edPastaEd.cover[0] = 0;
  } else if (m == 1 && nm == 0) {
    edPastaEd.coverEmoji[0] = 0; edPastaEd.cover[0] = 0;
  } else if (m == 2 && nm == 1) {
    if (!edPastaEd.coverEmoji[0]) snprintf(edPastaEd.coverEmoji, sizeof edPastaEd.coverEmoji, "%s", "🎬");
    edPastaEd.cover[0] = 0;
  } else if (m == 0 && nm == 2) {
    abreTeclado = 1;
  }
  edf_garantir_visivel();
  if (abreTeclado) abrirTecladoCampo(3);
}
static void edf_ciclo_forma(int dir) {
  int i;
  for (i = 0; i < 3; i++) if (FORMA_PASTA_ORDEM[i] == edPastaEd.forma) break;
  if (i == 3) i = 0;
  i = (i + dir + 3) % 3;
  edPastaEd.forma = FORMA_PASTA_ORDEM[i];
}
static void edf_limpar_draft(void) {
  edp_liberar(&edPastaEd);
  memset(&edPastaEd, 0, sizeof edPastaEd);
  edSubVista = EDV_PRINCIPAL; edPastaIdx = -1; edPastaNova = 0;
  edSrcReordena = -1; edSrcEditIdx = -1; edPastaEd.nFontes = 0;
}
static void edf_cancelar(void) {
  edf_limpar_draft();
  editorFocus = ed_base_pastas() + editorNPastas * 3;
  ed_garantir_visivel();
}
static void edf_salvar(void) {
  char tit[128];
  const char *p = edPastaEd.titulo;
  int idx, w = 0;
  while (*p == ' ' || *p == '\t') p++;
  while (p[w] && w < 127) { tit[w] = p[w]; w++; }
  tit[w] = 0;
  while (w > 0 && (tit[w - 1] == ' ' || tit[w - 1] == '\t')) tit[--w] = 0;
  snprintf(edPastaEd.titulo, sizeof edPastaEd.titulo, "%s", tit[0] ? tit : "Untitled");
  if (edPastaNova) {
    if (editorNPastas >= ED_PASTAS_MAX) return;
    idx = editorNPastas++;
    memset(&editorPastas[idx], 0, sizeof editorPastas[idx]);
    edp_clonar(&editorPastas[idx], &edPastaEd);
    editorPastas[idx].adicionada = 1;
    editorPastas[idx].editada = 0;
    editorPastas[idx].fonteIdx = -1;
  } else {
    idx = edPastaIdx;
    if (idx < 0 || idx >= editorNPastas) return;
    edp_clonar(&editorPastas[idx], &edPastaEd);
    editorPastas[idx].editada = edp_hash(&editorPastas[idx]) != editorPastas[idx].hashBase;
  }
  edf_limpar_draft();
  editorFocus = ed_base_pastas() + idx * 3 + 1;   // oficial: foco no edit da pasta
  ed_garantir_visivel();
}
static void edf_apagar_confirmado(void) {
  int idx = edPastaIdx, i;
  ColSource *fr;
  editorDlg = EDLG_NENHUM;
  if (edPastaNova || idx < 0) { edf_cancelar(); return; }
  fr = editorPastas[idx].fontes;
  for (i = idx + 1; i < editorNPastas; i++) editorPastas[i - 1] = editorPastas[i];
  editorNPastas--;
  memset(&editorPastas[editorNPastas], 0, sizeof editorPastas[0]);
  free(fr);
  edf_limpar_draft();
  editorFocus = ed_base_pastas() + editorNPastas * 3;
  ed_garantir_visivel();
}
static void edf_delete(void) {
  if (edPastaNova) { edf_cancelar(); return; }
  editorDlg = EDLG_APAGAR_PASTA_ED; editorDlgFoco = 0;
}
static void pedirSaidaPasta(void) {
  if (editorDlg) { editorDlg = EDLG_NENHUM; return; }
  switch (edSubVista) {
    case EDV_CATALOGO:
      edf_voltar_main_pasta(edf_idx_de(EDF_ADD_CATALOG, -1, -1));
      return;
    case EDV_GENERO: {
      int at = edSrcEditIdx;
      edSrcEditIdx = -1;
      edf_voltar_main_pasta(edf_idx_de(EDF_SRC_EDIT, at, 0));
      return;
    }
    case EDV_EMOJI:
      edf_voltar_main_pasta(edf_idx_de(edPastaEd.coverEmoji[0] ? EDF_EMOJI_PICK : EDF_COVER_MODO, -1, -1));
      return;
    case EDV_TMDB:
      edSrcEditIdx = -1;
      edf_voltar_main_pasta(edf_idx_de(EDF_ADD_TMDB, -1, -1));
      return;
    case EDV_TRAKT:
      edSrcEditIdx = -1;
      edf_voltar_main_pasta(edf_idx_de(EDF_ADD_TRAKT, -1, -1));
      return;
    case EDV_PASTA:
      if (edSrcReordena >= 0) {
        int mv = edSrcReordena;
        if (edPastaEd.fontes) memcpy(edPastaEd.fontes, edSrcSalvo, sizeof(ColSource) * (size_t)edSrcNReord);
        edPastaEd.nFontes = edSrcNReord;
        edSrcReordena = -1;
        edf_recalc_flags();
        edf_voltar_main_pasta(edf_idx_de(EDF_SRC_REORDER, mv, 1));
        return;
      }
      if (edf_sujo()) { editorDlg = EDLG_SALVAR_PASTA; editorDlgFoco = 0; return; }
      edf_cancelar();
      return;
    default:
      edSubVista = EDV_PASTA;
      return;
  }
}
static void edf_abrir(int entry) {
  edf_limpar_draft();
  if (entry >= 0 && entry < editorNPastas) {
    edp_clonar(&edPastaEd, &editorPastas[entry]);
    edPastaIdx = entry; edPastaNova = 0;
  } else {
    static unsigned seqNova;
    int k;
    edPastaEd.fontes = calloc((size_t)COL_SOURCE_MAX, sizeof(ColSource));
    for (k = 0; k < 1000; k++) {
      int i, dup = 0, n = col_n();
      snprintf(edPastaEd.id, sizeof edPastaEd.id, "folder-local%lu-%u",
               (unsigned long)SDL_GetTicks(), ++seqNova);
      for (i = 0; i < editorNPastas; i++)
        if (!strcmp(editorPastas[i].id, edPastaEd.id)) { dup = 1; break; }
      for (i = 0; i < n && !dup; i++) {
        const ColFolder *g = col_folder(i);
        if (g && !strcmp(g->groupId, editorKey) && !strcmp(g->id, edPastaEd.id)) dup = 1;
      }
      if (!dup) break;
    }
    edPastaEd.fonteIdx = -1;
    edPastaEd.forma = COL_FORMA_QUADRADO;
    edPastaEd.focusGifOn = 1;
    edPastaIdx = -1; edPastaNova = 1;
  }
  edPastaHashIni = edp_hash(&edPastaEd);
  edPastaFoco = 0; edPastaScroll = 0;
  edSubVista = EDV_PASTA;
  edf_recalc_flags();
}
static void abrirPastaDoEditor(int entry) {
  if (entry < 0 || entry >= editorNPastas) return;
  edf_abrir(entry);
}
static void abrirPastaNova(void) {
  edf_abrir(-1);
}
static void ed_abrir_catalogo(void) {
  edf_montar_catalogos();
  edCatFoco = 0; edPickerScroll = 0;
  edSubVista = EDV_CATALOGO;
}
static void ed_abrir_genero(int idx) {
  if (!edPastaEd.fontes || idx < 0 || idx >= edPastaEd.nFontes) return;
  edSrcEditIdx = idx;
  edGeneroIdx = idx;
  edGeneroN = ed_genero_opcoes(&edPastaEd.fontes[idx], edGeneroOpts, 32);
  edGeneroFoco = 0; edPickerScroll = 0;
  edSubVista = EDV_GENERO;
}
static void ed_abrir_emoji(void) {
  edEmojiFoco = 0; edPickerScroll = 0;
  edSubVista = EDV_EMOJI;
}
static void ed_abrir_tmdb(int editIdx) {
  edSrcEditIdx = editIdx;
  edTmFoco = 0; edPickerScroll = 0; edPickerErro[0] = 0;
  memset(tmInput, 0, sizeof tmInput); memset(tmTitulo, 0, sizeof tmTitulo);
  memset(tmFiltroGeneros, 0, sizeof tmFiltroGeneros);
  tmModoIdx = 0; tmBoth = 0; tmMediaTV = 0; tmSortIdx = 0;
  if (editIdx >= 0 && edPastaEd.fontes && editIdx < edPastaEd.nFontes) {
    const ColSource *s = &edPastaEd.fontes[editIdx];
    int i, ns; const char **sorts;
    for (i = 1; i < 8; i++) if (!strcmp(TMDB_TIPOS[i], s->tmdbTipo)) { tmModoIdx = i; break; }
    if (!s->tmdbTipo[0]) tmModoIdx = 7;
    if (s->tmdbId > 0) snprintf(tmInput, sizeof tmInput, "%ld", s->tmdbId);
    snprintf(tmTitulo, sizeof tmTitulo, "%s", s->title);
    tmMediaTV = !strcmp(s->midia, "TV");
    sorts = ed_tm_sorts(&ns);
    for (i = 0; i < ns; i++) if (!strcmp(sorts[i], s->ordenar)) { tmSortIdx = i; break; }
  }
  edSubVista = EDV_TMDB;
}
static void ed_abrir_trakt(int editIdx) {
  edSrcEditIdx = editIdx;
  edTrFoco = 0; edPickerScroll = 0; edPickerErro[0] = 0;
  memset(trInput, 0, sizeof trInput); memset(trTitulo, 0, sizeof trTitulo);
  trBoth = 1; trMediaTV = 0; trSortIdx = 0; trHowIdx = 0;
  if (editIdx >= 0 && edPastaEd.fontes && editIdx < edPastaEd.nFontes) {
    const ColSource *s = &edPastaEd.fontes[editIdx];
    int i;
    if (s->traktLista > 0) snprintf(trInput, sizeof trInput, "%ld", s->traktLista);
    snprintf(trTitulo, sizeof trTitulo, "%s", s->title);
    trBoth = 0; trMediaTV = !strcmp(s->midia, "TV");
    for (i = 0; i < 6; i++) if (!strcmp(TRAKT_SORTS_ED[i], s->ordenar)) trSortIdx = i;
    trHowIdx = !strcmp(s->ordem, "desc") ? 1 : 0;
  }
  edSubVista = EDV_TRAKT;
}
/* ---- Pickers TMDB/Trakt: resolucao sequencial ---- */
enum { TM_MODO, TM_PRESET, TM_INPUT, TM_TITULO, TM_MEDIA, TM_BOTH, TM_SORT, TM_FILTRO, TM_ADD, TM_BACK };
static int edtm_resolve(int idx, int *preset) {
  static const int formMedia[4] = { 2, 5, 6, 7 };
  int seq[10], ns = 0, i, usaMedia = 0;
  if (preset) *preset = -1;
  if (idx < 8) return TM_MODO;
  idx -= 8;
  if (tmModoIdx == 0) {
    if (idx < 11) { if (preset) *preset = idx; return TM_PRESET; }
    return idx == 11 ? TM_BACK : -1;
  }
  for (i = 0; i < 4; i++) if (formMedia[i] == tmModoIdx) usaMedia = 1;
  if (tmModoIdx != 7) seq[ns++] = TM_INPUT;
  seq[ns++] = TM_TITULO;
  if (usaMedia) { seq[ns++] = TM_MEDIA; seq[ns++] = TM_BOTH; }
  seq[ns++] = TM_SORT;
  if (tmModoIdx == 7) seq[ns++] = TM_FILTRO;
  seq[ns++] = TM_ADD;
  seq[ns++] = TM_BACK;
  return idx < ns ? seq[idx] : -1;
}
static int edtm_total(void) {
  int n = 0;
  while (n < 64 && edtm_resolve(n, NULL) >= 0) n++;
  return n;
}
enum { TR_INPUT, TR_TITULO, TR_MEDIA, TR_BOTH, TR_SORT, TR_HOW, TR_ADD, TR_BACK };
static int edtr_resolve(int idx) {
  static const int seq[8] = { TR_INPUT, TR_TITULO, TR_MEDIA, TR_BOTH, TR_SORT, TR_HOW, TR_ADD, TR_BACK };
  return (idx >= 0 && idx < 8) ? seq[idx] : -1;
}
static void ed_picker_garantir(int foco, float *scroll) {
  float t = ED_TOPO + foco * ED_LINHA_PITCH;
  if (t - *scroll < ED_TOPO) *scroll = t - ED_TOPO;
  else if (t + ED_LINHA_H - *scroll > NV_TELA_H) *scroll = t + ED_LINHA_H - NV_TELA_H;
  if (*scroll < 0) *scroll = 0;
}
static void edf_src_mover(int delta) {
  int j = edSrcReordena + delta;
  ColSource t;
  if (edSrcReordena < 0 || !edPastaEd.fontes || j < 0 || j >= edPastaEd.nFontes) return;
  t = edPastaEd.fontes[edSrcReordena];
  edPastaEd.fontes[edSrcReordena] = edPastaEd.fontes[j];
  edPastaEd.fontes[j] = t;
  edSrcReordena = j;
  edf_recalc_flags();
  edPastaFoco = edf_idx_de(EDF_SRC_REORDER, j, 1);
  edf_garantir_visivel();
}
static int ed_voltar_tecla(const SDL_Event *e) {
  return e->key.keysym.sym == SDLK_AC_BACK || e->key.keysym.sym == SDLK_ESCAPE ||
         e->key.keysym.sym == SDLK_BACKSPACE;
}
static void eventoPastaEditor(const SDL_Event *e) {
  int src = -1, act = -1, kind;
  if (edSrcReordena >= 0) {
    switch (e->key.keysym.sym) {
      case SDLK_UP: edf_src_mover(-1); break;
      case SDLK_DOWN: edf_src_mover(1); break;
      case SDLK_AC_BACK: case SDLK_ESCAPE: case SDLK_BACKSPACE: pedirSaidaPasta(); break;
      case SDLK_RETURN: case SDLK_KP_ENTER:
        if (!e->key.repeat) {
          int mv = edSrcReordena;
          edSrcReordena = -1; edf_recalc_flags();
          edPastaFoco = edf_idx_de(EDF_SRC_REORDER, mv, 1);   // Done devolve ao reorder da fonte movida
          edf_garantir_visivel();
        }
        break;
      default: break;
    }
    return;
  }
  kind = edf_resolve(edPastaFoco, &src, &act);
  switch (e->key.keysym.sym) {
    case SDLK_AC_BACK: case SDLK_ESCAPE: case SDLK_BACKSPACE: pedirSaidaPasta(); break;
    case SDLK_UP:
      if (edPastaFoco > 0) { edPastaFoco--; edf_garantir_visivel(); }
      break;
    case SDLK_DOWN:
      if (edPastaFoco + 1 < edf_total()) { edPastaFoco++; edf_garantir_visivel(); }
      break;
    case SDLK_LEFT: case SDLK_RIGHT: {
      int dir = e->key.keysym.sym == SDLK_RIGHT ? 1 : -1;
      if (kind == EDF_COVER_MODO) edf_ciclo_cover(dir);
      else if (kind == EDF_FOCUS_GIF_ON) edPastaEd.focusGifOn = !edPastaEd.focusGifOn;
      else if (kind == EDF_TILE_SHAPE) edf_ciclo_forma(dir);
      else if (kind == EDF_HIDE_TITLE) edPastaEd.hideTitle = !edPastaEd.hideTitle;
      else if (dir < 0 && edPastaFoco > 0) { edPastaFoco--; edf_garantir_visivel(); }
      else if (dir > 0 && edPastaFoco + 1 < edf_total()) { edPastaFoco++; edf_garantir_visivel(); }
      break;
    }
    case SDLK_RETURN: case SDLK_KP_ENTER:
      if (e->key.repeat) break;
      switch (kind) {
        case EDF_TITULO: abrirTecladoCampo(2); break;
        case EDF_COVER_MODO: edf_ciclo_cover(1); break;
        case EDF_EMOJI_PICK: ed_abrir_emoji(); break;
        case EDF_COVER_URL: abrirTecladoCampo(3); break;
        case EDF_FOCUS_GIF: abrirTecladoCampo(4); break;
        case EDF_FOCUS_GIF_ON: edPastaEd.focusGifOn = !edPastaEd.focusGifOn; break;
        case EDF_HERO_URL: abrirTecladoCampo(5); break;
        case EDF_HERO_VIDEO: abrirTecladoCampo(6); break;
        case EDF_LOGO_URL: abrirTecladoCampo(7); break;
        case EDF_TILE_SHAPE: edf_ciclo_forma(1); break;
        case EDF_HIDE_TITLE: edPastaEd.hideTitle = !edPastaEd.hideTitle; break;
        case EDF_SRC_EDIT:
          if (src >= 0 && edPastaEd.fontes) {
            const ColSource *s = &edPastaEd.fontes[src];
            if (!strcmp(s->prov, "tmdb")) ed_abrir_tmdb(src);
            else if (!strcmp(s->prov, "trakt")) ed_abrir_trakt(src);
            else ed_abrir_genero(src);
          }
          break;
        case EDF_SRC_REORDER:
          if (src >= 0 && edPastaEd.fontes) {
            memcpy(edSrcSalvo, edPastaEd.fontes, sizeof(ColSource) * (size_t)edPastaEd.nFontes);
            edSrcNReord = edPastaEd.nFontes;
            edSrcReordena = src;
            edf_garantir_visivel();
          }
          break;
        case EDF_SRC_REMOVE:
          if (src >= 0) {
            edf_src_remover(src);
            if (edPastaEd.nFontes == 0) edPastaFoco = edf_idx_de(EDF_ADD_CATALOG, -1, -1);
            else {
              int at = src < edPastaEd.nFontes ? src : edPastaEd.nFontes - 1;
              edPastaFoco = edf_idx_de(edSrcPodeEdit[at] ? EDF_SRC_EDIT : EDF_SRC_REORDER, at, -1);
            }
            edf_garantir_visivel();
          }
          break;
        case EDF_ADD_CATALOG: ed_abrir_catalogo(); break;
        case EDF_ADD_TMDB: ed_abrir_tmdb(-1); break;
        case EDF_ADD_TRAKT: ed_abrir_trakt(-1); break;
        case EDF_SAVE: edf_salvar(); break;
        case EDF_DELETE: edf_delete(); break;
        case EDF_BACK: pedirSaidaPasta(); break;
        default: break;
      }
      break;
    default: break;
  }
}
static void eventoCatalogoEditor(const SDL_Event *e) {
  switch (e->key.keysym.sym) {
    case SDLK_AC_BACK: case SDLK_ESCAPE: case SDLK_BACKSPACE: pedirSaidaPasta(); break;
    case SDLK_UP: if (edCatFoco > 0) edCatFoco--; break;
    case SDLK_DOWN: if (edCatFoco < edNCats) edCatFoco++; break;
    case SDLK_RETURN: case SDLK_KP_ENTER:
      if (e->key.repeat) break;
      if (edCatFoco < edNCats) edf_catalogo_alternar(edCatFoco);
      else pedirSaidaPasta();
      break;
    default: break;
  }
}
static void eventoGeneroEditor(const SDL_Event *e) {
  int tot = edGeneroN + 2;
  switch (e->key.keysym.sym) {
    case SDLK_AC_BACK: case SDLK_ESCAPE: case SDLK_BACKSPACE: pedirSaidaPasta(); break;
    case SDLK_UP: if (edGeneroFoco > 0) edGeneroFoco--; break;
    case SDLK_DOWN: if (edGeneroFoco + 1 < tot) edGeneroFoco++; break;
    case SDLK_RETURN: case SDLK_KP_ENTER:
      if (e->key.repeat) break;
      if (edGeneroFoco >= tot - 1) { pedirSaidaPasta(); break; }
      if (edPastaEd.fontes && edGeneroIdx >= 0 && edGeneroIdx < edPastaEd.nFontes) {
        if (edGeneroFoco == 0) edPastaEd.fontes[edGeneroIdx].genre[0] = 0;
        else snprintf(edPastaEd.fontes[edGeneroIdx].genre,
                      sizeof edPastaEd.fontes[edGeneroIdx].genre, "%s", edGeneroOpts[edGeneroFoco - 1]);
        edf_recalc_flags();
      }
      pedirSaidaPasta();
      break;
    default: break;
  }
}
static void eventoEmojiEditor(const SDL_Event *e) {
  switch (e->key.keysym.sym) {
    case SDLK_AC_BACK: case SDLK_ESCAPE: case SDLK_BACKSPACE: pedirSaidaPasta(); break;
    case SDLK_UP: if (edEmojiFoco >= 6) edEmojiFoco -= 6; else if (edEmojiFoco > 0) edEmojiFoco--; break;
    case SDLK_DOWN:
      if (edEmojiFoco < 36 && edEmojiFoco + 6 < 39) edEmojiFoco += 6;
      else if (edEmojiFoco + 1 < 39) edEmojiFoco++;
      break;
    case SDLK_LEFT: if (edEmojiFoco > 0) edEmojiFoco--; break;
    case SDLK_RIGHT: if (edEmojiFoco + 1 < 39) edEmojiFoco++; break;
    case SDLK_RETURN: case SDLK_KP_ENTER:
      if (e->key.repeat) break;
      if (edEmojiFoco < 36) {
        snprintf(edPastaEd.coverEmoji, sizeof edPastaEd.coverEmoji, "%s", EMOJI_OPCOES[edEmojiFoco]);
        edPastaEd.cover[0] = 0;
        edf_voltar_main_pasta(edf_idx_de(EDF_EMOJI_PICK, -1, -1));
      } else if (edEmojiFoco == 36) {
        abrirTecladoCampo(8);
      } else if (edEmojiFoco == 37) {
        edPastaEd.coverEmoji[0] = 0;
        edf_voltar_main_pasta(edf_idx_de(EDF_COVER_MODO, -1, -1));
      } else {
        pedirSaidaPasta();
      }
      break;
    default: break;
  }
}
static void eventoTmdbEditor(const SDL_Event *e) {
  int preset = -1, kind = edtm_resolve(edTmFoco, &preset);
  switch (e->key.keysym.sym) {
    case SDLK_AC_BACK: case SDLK_ESCAPE: case SDLK_BACKSPACE: pedirSaidaPasta(); break;
    case SDLK_UP: if (edTmFoco > 0) edTmFoco--; break;
    case SDLK_DOWN: if (edTmFoco + 1 < edtm_total()) edTmFoco++; break;
    case SDLK_LEFT: case SDLK_RIGHT: {
      int dir = e->key.keysym.sym == SDLK_RIGHT ? 1 : -1;
      if (kind == TM_MEDIA) ed_media_ciclar(&tmBoth, &tmMediaTV);
      else if (kind == TM_BOTH) tmBoth = !tmBoth;
      else if (kind == TM_SORT) { int ns; (void)ed_tm_sorts(&ns); tmSortIdx = (tmSortIdx + dir + ns) % ns; }
      else if (dir < 0 && edTmFoco > 0) edTmFoco--;
      else if (dir > 0 && edTmFoco + 1 < edtm_total()) edTmFoco++;
      break;
    }
    case SDLK_RETURN: case SDLK_KP_ENTER:
      if (e->key.repeat) break;
      switch (kind) {
        case TM_MODO: tmModoIdx = edTmFoco; break;
        case TM_PRESET: ed_tm_commit(preset); break;
        case TM_INPUT: abrirTecladoCampo(10); break;
        case TM_TITULO: abrirTecladoCampo(11); break;
        case TM_MEDIA: ed_media_ciclar(&tmBoth, &tmMediaTV); break;
        case TM_BOTH: tmBoth = !tmBoth; break;
        case TM_SORT: { int ns; (void)ed_tm_sorts(&ns); tmSortIdx = (tmSortIdx + 1) % ns; break; }
        case TM_FILTRO: abrirTecladoCampo(12); break;
        case TM_ADD: ed_tm_commit(-1); break;
        case TM_BACK: pedirSaidaPasta(); break;
        default: break;
      }
      break;
    default: break;
  }
}
static void eventoTraktEditor(const SDL_Event *e) {
  int kind = edtr_resolve(edTrFoco);
  switch (e->key.keysym.sym) {
    case SDLK_AC_BACK: case SDLK_ESCAPE: case SDLK_BACKSPACE: pedirSaidaPasta(); break;
    case SDLK_UP: if (edTrFoco > 0) edTrFoco--; break;
    case SDLK_DOWN: if (edTrFoco + 1 < 8) edTrFoco++; break;
    case SDLK_LEFT: case SDLK_RIGHT: {
      int dir = e->key.keysym.sym == SDLK_RIGHT ? 1 : -1;
      if (kind == TR_MEDIA) ed_media_ciclar(&trBoth, &trMediaTV);
      else if (kind == TR_BOTH) trBoth = !trBoth;
      else if (kind == TR_SORT) trSortIdx = (trSortIdx + dir + 6) % 6;
      else if (kind == TR_HOW) trHowIdx = trHowIdx ? 0 : 1;
      else if (dir < 0 && edTrFoco > 0) edTrFoco--;
      else if (dir > 0 && edTrFoco + 1 < 8) edTrFoco++;
      break;
    }
    case SDLK_RETURN: case SDLK_KP_ENTER:
      if (e->key.repeat) break;
      switch (kind) {
        case TR_INPUT: abrirTecladoCampo(20); break;
        case TR_TITULO: abrirTecladoCampo(21); break;
        case TR_MEDIA: ed_media_ciclar(&trBoth, &trMediaTV); break;
        case TR_BOTH: trBoth = !trBoth; break;
        case TR_SORT: trSortIdx = (trSortIdx + 1) % 6; break;
        case TR_HOW: trHowIdx = trHowIdx ? 0 : 1; break;
        case TR_ADD: ed_tr_commit(); break;
        case TR_BACK: pedirSaidaPasta(); break;
        default: break;
      }
      break;
    default: break;
  }
}
static void eventoSubEditor(const SDL_Event *e) {
  switch (edSubVista) {
    case EDV_PASTA: eventoPastaEditor(e); break;
    case EDV_CATALOGO: eventoCatalogoEditor(e); break;
    case EDV_GENERO: eventoGeneroEditor(e); break;
    case EDV_EMOJI: eventoEmojiEditor(e); break;
    case EDV_TMDB: eventoTmdbEditor(e); break;
    case EDV_TRAKT: eventoTraktEditor(e); break;
    default: break;
  }
}

static void abrirTecladoCampo(int campo) {
  /* Letters in both cases, digits, space and the punctuation names/URLs
     actually use. The shared modal turns the two cases into layers.
     Campos 0/1 = editor da colecao; 2..8 = sub-editor de pasta;
     10..12 = picker TMDB; 20/21 = picker Trakt. */
  const char *ALF_TXT = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 .-_&'!?()";
  const char *ALF_URL = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.:/-_~?=&%#";
  const char *titulo = "", *dica = "", *alf = ALF_TXT, *ini = "";
  int max = 0;
  editorCampo = campo;
  switch (campo) {
    case 0:
      titulo = "Collection name"; dica = "Enter a display name for this collection";
      max = COL_NOME_MAX - 1; ini = editorBuf; break;
    case 1:
      titulo = "Backdrop Image"; dica = "Backdrop image URL (optional)";
      max = (int)sizeof editorBackdrop - 1; alf = ALF_URL; ini = editorBackdrop; break;
    case 2:
      titulo = "Folder Title"; dica = "Folder name";
      max = (int)sizeof edPastaEd.titulo - 1; ini = edPastaEd.titulo; break;
    case 3:
      titulo = "Image URL"; dica = "Cover image URL";
      max = (int)sizeof edPastaEd.cover - 1; alf = ALF_URL; ini = edPastaEd.cover; break;
    case 4:
      titulo = "Focus GIF"; dica = "Animated GIF URL";
      max = (int)sizeof edPastaEd.focusGif - 1; alf = ALF_URL; ini = edPastaEd.focusGif; break;
    case 5:
      titulo = "Hero Backdrop"; dica = "Custom hero backdrop URL";
      max = (int)sizeof edPastaEd.hero - 1; alf = ALF_URL; ini = edPastaEd.hero; break;
    case 6:
      titulo = "Hero Video"; dica = "Custom hero video URL";
      max = (int)sizeof edPastaEd.heroVideo - 1; alf = ALF_URL; ini = edPastaEd.heroVideo; break;
    case 7:
      titulo = "Title Logo"; dica = "Custom title logo URL";
      max = (int)sizeof edPastaEd.logo - 1; alf = ALF_URL; ini = edPastaEd.logo; break;
    case 8:
      titulo = "Emoji"; dica = "";
      max = (int)sizeof edPastaEd.coverEmoji - 1; ini = edPastaEd.coverEmoji; break;
    case 10:
      titulo = "ID or URL"; dica = "ID or URL";
      max = (int)sizeof tmInput - 1; alf = ALF_URL; ini = tmInput; break;
    case 11:
      titulo = "Display Title"; dica = "";
      max = (int)sizeof tmTitulo - 1; ini = tmTitulo; break;
    case 12:
      titulo = "Genres"; dica = "";
      max = (int)sizeof tmFiltroGeneros - 1; ini = tmFiltroGeneros; break;
    case 20:
      titulo = "Trakt list"; dica = "Trakt URL or list ID";
      max = (int)sizeof trInput - 1; alf = ALF_URL; ini = trInput; break;
    case 21:
      titulo = "Display Title"; dica = "Display name";
      max = (int)sizeof trTitulo - 1; ini = trTitulo; break;
    default: break;
  }
  edTecladoRetorno = edSubVista == EDV_PASTA ? edPastaFoco
    : edSubVista == EDV_TMDB ? edTmFoco
    : edSubVista == EDV_TRAKT ? edTrFoco
    : edSubVista == EDV_EMOJI ? edEmojiFoco
    : editorFocus;
  teclado_abrir_com(titulo, dica, max, alf, ini);
  teclado_tipo(TECLADO_TIPO_TEXTO);
  teclado_permitir_vazio(campo >= 2);
}
static void lerTecladoEditor(void) {
  int r;
  if (!editorMode) return;
  r = teclado_resultado();
  if (r == TECLADO_PRONTO) {
    const char *t = teclado_texto();
    switch (editorCampo) {
      case 0: snprintf(editorBuf, sizeof editorBuf, "%s", t); editorUsarOriginal = 0; break;
      case 1: snprintf(editorBackdrop, sizeof editorBackdrop, "%s", t); break;
      case 2: snprintf(edPastaEd.titulo, sizeof edPastaEd.titulo, "%s", t); break;
      case 3: snprintf(edPastaEd.cover, sizeof edPastaEd.cover, "%s", t); break;
      case 4: snprintf(edPastaEd.focusGif, sizeof edPastaEd.focusGif, "%s", t); break;
      case 5: snprintf(edPastaEd.hero, sizeof edPastaEd.hero, "%s", t); break;
      case 6: snprintf(edPastaEd.heroVideo, sizeof edPastaEd.heroVideo, "%s", t); break;
      case 7: snprintf(edPastaEd.logo, sizeof edPastaEd.logo, "%s", t); break;
      case 8:
        snprintf(edPastaEd.coverEmoji, sizeof edPastaEd.coverEmoji, "%s", t);
        if (t[0]) edPastaEd.cover[0] = 0;
        break;
      case 10: snprintf(tmInput, sizeof tmInput, "%s", t); break;
      case 11: snprintf(tmTitulo, sizeof tmTitulo, "%s", t); break;
      case 12: snprintf(tmFiltroGeneros, sizeof tmFiltroGeneros, "%s", t); break;
      case 20: snprintf(trInput, sizeof trInput, "%s", t); break;
      case 21: snprintf(trTitulo, sizeof trTitulo, "%s", t); break;
      default: break;
    }
  }
  if (r == TECLADO_PRONTO || r == TECLADO_CANCELOU) {
    if (edSubVista == EDV_PASTA) { edPastaFoco = edTecladoRetorno; edf_garantir_visivel(); }
    else if (edSubVista == EDV_TMDB) edTmFoco = edTecladoRetorno;
    else if (edSubVista == EDV_TRAKT) edTrFoco = edTecladoRetorno;
    else if (edSubVista == EDV_EMOJI && editorCampo == 8 && r == TECLADO_PRONTO && edPastaEd.coverEmoji[0]) {
      edf_voltar_main_pasta(edf_idx_de(EDF_EMOJI_PICK, -1, -1));
    }
    else if (edSubVista == EDV_EMOJI) edEmojiFoco = edTecladoRetorno;
    else editorFocus = editorCampo == 1 ? 1 : 0;
  }
}
static void cicloViewEditor(int delta) {
  editorView = (editorView + delta + 3) % 3;
  if (editorView != 0 && ed_resolve(editorFocus, NULL) == EDK_FORMA && editorFocus > 5)
    editorFocus = 4;   // a linha Show "All" Tab sumiu: volta ao View Mode
}
static int ed_pasta_no_draft(const char *id) {
  int i;
  for (i = 0; i < editorNPastas; i++) if (!strcmp(editorPastas[i].id, id)) return 1;
  return 0;
}
static void abrirPastaDoEditor(int entry);
static void abrirPastaNova(void);
static void salvarEditor(void) {
  static unsigned seqAdd;
  char chaveSnap[COLECOESUI_KEY_SIZE];
  int i, j, salvoNovo = editorNovo;
  if (!ed_pode_salvar()) return;   // Save desabilitado no oficial: OK nao faz nada
  if (editorNovo) {
    if (!col_local_criar(editorKey, editorBuf)) { editorFocus = 0; return; }
  } else if (editorUsarOriginal) {
    if (col_local_tem(editorKey)) col_local_renomear(editorKey, editorTituloOriginal);
    else col_nome_restaurar(editorKey);
  } else if (col_local_tem(editorKey)) {
    if (!col_local_renomear(editorKey, editorBuf)) { editorFocus = 0; return; }
  } else if (!col_nome_editar(editorKey, editorBuf)) { editorFocus = 0; return; }
  /* Pastas originais removidas do draft ganham a lapide local. */
  for (i = 0; i < editorNPastasOrig; i++)
    if (!ed_pasta_no_draft(editorPastasOrig[i]))
      col_local_pasta_remover(editorKey, editorPastasOrig[i]);
  /* Pastas do sub-editor (#25): nova entra como registro local com id unico
     neste grupo; editada SOBREPOE o registro da origem (mesmo id, sombra em
     aplicarLocal — ver col_local_pasta_substituir). Sem edicao, sem chamada:
     o snapshot da conta continua valendo byte a byte. */
  for (i = 0; i < editorNPastas; i++) {
    ColFolder copia;
    static ColSource bufFontes[COL_SOURCE_MAX];
    EdPasta *e = &editorPastas[i];
    if (e->adicionada) {
      char novoId[96];
      snprintf(novoId, sizeof novoId, "%s", e->id);
      for (j = 0; j < 1000; j++) {
        const ColFolder *ex = NULL;
        int k, n = col_n();
        for (k = 0; k < n; k++) {
          const ColFolder *g = col_folder(k);
          if (g && !strcmp(g->groupId, editorKey) && !strcmp(g->id, novoId)) { ex = g; break; }
        }
        if (!ex) break;
        snprintf(novoId, sizeof novoId, "%s-%u", e->id, ++seqAdd);
      }
      snprintf(e->id, sizeof e->id, "%s", novoId);
      edp_para_colfolder(e, &copia, bufFontes);
      col_local_pasta_adicionar(&copia);
    } else if (e->editada) {
      edp_para_colfolder(e, &copia, bufFontes);
      col_local_pasta_substituir(editorKey, e->id, &copia);
    }
  }
  /* Ordem do draft: move cada pasta ate a posicao dela, um passo por vez. */
  snprintf(chaveSnap, sizeof chaveSnap, "collection_%s", editorKey);
  for (i = 0; i < editorNPastas; i++) {
    int pos = i, tent;
    for (tent = 0; tent < 4 + editorNPastas * 2; tent++) {
      static int ix[COL_MAX];
      int n = col_grupo_chave(chaveSnap, ix, COL_MAX), p = -1;
      for (j = 0; j < n; j++) {
        const ColFolder *g = col_folder(ix[j]);
        if (g && !strcmp(g->id, editorPastas[i].id)) { p = j; break; }
      }
      if (p < 0 || p <= pos) break;
      if (!col_local_mover_pasta(editorKey, editorPastas[i].id, -1)) break;
    }
  }
  col_forma_local_definir(editorKey, editorForma);   // formato do bloco (25)
  col_local_pin_definir(editorKey, editorPin);       // pin local (25)
  col_local_disp_definir(editorKey, editorBackdrop, editorGlow, editorView, editorShowAll);
  ed_fechar();
  build();
  focusOnNew = 0;
  focus = 0;   // fallback: nunca deixar o cursor num cartao arbitrario pos-rebuild
  for (i = 0; i < ngroups; i++)
    if (!strcmp(grupoIds[i], editorKey) || (salvoNovo && !strcmp(keys[i], chaveSnap))) { focus = i; break; }
  keepVisible(focus, ngroups);
  actionSel = ACAO_REORDER;
}
/* Cancelar/sair do editor: com mudancas, o dialogo oficial de nao-salvo
   (Save primeiro quando da para salvar; senao so Cancel = descartar). */
static void pedirSaidaEditor(void) {
  if (edSubVista) { pedirSaidaPasta(); return; }
  if (editorDlg) { editorDlg = EDLG_NENHUM; return; }
  if (editorReordena >= 0) {
    int mv = editorReordena;
    memcpy(editorPastas, editorPastasSalvo, sizeof editorPastas);
    editorNPastas = editorNPastasReord;
    editorReordena = -1;
    editorFocus = ed_base_pastas() + mv * 3;
    ed_garantir_visivel();
    return;
  }
  if (ed_sujo()) { editorDlg = EDLG_SALVAR; editorDlgFoco = 0; return; }
  ed_fechar();
}
static void apagarPastaDoDraft(int idx) {
  int i;
  ColSource *fontesRemovida;
  if (idx < 0 || idx >= editorNPastas) return;
  fontesRemovida = editorPastas[idx].fontes;
  for (i = idx + 1; i < editorNPastas; i++) editorPastas[i - 1] = editorPastas[i];
  editorNPastas--;
  memset(&editorPastas[editorNPastas], 0, sizeof editorPastas[0]);
  free(fontesRemovida);
  editorDlg = EDLG_NENHUM;
  editorFocus = ed_base_pastas() + editorNPastas * 3;   // oficial: foco no Add Folder
  ed_garantir_visivel();
}
static void moverPastaDraft(int delta) {
  int j = editorReordena + delta;
  EdPasta t;
  if (editorReordena < 0 || j < 0 || j >= editorNPastas) return;
  t = editorPastas[editorReordena];
  editorPastas[editorReordena] = editorPastas[j];
  editorPastas[j] = t;
  editorReordena = j;
  editorFocus = ed_base_pastas() + j * 3;
  ed_garantir_visivel();
}
void colecoesui_evento(const SDL_Event *e) {
  if (!opened || e->type != SDL_KEYDOWN) return;
  lerTecladoEditor();
  if (editorMode) {
    int pastaIdx = -1, kind;
    if (teclado_aberto()) { teclado_evento(e); return; }
    /* Dialogo do editor (nao-salvo / apagar pasta): botoes em sequencia. */
    if (editorDlg) {
      int nBotoes = (editorDlg == EDLG_SALVAR && !ed_pode_salvar()) ? 1
        : (editorDlg == EDLG_SALVAR_PASTA && edPastaEd.nFontes < 1) ? 1 : 2;
      switch (e->key.keysym.sym) {
        case SDLK_AC_BACK: case SDLK_ESCAPE: case SDLK_BACKSPACE:
          editorDlg = EDLG_NENHUM; break;
        case SDLK_UP: case SDLK_DOWN: case SDLK_LEFT: case SDLK_RIGHT:
          if (nBotoes > 1) editorDlgFoco = editorDlgFoco ? 0 : 1;
          break;
        case SDLK_RETURN: case SDLK_KP_ENTER:
          if (e->key.repeat) break;
          if (editorDlg == EDLG_APAGAR_PASTA) {
            if (!editorDlgFoco) apagarPastaDoDraft(editorDlgPasta);
            else editorDlg = EDLG_NENHUM;
          } else if (editorDlg == EDLG_APAGAR_PASTA_ED) {
            if (!editorDlgFoco) edf_apagar_confirmado();
            else editorDlg = EDLG_NENHUM;
          } else if (editorDlg == EDLG_SALVAR_PASTA) {
            editorDlg = EDLG_NENHUM;
            if (!editorDlgFoco && edPastaEd.nFontes > 0) edf_salvar();
            else edf_cancelar();
          } else if (!editorDlgFoco && ed_pode_salvar()) {
            editorDlg = EDLG_NENHUM;
            salvarEditor();
          } else {
            ed_fechar();   // Cancel do dialogo nao-salvo descarta (key "discard")
          }
          break;
        default: break;
      }
      return;
    }
    /* Sub-editor de pasta e pickers (#25): precedencia depois dos dialogos. */
    if (edSubVista) { eventoSubEditor(e); return; }
    /* Reorder de pasta no draft: Up/Down movem, OK termina, Back cancela. */
    if (editorReordena >= 0) {
      switch (e->key.keysym.sym) {
        case SDLK_UP: moverPastaDraft(-1); break;
        case SDLK_DOWN: moverPastaDraft(1); break;
        case SDLK_AC_BACK: case SDLK_ESCAPE: case SDLK_BACKSPACE:
          pedirSaidaEditor(); break;
        case SDLK_RETURN: case SDLK_KP_ENTER:
          if (!e->key.repeat) {
            int mv = editorReordena;
            editorReordena = -1;
            editorFocus = ed_base_pastas() + mv * 3;   // Done devolve ao reorder da pasta movida
            ed_garantir_visivel();
          }
          break;
        default: break;
      }
      return;
    }
    kind = ed_resolve(editorFocus, &pastaIdx);
    switch (e->key.keysym.sym) {
      case SDLK_AC_BACK: case SDLK_ESCAPE: case SDLK_BACKSPACE:
        pedirSaidaEditor(); break;
      case SDLK_UP:
        if (editorFocus > 0) { editorFocus--; ed_garantir_visivel(); }
        break;
      case SDLK_DOWN:
        if (editorFocus + 1 < ed_total()) { editorFocus++; ed_garantir_visivel(); }
        break;
      case SDLK_LEFT:
        if (kind == EDK_FORMA) cicloFormaEditor(-1);
        else if (kind == EDK_PIN) editorPin = !editorPin;
        else if (kind == EDK_GLOW) editorGlow = !editorGlow;
        else if (kind == EDK_SHOWALL) editorShowAll = !editorShowAll;
        else if (kind == EDK_VIEW) cicloViewEditor(-1);
        else if (editorFocus > 0) { editorFocus--; ed_garantir_visivel(); }
        break;
      case SDLK_RIGHT:
        if (kind == EDK_FORMA) cicloFormaEditor(1);
        else if (kind == EDK_PIN) editorPin = !editorPin;
        else if (kind == EDK_GLOW) editorGlow = !editorGlow;
        else if (kind == EDK_SHOWALL) editorShowAll = !editorShowAll;
        else if (kind == EDK_VIEW) cicloViewEditor(1);
        else if (editorFocus + 1 < ed_total()) { editorFocus++; ed_garantir_visivel(); }
        break;
      case SDLK_RETURN: case SDLK_KP_ENTER:
        if (e->key.repeat) break;
        switch (kind) {
          case EDK_TITULO: abrirTecladoCampo(0); break;
          case EDK_BACKDROP: abrirTecladoCampo(1); break;
          case EDK_PIN: editorPin = !editorPin; break;
          case EDK_GLOW: editorGlow = !editorGlow; break;
          case EDK_SHOWALL: editorShowAll = !editorShowAll; break;
          case EDK_VIEW: cicloViewEditor(1); break;
          case EDK_FORMA: cicloFormaEditor(1); break;
          case EDK_ORIGINAL:
            /* Draft: volta ao titulo do snapshot; a lapide so grava no Save. */
            editorUsarOriginal = 1;
            if (editorTituloOriginal[0]) snprintf(editorBuf, sizeof editorBuf, "%s", editorTituloOriginal);
            break;
          case EDK_REORDER:
            memcpy(editorPastasSalvo, editorPastas, sizeof editorPastas);
            editorNPastasReord = editorNPastas;
            editorReordena = pastaIdx;
            ed_garantir_visivel();
            break;
          case EDK_EDIT: abrirPastaDoEditor(pastaIdx); break;
          case EDK_DELETE:
            editorDlg = EDLG_APAGAR_PASTA; editorDlgPasta = pastaIdx; editorDlgFoco = 0;
            break;
          case EDK_ADD: abrirPastaNova(); break;
          case EDK_SAVE: salvarEditor(); break;
          case EDK_BACK: pedirSaidaEditor(); break;
          default: break;
        }
        break;
      default: break;
    }
    return;
  }
  if (col_revisao() != collectionRevision) { build(); return; }
  /* Dialogo de apacao: sozinho na tela ate confirmar ou cancelar. */
  if (deleteMode) {
    switch (e->key.keysym.sym) {
      case SDLK_AC_BACK: case SDLK_ESCAPE: case SDLK_BACKSPACE:
        deleteMode = 0; break;
      case SDLK_UP: case SDLK_DOWN: case SDLK_LEFT: case SDLK_RIGHT:
        deleteFocus = deleteFocus ? 0 : 1; break;
      case SDLK_RETURN: case SDLK_KP_ENTER:
        if (e->key.repeat) break;
        deleteMode = 0;
        if (!deleteFocus) {
          col_local_apagar(deleteChave);
          focusOnNew = 1;   // oficial: apos apagar, o foco volta para "+ New Collection"
          actionSel = ACAO_REORDER;
        }
        break;
      default: break;
    }
    return;
  }
  /* Sessao de reorder: Up/Down movem, Left/Right ignorados, OK confirma. */
  if (reorderMode) {
    switch (e->key.keysym.sym) {
      case SDLK_UP: moverReorder(-1); break;
      case SDLK_DOWN: moverReorder(1); break;
      case SDLK_AC_BACK: case SDLK_ESCAPE: case SDLK_BACKSPACE:
        cancelarReorder(); keepVisible(focus, ngroups); break;
      case SDLK_RETURN: case SDLK_KP_ENTER:
        if (!e->key.repeat) confirmarReorder();
        break;
      default: break;
    }
    return;
  }
  switch (e->key.keysym.sym) {
    case SDLK_AC_BACK: case SDLK_ESCAPE: case SDLK_BACKSPACE:
      if(folderMode){folderMode=0;keepVisible(focus,ngroups);} else leave=1; break;
    case SDLK_UP:
      if(folderMode){if(folderFocus>0)folderFocus--;keepVisible(folderFocus,nFolders);}
      else if(focusOnNew){ /* ja esta no topo */ }
      else if(focus>0){focus--;keepVisible(focus,ngroups);}
      else { focusOnNew = 1; scrollY = 0; }
      break;
    case SDLK_DOWN:
      if(folderMode){if(folderFocus+1<nFolders)folderFocus++;keepVisible(folderFocus,nFolders);}
      else if(focusOnNew){
        if(ngroups){ focusOnNew = 0; if(focus >= ngroups) focus = 0;
          actionSel = ACAO_REORDER; keepVisible(focus,ngroups); }
      }
      else if(focus+1<ngroups){focus++;keepVisible(focus,ngroups);}
      break;
    case SDLK_LEFT:
      if (!folderMode && !focusOnNew && actionSel > ACAO_REORDER) actionSel--;
      break;
    case SDLK_RIGHT:
      if (!folderMode && !focusOnNew && actionSel < ACAO_DELETE) actionSel++;
      break;
    case SDLK_RETURN: case SDLK_KP_ENTER:
      if (e->key.repeat) break;
      if (folderMode) {
        if (folderFocus<nFolders) {
          const ColFolder *f=col_folder(folders[folderFocus]); if(f) vertudo_colecao(f);
        }
      } else if (focusOnNew) {
        abrirEditorNovo();
      } else if (ngroups && actionSel == ACAO_REORDER) {
        iniciarReorder();
      } else if (ngroups && actionSel == ACAO_EDIT) {
        abrirEditor();
      } else if (ngroups && actionSel == ACAO_DELETE) {
        abrirDialogoApagar();
      }
      break;
    default: break;
  }
}

static void desenharDialogoEditor(void);
static void ed_chevron(float cx, float cy) {
  traco(cx - 6, cy - 10, cx + 6, cy, 3.0f, C_SEC, C_SEC, C_SEC);
  traco(cx + 6, cy, cx - 6, cy + 10, 3.0f, C_SEC, C_SEC, C_SEC);
}
static void ed_linha_fundo(float x, float y, float w, int focado) {
  float bg = focado ? C_FOCUS : C_CARD;
  gfx_cor((GfxRect){x, y, w, ED_LINHA_H}, 20.0f / ED_LINHA_H, bg, bg, bg, 1);
  if (focado) gfx_anel((GfxRect){x, y, w, ED_LINHA_H}, 20.0f / ED_LINHA_H, 2, 1, 1, 1, 1);
}
static void ed_rotulo(float x, float y, const char *s) {
  TxtLinha t = txt_linha(TXT_V2_SEG, s, 255, 255, 255, 255);
  txt_desenhar_alpha(t, x + 32, y + 23, 1);
}
static void ed_valor(float x, float y, const char *s, int placeholder) {
  int c = placeholder ? 140 : 179;
  TxtLinha t = txt_linha(TXT_V2_24, s, c, c, c, 255);
  txt_desenhar_alpha(t, x + 32, y + 62, 1);
}
static void ed_switch(float x, float y, float w, int ligado) {
  float sw = 72, sh = 40, sx = x + w - 32 - sw, sy = y + (ED_LINHA_H - sh) * .5f;
  float r, g, b;
  TxtLinha t;
  if (ligado) { r = .125f; g = .271f; b = .400f; }        /* rgba(30,136,229,.35) sobre o cartao, medido */
  else { r = g = b = .235f; }                              /* branco .12 sobre o cartao, medido */
  gfx_cor((GfxRect){sx, sy, sw, sh}, .5f, r, g, b, 1);
  t = txt_linha(TXT_V2_18, ligado ? "On" : "Off", ligado ? 245 : 179, ligado ? 245 : 179, ligado ? 245 : 179, 255);
  txt_desenhar_alpha(t, sx + (sw - t.w) * .5f, sy + (sh - t.h) * .5f, 1);
}
/* Form row (components-63 .collections-form-row): 120 tall, radius 20,
   padding 24/32, label 26/600 over a 22px value or 20px description. */
static void ed_linha_texto(float x, float y, float w, int focado, const char *rotulo, const char *valor, const char *placeholder) {
  ed_linha_fundo(x, y, w, focado);
  ed_rotulo(x, y, rotulo);
  ed_valor(x, y, valor && valor[0] ? valor : placeholder, !(valor && valor[0]));
  ed_chevron(x + w - 48, y + ED_LINHA_H * .5f);
}
static void ed_linha_switch(float x, float y, float w, int focado, const char *rotulo, const char *desc, int ligado) {
  ed_linha_fundo(x, y, w, focado);
  ed_rotulo(x, y, rotulo);
  if (desc && desc[0]) {
    TxtLinha t = txt_linha(TXT_V2_18, desc, 179, 179, 179, 255);
    txt_desenhar_alpha(t, x + 32, y + 66, 1);
  }
  ed_switch(x, y, w, ligado);
}
static void ed_linha_botao(float x, float y, float w, int focado, const char *rotulo) {
  ed_linha_fundo(x, y, w, focado);
  { TxtLinha t = txt_linha(TXT_V2_SEG, rotulo, 255, 255, 255, 255);
    txt_desenhar_alpha(t, x + 32, y + (ED_LINHA_H - t.h) * .5f, 1); }
  ed_chevron(x + w - 48, y + ED_LINHA_H * .5f);
}
static void glifoReorder(float cx, float cy, float r, float g, float b);
static void glifoPapel(float cx, float cy, float r, float g, float b);
/* ---- Desenho do sub-editor de pasta e dos pickers (#25) ---- */
static void ed_preview(float x, float y, float w, float h, const char *url) {
  GLuint t;
  gfx_cor((GfxRect){x, y, w, h}, 16.0f / (h > 0 ? h : 1), C_CARD, C_CARD, C_CARD, 1);
  t = url && url[0] ? tex_obter(url) : 0;
  if (t) gfx_textura((GfxRect){x, y, w, h}, t);
}
static void glifoFechar(float cx, float cy, float r, float g, float b) {
  traco(cx - 11, cy - 11, cx + 11, cy + 11, 5.0f, r, g, b);
  traco(cx - 11, cy + 11, cx + 11, cy - 11, 5.0f, r, g, b);
}
enum { EDF_ACAO_EDIT = 0, EDF_ACAO_REORDER, EDF_ACAO_REMOVE };
static void botaoAcaoFonte(float bx, float by, int qual, int focado) {
  float r = C_SEC, g = C_SEC, b = C_SEC;
  if (focado) {
    r = g = b = .961f;
    if (qual == EDF_ACAO_REMOVE) { r = .812f; g = .4f; b = .475f; }
    gfx_cor((GfxRect){bx, by, 88, 80}, 20.0f / 80.0f, C_FOCUS, C_FOCUS, C_FOCUS, 1);
    gfx_anel((GfxRect){bx, by, 88, 80}, 20.0f / 80.0f, 2, 1, 1, 1, 1);
  }
  if (qual == EDF_ACAO_EDIT) glifoPapel(bx + 44, by + 40, r, g, b);
  else if (qual == EDF_ACAO_REORDER) glifoReorder(bx + 44, by + 40, r, g, b);
  else glifoFechar(bx + 44, by + 40, r, g, b);
}
static float edf_foc_h(void) { return ED_LINHA_H; }
static void edf_linha_switch_compacto(float x, float y, float w, int focado, int ligado) {
  float bg = focado ? C_FOCUS : C_CARD;
  TxtLinha t = txt_linha(TXT_V2_SEG, "Play GIF on Focus", 255, 255, 255, 255);
  gfx_cor((GfxRect){x, y, w, EDF_TOGGLE_H}, 20.0f / EDF_TOGGLE_H, bg, bg, bg, 1);
  if (focado) gfx_anel((GfxRect){x, y, w, EDF_TOGGLE_H}, 20.0f / EDF_TOGGLE_H, 2, 1, 1, 1, 1);
  txt_desenhar_alpha(t, x + 32, y + (EDF_TOGGLE_H - t.h) * .5f, 1);
  ed_switch(x, y + (EDF_TOGGLE_H - ED_LINHA_H) * .5f, w, ligado);
}
static void desenharPastaEditor(Uint32 agora, float dt) {
  float x = 96, y = 48, w = NV_TELA_W - 208, cy;
  int i, modo;
  gfx_cor((GfxRect){0, 0, NV_TELA_W, NV_TELA_H}, 0, C_BG, C_BG, C_BG, 1);
  { TxtLinha t = txt_linha(TXT_V2_TIT, edPastaNova ? "New Folder" : "Edit Folder", 255, 255, 255, 255); txt_desenhar_alpha(t, x, y, 1); }
  gfx_recorte(x, EDF_TOPO, w, NV_TELA_H - EDF_TOPO);
  cy = EDF_TOPO - edPastaScroll;
  modo = edf_cover_modo(&edPastaEd);
#define EDF_FOCV(k) (edPastaFoco == edf_idx_de((k), -1, -1))
  ed_linha_texto(x, cy, w, EDF_FOCV(EDF_TITULO), "Folder Title", edPastaEd.titulo, "Folder name"); cy += ED_LINHA_PITCH;
  ed_linha_texto(x, cy, w, EDF_FOCV(EDF_COVER_MODO), "Cover", edf_cover_modo_rotulo(modo), ""); cy += ED_LINHA_PITCH;
  if (modo == 1) {
    char buf[160];
    snprintf(buf, sizeof buf, "Emoji: %s", edPastaEd.coverEmoji[0] ? edPastaEd.coverEmoji : "—");
    ed_linha_botao(x, cy, w, EDF_FOCV(EDF_EMOJI_PICK), buf); cy += ED_LINHA_PITCH;
  } else if (modo == 2) {
    ed_linha_texto(x, cy, w, EDF_FOCV(EDF_COVER_URL), "Image URL", edPastaEd.cover, "Cover image URL"); cy += ED_LINHA_PITCH;
    if (edPastaEd.cover[0]) { ed_preview(x, cy, w * .55f, EDF_PREVIEW_COVER, edPastaEd.cover); cy += EDF_PREVIEW_COVER + 16; }
  }
  ed_linha_texto(x, cy, w, EDF_FOCV(EDF_FOCUS_GIF), "Focus GIF", edPastaEd.focusGif, "Animated GIF URL (plays only while focused)"); cy += ED_LINHA_PITCH;
  edf_linha_switch_compacto(x, cy, w, EDF_FOCV(EDF_FOCUS_GIF_ON), edPastaEd.focusGifOn); cy += EDF_TOGGLE_PITCH;
  ed_linha_texto(x, cy, w, EDF_FOCV(EDF_HERO_URL), "Hero Backdrop (Modern Home)", edPastaEd.hero, "Custom hero backdrop URL (optional)"); cy += ED_LINHA_PITCH;
  if (edPastaEd.hero[0]) { ed_preview(x, cy, w, EDF_PREVIEW_BACKDROP, edPastaEd.hero); cy += EDF_PREVIEW_BACKDROP + 16; }
  ed_linha_texto(x, cy, w, EDF_FOCV(EDF_HERO_VIDEO), "Hero Video (Modern Home)", edPastaEd.heroVideo, "Custom hero video URL (optional)"); cy += ED_LINHA_PITCH;
  ed_linha_texto(x, cy, w, EDF_FOCV(EDF_LOGO_URL), "Title Logo (Modern Home)", edPastaEd.logo, "Custom title logo URL (optional)"); cy += ED_LINHA_PITCH;
  if (edPastaEd.logo[0]) { ed_preview(x, cy, w * .55f, EDF_PREVIEW_LOGO, edPastaEd.logo); cy += EDF_PREVIEW_LOGO + 16; }
  ed_linha_texto(x, cy, w, EDF_FOCV(EDF_TILE_SHAPE), "Tile Shape", formaNomeEditor(edPastaEd.forma), ""); cy += ED_LINHA_PITCH;
  ed_linha_switch(x, cy, w, EDF_FOCV(EDF_HIDE_TITLE), "Hide Title", "Only show the cover image", edPastaEd.hideTitle); cy += ED_LINHA_PITCH;
  cy += 16;
  {
    TxtLinha t = txt_linha(TXT_V2_SEG, "Sources", 255, 255, 255, 255);
    char meta[64];
    TxtLinha m;
    snprintf(meta, sizeof meta, "%d source(s)", edPastaEd.nFontes);
    txt_desenhar_alpha(t, x, cy + 4, 1);
    m = txt_linha(TXT_V2_18, meta, 140, 140, 140, 255);
    txt_desenhar_alpha(m, x + w - m.w, cy + 10, 1);
  }
  cy += 34 + 16;
  for (i = 0; i < edPastaEd.nFontes; i++) {
    const ColSource *s = &edPastaEd.fontes[i];
    char rot[256], sub[256], base[256];
    float rightEdge = x + w - 24, by = cy + (ED_CARD_H - 80) * .5f;
    gfx_cor((GfxRect){x, cy, w, ED_CARD_H}, 20.0f / ED_CARD_H, C_CARD, C_CARD, C_CARD, 1);
    ed_src_rotulo(s, rot, sizeof rot);
    { TxtLinha t = txt_linha(TXT_V2_SEG, rot, 255, 255, 255, 255); txt_desenhar_alpha(t, x + 32, cy + 20, 1); }
    ed_src_subtitulo(s, base, sizeof base);
    snprintf(sub, sizeof sub, "%s", base);
    if (!s->prov[0] && s->genre[0]) {
      size_t ln = strlen(sub);
      snprintf(sub + ln, sizeof sub - ln, " · %s", s->genre);
    }
    if (!s->prov[0] && s->addonId[0] && addons_n() > 0 && !addons_nome_por_id(s->addonId)[0]) {
      size_t ln = strlen(sub);
      snprintf(sub + ln, sizeof sub - ln, " · Addon not installed: %s", s->addonId);
    }
    { TxtLinha t = txt_linha(TXT_V2_18, sub, 179, 179, 179, 255); txt_desenhar_alpha(t, x + 32, cy + 54, 1); }
    if (edSrcReordena >= 0) {
      if (i == edSrcReordena) {
        TxtLinha t = txt_linha(TXT_V2_28, "Done", 245, 245, 245, 255);
        float bw2 = 24 + 36 + 10 + t.w + 24, bx2 = rightEdge - bw2;
        gfx_cor((GfxRect){bx2, by, bw2, 80}, 20.0f / 80.0f, C_FOCUS, C_FOCUS, C_FOCUS, 1);
        gfx_anel((GfxRect){bx2, by, bw2, 80}, 20.0f / 80.0f, 2, 1, 1, 1, 1);
        gfx_icone((GfxRect){bx2 + 24, by + 22, 36, 36}, "aj_check", .961f, .961f, .961f, 1.0f);
        txt_desenhar_alpha(t, bx2 + 24 + 36 + 10, by + (80 - t.h) * .5f, 1);
      }
    } else {
      float bx = rightEdge - 88;
      botaoAcaoFonte(bx, by, EDF_ACAO_REMOVE, edPastaFoco == edf_idx_de(EDF_SRC_REMOVE, i, 2));
      bx -= 100;
      botaoAcaoFonte(bx, by, EDF_ACAO_REORDER, edPastaFoco == edf_idx_de(EDF_SRC_REORDER, i, 1));
      if (edSrcPodeEdit[i]) {
        bx -= 100;
        botaoAcaoFonte(bx, by, EDF_ACAO_EDIT, edPastaFoco == edf_idx_de(EDF_SRC_EDIT, i, 0));
      }
    }
    cy += ED_CARD_PITCH;
  }
  ed_linha_botao(x, cy, w, EDF_FOCV(EDF_ADD_CATALOG), "Add Catalog"); cy += ED_LINHA_PITCH;
  ed_linha_botao(x, cy, w, EDF_FOCV(EDF_ADD_TMDB), "Add TMDB Source"); cy += ED_LINHA_PITCH;
  ed_linha_botao(x, cy, w, EDF_FOCV(EDF_ADD_TRAKT), "Add Trakt List"); cy += ED_LINHA_PITCH;
  {
    int focado = EDF_FOCV(EDF_SAVE);
    TxtLinha t = txt_linha(TXT_V2_SEG, "Save", focado ? 245 : 200, focado ? 245 : 200, focado ? 245 : 200, 255);
    if (focado) gfx_cor((GfxRect){x, cy, w, ED_LINHA_H}, 20.0f / ED_LINHA_H, C_FOCUS, C_FOCUS, C_FOCUS, 1);
    else gfx_cor((GfxRect){x, cy, w, ED_LINHA_H}, 20.0f / ED_LINHA_H, .068f, .171f, .262f, 1);
    if (focado) gfx_anel((GfxRect){x, cy, w, ED_LINHA_H}, 20.0f / ED_LINHA_H, 2, 1, 1, 1, 1);
    txt_desenhar_alpha(t, x + (w - t.w) * .5f, cy + (ED_LINHA_H - t.h) * .5f, 1);
  }
  cy += ED_LINHA_PITCH;
  {
    int focado = EDF_FOCV(EDF_DELETE);
    TxtLinha t = txt_linha(TXT_V2_SEG, "Delete",
                           focado ? 207 : 255, focado ? 102 : 255, focado ? 121 : 255, 255);
    gfx_cor((GfxRect){x, cy, w, ED_LINHA_H}, 20.0f / ED_LINHA_H,
            focado ? C_FOCUS : C_CARD, focado ? C_FOCUS : C_CARD, focado ? C_FOCUS : C_CARD, 1);
    if (focado) gfx_anel((GfxRect){x, cy, w, ED_LINHA_H}, 20.0f / ED_LINHA_H, 2, 1, 1, 1, 1);
    txt_desenhar_alpha(t, x + 32, cy + (ED_LINHA_H - t.h) * .5f, 1);
    ed_chevron(x + w - 48, cy + ED_LINHA_H * .5f);
  }
  cy += ED_LINHA_PITCH;
  ed_linha_botao(x, cy, w, EDF_FOCV(EDF_BACK), "Back");
#undef EDF_FOCV
  gfx_sem_recorte();
  if (teclado_aberto()) { teclado_atualizar(dt, agora); teclado_desenhar(agora); }
  if (editorDlg) desenharDialogoEditor();
  (void)edf_foc_h;
}
static void ed_linha_picker(float x, float y, float w, int focado, int marcado,
                            const char *rotulo, const char *desc) {
  ed_linha_fundo(x, y, w, focado);
  if (marcado) {
    TxtLinha t = txt_linha(TXT_V2_28, "✓", 179, 179, 179, 255);
    txt_desenhar_alpha(t, x + 32, y + 24, 1);
  }
  ed_rotulo(x + 56, y, rotulo);
  if (desc && desc[0]) {
    TxtLinha t = txt_linha(TXT_V2_18, desc, 179, 179, 179, 255);
    txt_desenhar_alpha(t, x + 88, y + 66, 1);
  }
}
static void desenharCatalogoEditor(void) {
  float x = 96, y = 48, w = NV_TELA_W - 208, cy;
  int i;
  gfx_cor((GfxRect){0, 0, NV_TELA_W, NV_TELA_H}, 0, C_BG, C_BG, C_BG, 1);
  { TxtLinha t = txt_linha(TXT_V2_TIT, "Select Catalogs", 255, 255, 255, 255); txt_desenhar_alpha(t, x, y, 1); }
  ed_picker_garantir(edCatFoco, &edPickerScroll);
  gfx_recorte(x, ED_TOPO, w, NV_TELA_H - ED_TOPO);
  cy = ED_TOPO - edPickerScroll;
  if (!edNCats) {
    TxtLinha t = txt_linha(TXT_V2_28, "No catalogs available", 179, 179, 179, 255);
    txt_desenhar_alpha(t, x, cy + 8, 1);
  }
  for (i = 0; i < edNCats; i++) {
    ColSource probe;
    char desc[256];
    memset(&probe, 0, sizeof probe);
    snprintf(probe.type, sizeof probe.type, "%s", edCats[i].type);
    snprintf(probe.catId, sizeof probe.catId, "%s", edCats[i].catId);
    snprintf(probe.addonId, sizeof probe.addonId, "%s", edCats[i].addonId);
    snprintf(desc, sizeof desc, "%s · %s", edCats[i].addonNome, edCats[i].type);
    ed_linha_picker(x, cy, w, i == edCatFoco, edf_catalogo_marcado(&probe, NULL),
                    edCats[i].nome[0] ? edCats[i].nome : edCats[i].catId, desc);
    cy += ED_LINHA_PITCH;
  }
  ed_linha_botao(x, cy, w, edCatFoco == edNCats, "Done");
  gfx_sem_recorte();
}
static void desenharGeneroEditor(void) {
  float x = 96, y = 48, w = NV_TELA_W - 208, cy;
  int i;
  const ColSource *s = (edGeneroIdx >= 0 && edPastaEd.fontes && edGeneroIdx < edPastaEd.nFontes)
    ? &edPastaEd.fontes[edGeneroIdx] : NULL;
  gfx_cor((GfxRect){0, 0, NV_TELA_W, NV_TELA_H}, 0, C_BG, C_BG, C_BG, 1);
  { TxtLinha t = txt_linha(TXT_V2_TIT, "Select Genre", 255, 255, 255, 255); txt_desenhar_alpha(t, x, y, 1); }
  {
    char rot[256];
    TxtLinha t;
    ed_src_rotulo(s, rot, sizeof rot);
    t = txt_linha(TXT_V2_28, rot, 179, 179, 179, 255);
    txt_desenhar_alpha(t, x, y + 88, 1);
  }
  ed_picker_garantir(edGeneroFoco, &edPickerScroll);
  gfx_recorte(x, ED_TOPO, w, NV_TELA_H - ED_TOPO);
  cy = ED_TOPO - edPickerScroll;
  ed_linha_picker(x, cy, w, edGeneroFoco == 0, !s || !s->genre[0], "All genres", ""); cy += ED_LINHA_PITCH;
  for (i = 0; i < edGeneroN; i++) {
    ed_linha_picker(x, cy, w, edGeneroFoco == i + 1, s && !strcmp(s->genre, edGeneroOpts[i]), edGeneroOpts[i], "");
    cy += ED_LINHA_PITCH;
  }
  ed_linha_botao(x, cy, w, edGeneroFoco == edGeneroN + 1, "Back");
  gfx_sem_recorte();
}
static void desenharEmojiEditor(void) {
  float x = 96, y = 48, w = NV_TELA_W - 208, cy;
  int i, cols = 6;
  float gap = 12, cw = (w - gap * (cols - 1)) / cols, ch = 64, pitch = 76;
  gfx_cor((GfxRect){0, 0, NV_TELA_W, NV_TELA_H}, 0, C_BG, C_BG, C_BG, 1);
  { TxtLinha t = txt_linha(TXT_V2_TIT, "Choose Emoji", 255, 255, 255, 255); txt_desenhar_alpha(t, x, y, 1); }
  {
    float t = ED_TOPO + (edEmojiFoco / 6) * pitch;
    if (t - edPickerScroll < ED_TOPO) edPickerScroll = t - ED_TOPO;
    else if (t + ch - edPickerScroll > NV_TELA_H) edPickerScroll = t + ch - NV_TELA_H;
    if (edPickerScroll < 0) edPickerScroll = 0;
  }
  gfx_recorte(x, ED_TOPO, w, NV_TELA_H - ED_TOPO);
  cy = ED_TOPO - edPickerScroll;
  for (i = 0; i < 36; i++) {
    float cx = x + (i % 6) * (cw + gap), cyy = cy + (i / 6) * pitch;
    int foc = i == edEmojiFoco;
    TxtLinha t = txt_linha(TXT_V2_28, EMOJI_OPCOES[i], foc ? 245 : 255, foc ? 245 : 255, foc ? 245 : 255, 255);
    gfx_cor((GfxRect){cx, cyy, cw, ch}, .5f, foc ? C_FOCUS : C_CARD, foc ? C_FOCUS : C_CARD, foc ? C_FOCUS : C_CARD, 1);
    if (foc) gfx_anel((GfxRect){cx, cyy, cw, ch}, .5f, 2, 1, 1, 1, 1);
    txt_desenhar_alpha(t, cx + (cw - t.w) * .5f, cyy + (ch - t.h) * .5f, 1);
  }
  cy += 6 * pitch + 12;
  ed_linha_botao(x, cy, w, edEmojiFoco == 36, "Emoji"); cy += ED_LINHA_PITCH;
  ed_linha_botao(x, cy, w, edEmojiFoco == 37, "None"); cy += ED_LINHA_PITCH;
  ed_linha_botao(x, cy, w, edEmojiFoco == 38, "Back");
  gfx_sem_recorte();
  if (teclado_aberto()) teclado_desenhar(0);
}
static void desenharTmdbEditor(void) {
  float x = 96, y = 48, w = NV_TELA_W - 208, cy;
  int idx, tot = edtm_total();
  gfx_cor((GfxRect){0, 0, NV_TELA_W, NV_TELA_H}, 0, C_BG, C_BG, C_BG, 1);
  { TxtLinha t = txt_linha(TXT_V2_TIT, edSrcEditIdx >= 0 ? "Edit TMDB Source" : "TMDB Sources", 255, 255, 255, 255); txt_desenhar_alpha(t, x, y, 1); }
  if (edPickerErro[0]) {
    TxtLinha t = txt_linha(TXT_V2_28, edPickerErro, 255, 107, 107, 255);
    txt_desenhar_alpha(t, x, y + 88, 1);
  }
  ed_picker_garantir(edTmFoco, &edPickerScroll);
  gfx_recorte(x, ED_TOPO, w, NV_TELA_H - ED_TOPO);
  cy = ED_TOPO - edPickerScroll;
  for (idx = 0; idx < tot; idx++) {
    int preset = -1, kind = edtm_resolve(idx, &preset), foc = idx == edTmFoco;
    switch (kind) {
      case TM_MODO:
        ed_linha_texto(x, cy, w, foc, TMDB_MODOS[idx], idx == tmModoIdx ? "✓" : "", ""); break;
      case TM_PRESET: {
        const EdTmPreset *pr = &TM_PRESETS_ED[preset];
        char rot[256];
        snprintf(rot, sizeof rot, "%s — %s %ld", pr->titulo, ed_tmdb_tipo_rotulo(pr->tipo), pr->id);
        ed_linha_botao(x, cy, w, foc, rot);
        break;
      }
      case TM_INPUT: ed_linha_texto(x, cy, w, foc, "ID or URL", tmInput, "ID or URL"); break;
      case TM_TITULO: ed_linha_texto(x, cy, w, foc, "Display Title", tmTitulo, ""); break;
      case TM_MEDIA: ed_linha_texto(x, cy, w, foc, "Type", ed_media_rotulo_idx(tmBoth, tmMediaTV), ""); break;
      case TM_BOTH: ed_linha_switch(x, cy, w, foc, "Both", "", tmBoth); break;
      case TM_SORT: {
        int ns; const char **sorts = ed_tm_sorts(&ns);
        if (tmSortIdx < 0 || tmSortIdx >= ns) tmSortIdx = 0;
        ed_linha_texto(x, cy, w, foc, "Sort", ed_tm_sort_rotulo(sorts[tmSortIdx]), ""); break;
      }
      case TM_FILTRO: ed_linha_texto(x, cy, w, foc, "Genres", tmFiltroGeneros, ""); break;
      case TM_ADD: ed_linha_botao(x, cy, w, foc, edSrcEditIdx >= 0 ? "Save Source" : "Add Source"); break;
      case TM_BACK: ed_linha_botao(x, cy, w, foc, "Back"); break;
      default: break;
    }
    cy += ED_LINHA_PITCH;
  }
  gfx_sem_recorte();
  if (teclado_aberto()) teclado_desenhar(0);
}
static void desenharTraktEditor(void) {
  float x = 96, y = 48, w = NV_TELA_W - 208, cy;
  int idx;
  gfx_cor((GfxRect){0, 0, NV_TELA_W, NV_TELA_H}, 0, C_BG, C_BG, C_BG, 1);
  { TxtLinha t = txt_linha(TXT_V2_TIT, edSrcEditIdx >= 0 ? "Edit Trakt List" : "Trakt Lists", 255, 255, 255, 255); txt_desenhar_alpha(t, x, y, 1); }
  if (edPickerErro[0]) {
    TxtLinha t = txt_linha(TXT_V2_28, edPickerErro, 255, 107, 107, 255);
    txt_desenhar_alpha(t, x, y + 88, 1);
  }
  ed_picker_garantir(edTrFoco, &edPickerScroll);
  gfx_recorte(x, ED_TOPO, w, NV_TELA_H - ED_TOPO);
  cy = ED_TOPO - edPickerScroll;
  for (idx = 0; idx < 8; idx++) {
    int kind = edtr_resolve(idx), foc = idx == edTrFoco;
    switch (kind) {
      case TR_INPUT: ed_linha_texto(x, cy, w, foc, "Trakt list", trInput, "Trakt URL or list ID"); break;
      case TR_TITULO: ed_linha_texto(x, cy, w, foc, "Display Title", trTitulo, "Display name"); break;
      case TR_MEDIA: ed_linha_texto(x, cy, w, foc, "Type", ed_media_rotulo_idx(trBoth, trMediaTV), ""); break;
      case TR_BOTH: ed_linha_switch(x, cy, w, foc, "Both", "", trBoth); break;
      case TR_SORT: ed_linha_texto(x, cy, w, foc, "Sort", ed_tr_sort_rotulo(TRAKT_SORTS_ED[trSortIdx]), ""); break;
      case TR_HOW: ed_linha_texto(x, cy, w, foc, "Direction", trHowIdx ? "Descending" : "Ascending", ""); break;
      case TR_ADD: ed_linha_botao(x, cy, w, foc, edSrcEditIdx >= 0 ? "Save Source" : "Add Source"); break;
      case TR_BACK: ed_linha_botao(x, cy, w, foc, "Back"); break;
      default: break;
    }
    cy += ED_LINHA_PITCH;
  }
  gfx_sem_recorte();
  if (teclado_aberto()) teclado_desenhar(0);
}
static void desenharEditor(Uint32 agora, float dt) {
  float x = 96, y = 48, w = NV_TELA_W - 208;   /* borda direita 1808 medida na captura */
  float cy;
  int idx = 0, i, pastaIdx = -1, kind;
  gfx_cor((GfxRect){0, 0, NV_TELA_W, NV_TELA_H}, 0, C_BG, C_BG, C_BG, 1);
  { TxtLinha t = txt_linha(TXT_V2_TIT, editorNovo ? "New Collection" : "Edit Collection", 255, 255, 255, 255); txt_desenhar_alpha(t, x, y, 1); }
  { TxtLinha t = txt_linha(TXT_V2_28, "Display", 179, 179, 179, 255); txt_desenhar_alpha(t, x, y + 88, 1); }
  gfx_recorte(x, ED_TOPO, w, NV_TELA_H - ED_TOPO);
  cy = ED_TOPO - editorScroll;
#define ED_FOC(k) (editorFocus == idx && ed_resolve(idx, &pastaIdx) == (k))
  kind = ed_resolve(idx, &pastaIdx);
  ed_linha_texto(x, cy, w, ED_FOC(EDK_TITULO), "Row Title", editorBuf, "Collection name"); cy += ED_LINHA_PITCH; idx++;
  kind = ed_resolve(idx, &pastaIdx);
  ed_linha_texto(x, cy, w, ED_FOC(EDK_BACKDROP), "Backdrop Image", editorBackdrop, "Backdrop image URL (optional)"); cy += ED_LINHA_PITCH; idx++;
  kind = ed_resolve(idx, &pastaIdx);
  ed_linha_switch(x, cy, w, ED_FOC(EDK_PIN), "Pin Above Catalogs",
                  "Show this collection above all regular home catalogs. Multiple pinned collections follow collection creation order.", editorPin); cy += ED_LINHA_PITCH; idx++;
  kind = ed_resolve(idx, &pastaIdx);
  ed_linha_switch(x, cy, w, ED_FOC(EDK_GLOW), "Focus Glow",
                  "Use the native TV glow on this collection's home-screen custom catalog cards", editorGlow); cy += ED_LINHA_PITCH; idx++;
  kind = ed_resolve(idx, &pastaIdx);
  ed_linha_texto(x, cy, w, ED_FOC(EDK_VIEW), "View Mode", VIEW_NOMES[editorView], ""); cy += ED_LINHA_PITCH; idx++;
  if (editorView == 0) {
    kind = ed_resolve(idx, &pastaIdx);
    ed_linha_switch(x, cy, w, ED_FOC(EDK_SHOWALL), "Show \"All\" Tab", "Combine all catalogs into one tab", editorShowAll); cy += ED_LINHA_PITCH; idx++;
  }
  /* Linha nativa (override de forma por colecao): apos as linhas oficiais. */
  kind = ed_resolve(idx, &pastaIdx);
  ed_linha_texto(x, cy, w, ED_FOC(EDK_FORMA), "Tile Shape", formaNomeEditor(editorForma), ""); cy += ED_LINHA_PITCH; idx++;
  if (ed_tem_original()) {
    kind = ed_resolve(idx, &pastaIdx);
    ed_linha_texto(x, cy, w, ED_FOC(EDK_ORIGINAL), "Use original name",
                   editorUsarOriginal ? editorTituloOriginal : "Renamed on this TV", ""); cy += ED_LINHA_PITCH; idx++;
  }
  cy += 16;
  { /* .collections-form-section: "Folders" + contador a direita */
    TxtLinha t = txt_linha(TXT_V2_SEG, "Folders", 255, 255, 255, 255);
    char meta[64];
    TxtLinha m;
    snprintf(meta, sizeof meta, "%d items", editorNPastas);
    txt_desenhar_alpha(t, x, cy + 4, 1);
    m = txt_linha(TXT_V2_18, meta, 140, 140, 140, 255);
    txt_desenhar_alpha(m, x + w - m.w, cy + 10, 1);
  }
  cy += 34 + 16;
  for (i = 0; i < editorNPastas; i++) {
    char sub[64];
    int baseF = ed_base_pastas() + i * 3;
    int focReorder = editorFocus == baseF && editorReordena < 0;
    int focEdit = editorFocus == baseF + 1;
    int focDelete = editorFocus == baseF + 2;
    gfx_cor((GfxRect){x, cy, w, ED_CARD_H}, 20.0f / ED_CARD_H, C_CARD, C_CARD, C_CARD, 1);
    { TxtLinha t = txt_linha(TXT_V2_SEG, editorPastas[i].titulo, 255, 255, 255, 255); txt_desenhar_alpha(t, x + 32, cy + 20, 1); }
    snprintf(sub, sizeof sub, "%d source(s)", editorPastas[i].nFontes);
    { TxtLinha t = txt_linha(TXT_V2_18, sub, 179, 179, 179, 255); txt_desenhar_alpha(t, x + 32, cy + 54, 1); }
    { float rightEdge = x + w - 24, by = cy + (ED_CARD_H - 80) * .5f;
      if (editorReordena >= 0) {
        if (i == editorReordena) {
          TxtLinha t = txt_linha(TXT_V2_28, "Done", 245, 245, 245, 255);
          float bw2 = 24 + 36 + 10 + t.w + 24, bx2 = rightEdge - bw2;
          gfx_cor((GfxRect){bx2, by, bw2, 80}, 20.0f / 80.0f, C_FOCUS, C_FOCUS, C_FOCUS, 1);
          gfx_anel((GfxRect){bx2, by, bw2, 80}, 20.0f / 80.0f, 2, 1, 1, 1, 1);
          gfx_icone((GfxRect){bx2 + 24, by + 22, 36, 36}, "aj_check", .961f, .961f, .961f, 1.0f);
          txt_desenhar_alpha(t, bx2 + 24 + 36 + 10, by + (80 - t.h) * .5f, 1);
        }
      } else {
        botaoAcao(rightEdge - 288, by, ACAO_REORDER, focReorder);
        botaoAcao(rightEdge - 188, by, ACAO_EDIT, focEdit);
        botaoAcao(rightEdge - 88, by, ACAO_DELETE, focDelete);
      } }
    cy += ED_CARD_PITCH; idx += 3;
  }
  kind = ed_resolve(idx, &pastaIdx);
  ed_linha_botao(x, cy, w, ED_FOC(EDK_ADD), "Add Folder"); cy += ED_LINHA_PITCH; idx++;
  kind = ed_resolve(idx, &pastaIdx);
  { /* .collections-save-row: centro, azul .25; desabilitado com opacidade .4 */
    int focado = ED_FOC(EDK_SAVE), pode = ed_pode_salvar();
    float r, g, b;
    TxtLinha t = txt_linha(TXT_V2_SEG, "Save", focado ? 245 : 200, focado ? 245 : 200, focado ? 245 : 200, 255);
    if (focado) { r = g = b = C_FOCUS; }
    else if (pode) { r = .068f; g = .171f; b = .262f; }
    else { r = .048f; g = .089f; b = .135f; }
    gfx_cor((GfxRect){x, cy, w, ED_LINHA_H}, 20.0f / ED_LINHA_H, r, g, b, 1);
    if (focado) gfx_anel((GfxRect){x, cy, w, ED_LINHA_H}, 20.0f / ED_LINHA_H, 2, 1, 1, 1, 1);
    txt_desenhar_alpha(t, x + (w - t.w) * .5f, cy + (ED_LINHA_H - t.h) * .5f, 1);
  }
  cy += ED_LINHA_PITCH; idx++;
  kind = ed_resolve(idx, &pastaIdx);
  ed_linha_botao(x, cy, w, ED_FOC(EDK_BACK), "Back");
#undef ED_FOC
  gfx_sem_recorte();
  if (teclado_aberto()) { teclado_atualizar(dt, agora); teclado_desenhar(agora); }
  if (editorDlg) desenharDialogoEditor();
  (void)kind;
}
/* ---- Icon glyphs drawn with rects (no material-icons font on the TV):
   sizes measured from the official capture ink (32x24 reorder bars,
   32x30 pencil, 24x30 trash, centered in each 88x80 action button). ---- */
static void glifoReorder(float cx, float cy, float r, float g, float b) {
  int k;
  for (k = 0; k < 4; k++)
    gfx_cor((GfxRect){cx - 16, cy - 12 + k * 7.0f, 32, 4}, 0.0f, r, g, b, 1.0f);
}
static void traco(float x0, float y0, float x1, float y1, float esp,
                  float r, float g, float b) {
  int i, n = 32;
  for (i = 0; i <= n; i++) {
    float fx = x0 + (x1 - x0) * i / n, fy = y0 + (y1 - y0) * i / n;
    gfx_cor((GfxRect){fx - esp * .5f, fy - esp * .5f, esp, esp}, 0.0f, r, g, b, 1.0f);
  }
}
static void glifoPapel(float cx, float cy, float r, float g, float b) {
  /* Pencil: thick diagonal stroke, stepped tip at the top-right end. */
  traco(cx - 12, cy + 11, cx + 8, cy - 9, 7.0f, r, g, b);
  traco(cx + 8, cy - 9, cx + 11, cy - 12, 4.0f, r, g, b);
  traco(cx + 11, cy - 12, cx + 14, cy - 15, 2.0f, r, g, b);
}
static void glifoLixeira(float cx, float cy, float r, float g, float b, float bg) {
  gfx_cor((GfxRect){cx - 5, cy - 16, 10, 4}, 0.0f, r, g, b, 1.0f);          /* asa */
  gfx_cor((GfxRect){cx - 12, cy - 11, 24, 4}, 0.0f, r, g, b, 1.0f);         /* tampa */
  gfx_cor((GfxRect){cx - 10, cy - 7, 20, 24}, 0.0f, r, g, b, 1.0f);         /* corpo */
  gfx_cor((GfxRect){cx - 7, cy - 2, 4, 14}, 0.0f, bg, bg, bg, 1.0f);        /* fendas */
  gfx_cor((GfxRect){cx + 3, cy - 2, 4, 14}, 0.0f, bg, bg, bg, 1.0f);
}
/* One 88x80 official action button. Unfocused it shares the card fill (no
   paint); focused: focus-bg + 2px inset ring, danger icon in #cf6679. */
static void botaoAcao(float bx, float by, int qual, int focado) {
  float r = C_SEC, g = C_SEC, b = C_SEC, bg = C_CARD;
  if (focado) {
    r = g = b = .961f;
    if (qual == ACAO_DELETE) { r = .812f; g = .4f; b = .475f; }
    bg = C_FOCUS;
    gfx_cor((GfxRect){bx, by, 88, 80}, 20.0f / 80.0f, bg, bg, bg, 1.0f);
    gfx_anel((GfxRect){bx, by, 88, 80}, 20.0f / 80.0f, 2, 1, 1, 1, 1);
  }
  if (qual == ACAO_REORDER) glifoReorder(bx + 44, by + 40, r, g, b);
  else if (qual == ACAO_EDIT) glifoPapel(bx + 44, by + 40, r, g, b);
  else glifoLixeira(bx + 44, by + 40, r, g, b, bg);
}
/* "+ New Collection" header button (components-63 .collections-new):
   76 tall measured, radius 20, padding 20/32, gap 12, plus icon 36. */
static void desenharBotaoNovo(float x, float y, float w) {
  TxtLinha t = txt_linha(TXT_V2_28, "New Collection", 255, 255, 255, 255);
  float bw = 32 + 36 + 12 + t.w + 32, bx = x + w - bw, by = y;
  float fundo = focusOnNew ? C_FOCUS : C_CARD;
  float cor = focusOnNew ? .961f : 1.0f;
  int r = cor * 255.0f;
  gfx_cor((GfxRect){bx, by, bw, 76}, 20.0f / 76.0f, fundo, fundo, fundo, 1.0f);
  if (focusOnNew) gfx_anel((GfxRect){bx, by, bw, 76}, 20.0f / 76.0f, 2, 1, 1, 1, 1);
  gfx_icone((GfxRect){bx + 32, by + 20, 36, 36}, "aj_plus", cor, cor, cor, 1.0f);
  t = txt_linha(TXT_V2_28, "New Collection", r, r, r, 255);
  txt_desenhar_alpha(t, bx + 32 + 36 + 12, by + (76 - t.h) * .5f, 1);
}
/* NuvioDialog generico: scrim .84, painel vw% radius 32 padding 48 bg
   #1a1a1a, titulo 40, subtitulo 28 #b3b3b3 com wrap, botoes pill 80 altos
   gap 32. Botoes: focado branco/texto escuro; o primeiro, se danger e nao
   focado, usa o vermelho-escuro do oficial. */
static void desenharCaixaDialogo(const char *titulo, const char *sub,
                                 const char *b1, const char *b2, int foco,
                                 float vw, int dangerFirst) {
  float pw = NV_TELA_W * vw, px = (NV_TELA_W - pw) * .5f;
  float pad = 48, cw = pw - 2 * pad;
  int linhas = 1, nb = b2 ? 2 : 1, k;
  float ph, py, ty, sy;
  { const char *p = sub; float larg = 0;
    while (*p) {
      const char *q = p; char pal[64]; int n = 0;
      while (*q && *q != ' ' && n < 63) pal[n++] = *q++;
      pal[n] = 0;
      float pw2 = txt_largura(TXT_V2_28, pal) + (larg > 0 ? txt_largura(TXT_V2_28, " ") : 0);
      if (larg > 0 && larg + pw2 > cw) { linhas++; larg = pw2; }
      else larg += pw2;
      p = *q == ' ' ? q + 1 : q;
    } }
  ph = pad + 48 + 16 + linhas * 40 + 32 + 80 + (nb > 1 ? 32 + 80 : 0) + pad;
  py = (NV_TELA_H - ph) * .5f;
  gfx_cor((GfxRect){0, 0, NV_TELA_W, NV_TELA_H}, 0.0f, 0, 0, 0, .84f);
  gfx_cor((GfxRect){px, py, pw, ph}, 32.0f / ph, .102f, .102f, .102f, 1.0f);
  gfx_anel((GfxRect){px, py, pw, ph}, 32.0f / ph, 2, 1, 1, 1, .06f);
  ty = py + pad;
  { TxtLinha t = txt_linha(TXT_V2_INSP, titulo, 255, 255, 255, 255); txt_desenhar_alpha(t, px + pad, ty, 1); }
  sy = ty + 48 + 16;
  { const char *p = sub; float cy2 = sy;
    while (*p) {
      char linha[256] = ""; const char *q = p;
      while (*q) {
        const char *r = q; char pal[64]; int n = 0;
        while (*r && *r != ' ' && n < 63) pal[n++] = *r++;
        pal[n] = 0;
        { char teste[256]; snprintf(teste, sizeof teste, "%s%s%s", linha, linha[0] ? " " : "", pal);
          if (linha[0] && txt_largura(TXT_V2_28, teste) > cw) break;
          snprintf(linha, sizeof linha, "%s", teste); }
        q = *r == ' ' ? r + 1 : r;
        if (!*r) break;
      }
      { TxtLinha t = txt_linha(TXT_V2_28, linha, 179, 179, 179, 255); txt_desenhar_alpha(t, px + pad, cy2, 1); }
      cy2 += 40;
      p = q;
      if (!*p) break;
    } }
  { float by = sy + linhas * 40 + 32;
    for (k = 0; k < nb; k++) {
      int foc = foco == k;
      float bg = foc ? 1.0f : .141f;
      float br = bg, bg2 = bg, bb = bg;
      int tr = foc ? 18 : 255;
      if (!foc && k == 0 && dangerFirst) { br = .29f; bg2 = .137f; bb = .137f; }
      gfx_cor((GfxRect){px + pad, by, cw, 80}, .5f, br, bg2, bb, 1.0f);
      { TxtLinha t = txt_linha(TXT_V2_28, k == 0 ? b1 : b2, tr, tr, tr, 255);
        txt_desenhar_alpha(t, px + pad + 32, by + (80 - t.h) * .5f, 1); }
      by += 80 + 32;
    } }
}
static void desenharDialogoApagar(void) {
  char sub[256];
  snprintf(sub, sizeof sub, "This will permanently delete \"%s\". This cannot be undone.", deleteTitulo);
  desenharCaixaDialogo("Delete Collection?", sub, "Delete", "Cancel", deleteFocus, .42f, 1);
}
/* Dialogos do editor (#25): o de nao-salvo segue openUnsavedDialog do
   oficial (46vw; Save primeiro quando da para salvar, senao so Cancel para
   descartar, com o subtitulo dizendo o que falta). */
static void desenharDialogoEditor(void) {
  if (editorDlg == EDLG_APAGAR_PASTA_ED) {
    char sub[256];
    const char *tit = edPastaEd.titulo;
    snprintf(sub, sizeof sub, "This will permanently delete \"%s\".", tit[0] ? tit : "Untitled");
    desenharCaixaDialogo("Delete Folder?", sub, "Delete", "Cancel", editorDlgFoco, .42f, 1);
    return;
  }
  if (editorDlg == EDLG_SALVAR_PASTA) {
    if (edPastaEd.nFontes > 0) {
      desenharCaixaDialogo("Save folder changes?", "You have unsaved changes to this folder.",
                           "Save", "Cancel", editorDlgFoco, .46f, 0);
    } else {
      desenharCaixaDialogo("Unsaved folder changes", "Add at least one source to save this folder.",
                           "Cancel", NULL, 0, .46f, 0);
    }
    return;
  }
  if (editorDlg == EDLG_APAGAR_PASTA) {
    char sub[256];
    const char *tit = editorDlgPasta >= 0 && editorDlgPasta < editorNPastas ? editorPastas[editorDlgPasta].titulo : "";
    snprintf(sub, sizeof sub, "This will permanently delete \"%s\".", tit[0] ? tit : "Untitled");
    desenharCaixaDialogo("Delete Folder?", sub, "Delete", "Cancel", editorDlgFoco, .42f, 1);
    return;
  }
  if (ed_pode_salvar()) {
    desenharCaixaDialogo("Save changes?", "You have unsaved changes to this collection.",
                         "Save", "Cancel", editorDlgFoco, .46f, 0);
  } else {
    int faltaTitulo = !ed_texto_tem(editorBuf), faltaPasta = editorNPastas == 0;
    const char *sub = faltaTitulo && faltaPasta
        ? "Enter a title and add at least one folder to save this collection."
        : faltaTitulo ? "Enter a collection title to save your changes."
                      : "Add at least one folder to save this collection.";
    desenharCaixaDialogo("Unsaved changes", sub, "Cancel", NULL, 0, .46f, 0);
  }
}


void colecoesui_desenhar(Uint32 agora) {
  int i; float x=96, y=48, w=NV_TELA_W-208;   /* borda direita 1808 medida na captura */
  static Uint32 ultimoQuadro;
  float dt = ultimoQuadro ? (float)(agora - ultimoQuadro) / 1000.0f : 0.0f;
  ultimoQuadro = agora;
  if (dt < 0.0f || dt > 0.25f) dt = 0.0f;
  build();
  lerTecladoEditor();
  if (editorMode) {
    switch (edSubVista) {
      case EDV_PASTA: desenharPastaEditor(agora, dt); break;
      case EDV_CATALOGO: desenharCatalogoEditor(); break;
      case EDV_GENERO: desenharGeneroEditor(); break;
      case EDV_EMOJI: desenharEmojiEditor(); break;
      case EDV_TMDB: desenharTmdbEditor(); break;
      case EDV_TRAKT: desenharTraktEditor(); break;
      default: desenharEditor(agora, dt); break;
    }
    return;
  }
  gfx_cor((GfxRect){0,0,NV_TELA_W,NV_TELA_H},0,C_BG,C_BG,C_BG,1);
  if(folderMode && focus<ngroups){
    { TxtLinha t=txt_linha(TXT_V2_TIT,titles[focus],255,255,255,255); txt_desenhar_alpha(t,x,y,1); }
    { TxtLinha t=txt_linha(TXT_V2_28,"Folders",179,179,179,255); txt_desenhar_alpha(t,x,y+88,1); }
  } else {
    { TxtLinha t=txt_linha(TXT_V2_TIT,"Collections",255,255,255,255); txt_desenhar_alpha(t,x,y+3,1); }
    { TxtLinha t=txt_linha(TXT_V2_28,"Create and manage your custom collections",179,179,179,255); txt_desenhar_alpha(t,x,y+91,1); }
    desenharBotaoNovo(x, y, w);
  }
  if(folderMode){
    gfx_recorte(x,LIST_TOP,w,LIST_BOTTOM-LIST_TOP);
    for(i=0;i<nFolders;i++){
      const ColFolder *f=col_folder(folders[i]); float cy=LIST_TOP+i*CARD_STEP-scrollY;
      float bg=i==folderFocus?C_FOCUS:C_CARD;
      if(!f || cy+CARD_H<=LIST_TOP || cy>=LIST_BOTTOM)continue;
      gfx_cor((GfxRect){x,cy,w,CARD_H},24.0f/CARD_H,bg,bg,bg,1);
      if(i==folderFocus)gfx_anel((GfxRect){x,cy,w,CARD_H},24.0f/CARD_H,2,1,1,1,1);
      { TxtLinha t=txt_linha(TXT_V2_ROT,f->title,255,255,255,255); txt_desenhar_alpha(t,x+40,cy+32,1); }
    }
    gfx_sem_recorte();
    return;
  }
  if (!ngroups) {
    TxtLinha t=txt_linha(TXT_V2_28,"No collections yet. Create one to organize your catalogs.",179,179,179,255); txt_desenhar_alpha(t,x,LIST_TOP+24,1); return;
  }
  gfx_recorte(x,LIST_TOP,w,LIST_BOTTOM-LIST_TOP);
  for (i=0;i<ngroups;i++) {
    float cy=LIST_TOP+i*CARD_STEP-scrollY;
    if(cy+CARD_H<=LIST_TOP || cy>=LIST_BOTTOM)continue;
    int pin = grupoIds[i][0] && col_local_pin(grupoIds[i]);
    int movendo = reorderMode && !strcmp(keys[i], reorderChave);
    gfx_cor((GfxRect){x,cy,w,CARD_H},24.0f/CARD_H,C_CARD,C_CARD,C_CARD,1);
    if(movendo) gfx_anel((GfxRect){x,cy,w,CARD_H},24.0f/CARD_H,2,1,1,1,1);
    { TxtLinha t=txt_linha(TXT_V2_ROT,titles[i],255,255,255,255); txt_desenhar_alpha(t,x+40,cy+35,1); }
    { /* The English renderer passes no quantity to the localized string. */
      const char *sub = pin ? "folder(s) · Pinned" : "folder(s)";
      TxtLinha t=txt_linha(TXT_V2_24,sub,179,179,179,255); txt_desenhar_alpha(t,x+40,cy+85,1); }
    /* Icon actions always visible on every card (official), right-aligned
       in the 40px card padding: reorder/edit/delete 88x80, gap 12. During a
       reorder session the other cards lock and the moving card shows Done. */
    { float rightEdge = x + w - 40, by = cy + 33;
      if (reorderMode) {
        if (movendo) {
          TxtLinha t = txt_linha(TXT_V2_28, "Done", 245, 245, 245, 255);
          float bw2 = 24 + 36 + 10 + t.w + 24, bx2 = rightEdge - bw2;
          gfx_cor((GfxRect){bx2,by,bw2,80},20.0f/80.0f,C_FOCUS,C_FOCUS,C_FOCUS,1);
          gfx_anel((GfxRect){bx2,by,bw2,80},20.0f/80.0f,2,1,1,1,1);
          gfx_icone((GfxRect){bx2 + 24, by + 22, 36, 36}, "aj_check", .961f, .961f, .961f, 1.0f);
          txt_desenhar_alpha(t, bx2 + 24 + 36 + 10, by + (80 - t.h) * .5f, 1);
        }
      } else {
        int linhaFoc = !focusOnNew && i == focus;
        botaoAcao(rightEdge - 288, by, ACAO_REORDER, linhaFoc && actionSel == ACAO_REORDER);
        botaoAcao(rightEdge - 188, by, ACAO_EDIT, linhaFoc && actionSel == ACAO_EDIT);
        botaoAcao(rightEdge - 88, by, ACAO_DELETE, linhaFoc && actionSel == ACAO_DELETE);
      } }
  }
  gfx_sem_recorte();
  if (deleteMode) desenharDialogoApagar();
}
#endif
