#define NV_TPK_NUVIO_HOME 1
#include "../src/colecoesui.c"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static ColFolder data[8];
static int count, opened=-1;
static unsigned revision;
static int clipCalls, unclipCalls, clipLevel, snapshotCalls, groupQueryCalls;
int col_n(void){snapshotCalls++;return count;}
unsigned col_revisao(void){return revision;}
const ColFolder *col_folder(int i){return i>=0&&i<count?&data[i]:NULL;}
void col_chave_pasta(const ColFolder *f,char *d,unsigned n){snprintf(d,n,"collection_%s",f?f->groupId:"");}
int col_grupo_chave(const char *k,int *out,int max){int i,n=0;groupQueryCalls++;for(i=0;i<count&&n<max;i++){char s[192];col_chave_pasta(&data[i],s,sizeof s);if(!strcmp(s,k))out[n++]=i;}return n;}
void vertudo_colecao(const ColFolder *f){opened=(int)(f-data);}
void gfx_cor(GfxRect r,float round,float red,float green,float blue,float a){(void)r;(void)round;(void)red;(void)green;(void)blue;(void)a;}
void gfx_anel(GfxRect r,float round,float width,float red,float green,float blue,float a){(void)r;(void)round;(void)width;(void)red;(void)green;(void)blue;(void)a;}
void gfx_recorte(float x,float y,float w,float h){(void)x;(void)y;(void)w;(void)h;clipCalls++;clipLevel++;}
void gfx_sem_recorte(void){unclipCalls++;clipLevel--;assert(clipLevel==0);}
TxtLinha txt_linha(TxtEstilo s,const char *t,int r,int g,int b,int a){TxtLinha x={0};(void)s;(void)t;(void)r;(void)g;(void)b;(void)a;return x;}
void txt_desenhar_alpha(TxtLinha t,float x,float y,float a){(void)t;(void)x;(void)y;(void)a;}
static void event(SDL_Keycode k){SDL_Event e;memset(&e,0,sizeof e);e.type=SDL_KEYDOWN;e.key.keysym.sym=k;colecoesui_evento(&e);}
static void group(int i,const char *id,const char *name){snprintf(data[i].groupId,sizeof data[i].groupId,"%s",id);snprintf(data[i].group,sizeof data[i].group,"%s",name);snprintf(data[i].title,sizeof data[i].title,"Folder %d",i);}
int main(void){int i;
  count=8; group(0,"multi","Collection A");group(1,"multi","Collection A");
  group(2,"g2","Collection B");group(3,"g3","Collection C");group(4,"g4","Collection D");
  group(5,"g5","Collection E");group(6,"g6","Collection F");
  { char longId[64]; memset(longId,'x',63); longId[63]='\0'; group(7,longId,"Collection G"); }
  assert(colecoesui_iniciar()); assert(colecoesui_grupos_n()==7);
  assert(snapshotCalls==1); // unchanged revisions reuse the built group snapshot
  // A 63-byte groupId must survive the collection_ prefix and round-trip
  // through the same lookup used by the Collections card activation.
  event(SDLK_DOWN); event(SDLK_DOWN); event(SDLK_DOWN); event(SDLK_DOWN); event(SDLK_DOWN); event(SDLK_DOWN);
  assert(colecoesui_foco()==6);
  event(SDLK_RETURN); assert(opened==7);
  colecoesui_iniciar();
  for(i=0;i<6;i++)event(SDLK_UP);
  // Groups with multiple folders open an explicit folder picker; Back returns
  // to the same collection card instead of silently opening folder zero.
  event(SDLK_RETURN); assert(colecoesui_modo_pastas()&&colecoesui_pastas_n()==2);
  colecoesui_desenhar(0);
  assert(clipCalls==unclipCalls&&clipCalls>0&&clipLevel==0);
  revision++; event(SDLK_RETURN); // stale OK rebuilds once, then is consumed
  assert(!colecoesui_modo_pastas()&&colecoesui_foco()==0);
  assert(snapshotCalls==2);
  event(SDLK_RETURN); assert(colecoesui_modo_pastas()&&colecoesui_pastas_n()==2);
  event(SDLK_DOWN); assert(colecoesui_foco_pasta()==1);
  event(SDLK_AC_BACK); assert(!colecoesui_modo_pastas()&&colecoesui_foco()==0);
  // Reenter, choose the second folder and preserve the picker selection while
  // the global View All overlay is open. Its Back closes the overlay first;
  // the collection route remains mounted with the same folder focused.
  event(SDLK_RETURN); event(SDLK_DOWN); event(SDLK_RETURN); assert(opened==1);
  assert(colecoesui_modo_pastas() && colecoesui_foco_pasta()==1);
  colecoesui_desenhar(0); // the overlay's open/close does not remount this route
  assert(colecoesui_modo_pastas() && colecoesui_foco_pasta()==1);
  event(SDLK_AC_BACK); // Back in the picker returns to its collection row.
  colecoesui_desenhar(0);
  for(i=0;i<5;i++)event(SDLK_DOWN);
  assert(colecoesui_foco()==5&&colecoesui_scroll()>0);
  {
    float oldScroll=colecoesui_scroll();
    groupQueryCalls=0;
    colecoesui_desenhar(0);
    assert(groupQueryCalls==5); // only the five visible cards need folder counts
    assert(snapshotCalls==2); // drawing at the same revision skips the full rebuild
    assert(colecoesui_iniciar());
    assert(colecoesui_foco()==5 && colecoesui_scroll()==oldScroll);
    assert(snapshotCalls==2);
    colecoesui_desenhar(0);
    assert(groupQueryCalls==10);
    assert(LIST_TOP+5*CARD_STEP-colecoesui_scroll()>=LIST_TOP);
    assert(LIST_TOP+5*CARD_STEP-colecoesui_scroll()+CARD_H<=LIST_BOTTOM);
  }
  assert(clipCalls==unclipCalls&&clipCalls>0&&clipLevel==0);
  printf("collections route: multi-folder choice/Back, detail selection, long-list focus scroll PASS\n");
  return 0;
}
