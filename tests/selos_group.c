#include "../src/streams.c"
#include <assert.h>
int perfis_ativo(void) { return 1; }
int dados_gravar(const char *nome, const char *c) { return 1; }
char *dados_ler(const char *nome) { return NULL; }
int dados_apagar(const char *nome) { return 1; }
static void checkGroup(const char *group, const char *file, int expected) {
  char json[6000];
  snprintf(json,sizeof json,"{\"streams\":[{\"name\":\"Addon\",\"url\":\"https://fixture.invalid/v\","
    "\"behaviorHints\":{\"bingeGroup\":%s,\"filename\":\"%s\"}}]}",group,file);
  Stream *s = NULL;
  assert(stream_extrair(json,"Addon",&s)==1);
  selosCalcular(s);
  assert(s->nSelosPacote==expected);
  assert(!s->altura && !s->dolbyAtmos);
  free(s);
}
int main(void) {
  assert(selospacote_adicionar("{\"filters\":[{\"name\":\"hdr\",\"pattern\":\"HDR10\"},"
    "{\"name\":\"atmos\",\"pattern\":\"Atmos\"}]}","https://fixture.invalid/b")==SELOS_OK);
  checkGroup("\"addon|2160p|HDR10|Atmos\"","Show.mkv",2);
  checkGroup("null","Show.HDR10.mkv",1);
  checkGroup("\"  \"","Show.mkv",0);
  char group[4200];
  for (int n=1018;n<=1019;n++) {
    snprintf(group,sizeof group,"\"%0*d|Atmos\"",n,0);
    checkGroup(group,"Show.mkv",n==1018);
    snprintf(group,sizeof group,"\"Atmos|%0*d\"",n,0);
    checkGroup(group,"Show.mkv",n==1018);
  }
  for (int n=1018;n<=1019;n++) {
    char *q = group;
    *q++ = '"';
    for (int j=0; j<n; j++) { memcpy(q,"界",3); q+=3; }
    strcpy(q,"|Atmos\"");
    checkGroup(group,"Show.mkv",n==1018);
    snprintf(group,sizeof group,"\"😀%0*d|Atmos\"",n-2,0);
    checkGroup(group,"Show.mkv",n==1018);
  }
  puts("selos_group: ok");
}
