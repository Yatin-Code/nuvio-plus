// Collections route, backed by the synchronized native collection snapshot.
// Visual measurements follow collectionsScreen.js and components-63.css.
#ifdef NV_TPK_NUVIO_HOME
#include "colecoesui.h"
#include "colecoes.h"
#include "vertudo.h"
#include "gfx.h"
#include "text.h"
#include "layout.h"
#include <string.h>
#include <stdio.h>

#define C_BG .051f
#define C_CARD .133f
#define C_FOCUS .188f
#define LIST_TOP 212.0f
#define LIST_BOTTOM (NV_TELA_H-64.0f)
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
static void keepVisible(int row, int n);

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
  ngroups = 0;
  for (i = 0; i < n && ngroups < COL_MAX; i++) {
    const ColFolder *f = col_folder(i); char key[COLECOESUI_KEY_SIZE]; int j;
    if (!f) continue;
    col_chave_pasta(f, key, sizeof key);
    for (j = 0; j < ngroups; j++) if (!strcmp(keys[j], key)) break;
    if (j == ngroups) {
      snprintf(keys[j], sizeof keys[j], "%s", key);
      snprintf(titles[j], sizeof titles[j], "%s", f->group[0] ? f->group : f->groupId[0] ? f->groupId : "Collection");
      groups[j] = i; ngroups++;
    }
  }
  if (focusedKey[0]) {
    for (i = 0; i < ngroups; i++) if (!strcmp(keys[i], focusedKey)) { focus = i; break; }
  }
  if (ngroups && focus >= ngroups) focus = ngroups - 1;
  collectionRevision = revision;
  snapshotReady = 1;
}

int colecoesui_iniciar(void) {
  opened=1; leave=0; folderMode=0; folderFocus=0;
  build();
  keepVisible(focus,ngroups);
  return 1;
}
int colecoesui_quer_sair(void) { return leave; }
int colecoesui_grupos_n(void) { build(); return ngroups; }
int colecoesui_foco(void) { return focus; }
int colecoesui_modo_pastas(void) { return folderMode; }
int colecoesui_pastas_n(void) { return nFolders; }
int colecoesui_foco_pasta(void) { return folderFocus; }
float colecoesui_scroll(void) { return scrollY; }
static void keepVisible(int row, int n) {
  float y=LIST_TOP+row*CARD_STEP-scrollY;
  if(y<LIST_TOP) scrollY=LIST_TOP+row*CARD_STEP-LIST_TOP;
  else if(y+CARD_H>LIST_BOTTOM) scrollY=LIST_TOP+row*CARD_STEP+CARD_H-LIST_BOTTOM;
  if(scrollY<0) scrollY=0;
  { float max=LIST_TOP+(n>0?n-1:0)*CARD_STEP+CARD_H-LIST_BOTTOM; if(max<0)max=0; if(scrollY>max) scrollY=max; }
}
void colecoesui_evento(const SDL_Event *e) {
  if (!opened || e->type != SDL_KEYDOWN) return;
  if (col_revisao() != collectionRevision) { build(); return; }
  switch (e->key.keysym.sym) {
    case SDLK_AC_BACK: case SDLK_ESCAPE: case SDLK_BACKSPACE:
      if(folderMode){folderMode=0;keepVisible(focus,ngroups);} else leave=1; break;
    case SDLK_UP:
      if(folderMode){if(folderFocus>0)folderFocus--;keepVisible(folderFocus,nFolders);}
      else if(focus>0){focus--;keepVisible(focus,ngroups);}
      break;
    case SDLK_DOWN:
      if(folderMode){if(folderFocus+1<nFolders)folderFocus++;keepVisible(folderFocus,nFolders);}
      else if(focus+1<ngroups){focus++;keepVisible(focus,ngroups);}
      break;
    case SDLK_RETURN: case SDLK_KP_ENTER:
      if (!e->key.repeat && folderMode && folderFocus<nFolders) {
        const ColFolder *f=col_folder(folders[folderFocus]); if(f) vertudo_colecao(f);
      } else if (!e->key.repeat && ngroups) {
        nFolders=col_grupo_chave(keys[focus],folders,COL_MAX);
        if(nFolders==1){const ColFolder *f=col_folder(folders[0]);if(f)vertudo_colecao(f);}
        else if(nFolders>1){folderMode=1;folderFocus=0;scrollY=0;}
      }
      break;
    default: break;
  }
}

void colecoesui_desenhar(Uint32 agora) {
  int i; float x=96, y=48, w=NV_TELA_W-192; (void)agora;
  build();
  gfx_cor((GfxRect){0,0,NV_TELA_W,NV_TELA_H},0,C_BG,C_BG,C_BG,1);
  if(folderMode && focus<ngroups){
    { TxtLinha t=txt_linha(TXT_V2_TIT,titles[focus],255,255,255,255); txt_desenhar_alpha(t,x,y,1); }
    { TxtLinha t=txt_linha(TXT_V2_24,"Folders",179,179,179,255); txt_desenhar_alpha(t,x,y+84,1); }
  } else {
    { TxtLinha t=txt_linha(TXT_V2_TIT,"Collections",255,255,255,255); txt_desenhar_alpha(t,x,y,1); }
    { TxtLinha t=txt_linha(TXT_V2_24,"Create and manage your custom collections",179,179,179,255); txt_desenhar_alpha(t,x,y+84,1); }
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
    TxtLinha t=txt_linha(TXT_V2_24,"No collections yet. Create one to organize your catalogs.",179,179,179,255); txt_desenhar_alpha(t,x,y+190,1); return;
  }
  gfx_recorte(x,LIST_TOP,w,LIST_BOTTOM-LIST_TOP);
  for (i=0;i<ngroups;i++) {
    float cy=LIST_TOP+i*CARD_STEP-scrollY, bg=i==focus?C_FOCUS:C_CARD;
    if(cy+CARD_H<=LIST_TOP || cy>=LIST_BOTTOM)continue;
    int idx[COL_MAX], count=col_grupo_chave(keys[i],idx,COL_MAX);
    gfx_cor((GfxRect){x,cy,w,CARD_H},24.0f/CARD_H,bg,bg,bg,1);
    if(i==focus) gfx_anel((GfxRect){x,cy,w,CARD_H},24.0f/CARD_H,2,1,1,1,1);
    { TxtLinha t=txt_linha(TXT_V2_ROT,titles[i],255,255,255,255); txt_desenhar_alpha(t,x+40,cy+32,1); }
    { char sub[48]; snprintf(sub,sizeof sub,count==1?"1 folder":"%d folders",count);
      TxtLinha t=txt_linha(TXT_V2_24,sub,179,179,179,255); txt_desenhar_alpha(t,x+40,cy+76,1); }
  }
  gfx_sem_recorte();
}
#endif
