#include <assert.h>
#include "discover_extras.h"
#include "../src/explorar.c"
static CatFileira rows[6];
int cat_n_fileiras(void) { return 6; }
const CatFileira *cat_fileira(int i) { return i>=0 && i<6 ? &rows[i] : NULL; }
unsigned cat_revisao(void) { return 1; }
int main(void) {
  const char *catalogs[] = {
    "{\"extra\":[{\"name\":\"similar\",\"isRequired\":true}]}",
    "{\"extra\":[{\"name\":\"calendarVideosIds\",\"isRequired\":true}]}",
    "{\"extra\":[{\"name\":\"search\",\"isRequired\":true}]}",
    "{\"extra\":[{\"name\":\" GENRE \",\"isRequired\":true,\"options\":[\"Action\"]}]}",
    "{\"extra\":[{\"name\":\"search\",\"isRequired\":false},{\"name\":\"skip\",\"isRequired\":true}]}",
    "{\"extra\":[]}"
  };
  for (int i=0;i<6;i++) {
    strcpy(rows[i].base,"https://example.invalid");
    strcpy(rows[i].tipo,"movie");
    snprintf(rows[i].catId,sizeof rows[i].catId,"id%d",i);
    rows[i].exigeExtraDiscover = discover_extra_incompativel(catalogs[i], js_fim(catalogs[i]));
  }
  discCatalogosMontar();
  assert(discNCatalogos == 3);
  assert(discCatalogos[0]==3 && discCatalogos[1]==4 && discCatalogos[2]==5);
}
