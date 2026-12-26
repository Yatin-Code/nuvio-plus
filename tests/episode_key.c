#include "../src/fontepref.c"
#include <assert.h>
int main(void) {
  char key[256];
  const char *episodes[]={"Show S01 E10.mkv","Show S01E 10.mkv","Show S01 E 10.mkv",
    "Show.S01.E10.1080p.mkv","Show_S01-E10.mkv","Show.S01E10.mkv","Show.1x10.mkv"};
  for(size_t i=0;i<sizeof episodes/sizeof *episodes;++i){
    fileKey(episodes[i],key,sizeof key);
    assert(!strcmp(key,"show"));
  }
  fileKey("show.s01e06.s01e06",key,sizeof key);
  assert(!strcmp(key,"show.s01e06.s01e06"));
  fileKey("1280x720 clip.mkv",key,sizeof key);
  assert(!strcmp(key,"1280x720.clip.mkv"));
}
