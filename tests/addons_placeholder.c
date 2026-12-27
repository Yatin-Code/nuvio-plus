// T124: installed order and disabled state survive without a manifest.
#include "addons.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>

void fontecache_vod_limpar(void) {}
void wsenvio_podar(void) {}
void wsenvio_podar_addon(const char *base) { (void)base; }

int main(void) {
  AddonRemoto installed[2] = {
    {.nome = "Alpha", .url = "https://a.example.test/alpha", .ativo = 1},
    {.url = "https://b.example.test/beta/manifest.json?key=test", .ativo = 0}
  };
  AddonRemoto draft[2];
  assert(addons_definir_lista(installed, 2));
  assert(!addons_sondado(1));
  assert(addons_exportar(draft, 2) == 2);
  assert(!strcmp(draft[0].url, installed[0].url));
  assert(!strcmp(draft[1].url, "https://b.example.test/beta?key=test"));
  assert(!draft[1].ativo && !strstr(draft[1].nome, "key="));
  assert(!addons_definir_lista(draft, 2));
  assert(!addons_ativo(1));
  AddonRemoto swapped[2] = {draft[1], draft[0]};
  assert(addons_definir_lista(swapped, 2));
  assert(addons_exportar(draft, 2) == 2);
  assert(!strcmp(draft[0].url, swapped[0].url) && !draft[0].ativo);
  assert(addons_definir_lista(draft + 1, 1));
  assert(addons_exportar(draft, 2) == 1);
  assert(!strcmp(draft[0].url, installed[0].url));
  puts("addons_placeholder: ok");
}
