// T125: malformed manifests must fail only their own add-on and must not
// grant stream/catalog/subtitle/meta capabilities from non-array fields or
// non-object bodies.
#include "addons.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

void fontecache_vod_limpar(void) {}
void wsenvio_podar(void) {}
void wsenvio_podar_addon(const char *base) { (void)base; }

int main(void) {
  AddonRemoto list[7] = {
    { .nome = "Good", .url = "https://good.example.test/addon", .ativo = 1 },
    { .nome = "NullCat", .url = "https://null-catalog.example.test/addon", .ativo = 1 },
    { .nome = "ObjCats", .url = "https://object-catalogs.example.test/addon", .ativo = 1 },
    { .nome = "NumTypes", .url = "https://number-types.example.test/addon", .ativo = 1 },
    { .nome = "StrRes", .url = "https://string-resources.example.test/addon", .ativo = 1 },
    { .nome = "NumCatType", .url = "https://number-catalog-type.example.test/addon", .ativo = 1 },
    { .nome = "NullBody", .url = "https://null-body.example.test/addon", .ativo = 1 },
  };
  assert(addons_definir_lista(list, 7));

  addons_manifesto_lido(0,
    "{\"id\":\"good\",\"name\":\"Good\",\"types\":[\"movie\"],\"catalogs\":[],\"resources\":[\"stream\"]}");
  addons_manifesto_lido(1,
    "{\"id\":\"null-catalog\",\"name\":\"NullCat\",\"types\":[\"movie\"],\"catalogs\":[null],\"resources\":[\"stream\"]}");
  addons_manifesto_lido(2,
    "{\"id\":\"object-catalogs\",\"name\":\"ObjCats\",\"types\":[\"movie\"],\"catalogs\":{},\"resources\":[\"stream\"]}");
  addons_manifesto_lido(3,
    "{\"id\":\"number-types\",\"name\":\"NumTypes\",\"types\":5,\"catalogs\":[],\"resources\":[\"stream\"]}");
  addons_manifesto_lido(4,
    "{\"id\":\"string-resources\",\"name\":\"StrRes\",\"types\":[\"movie\"],\"catalogs\":[],\"resources\":\"stream\"}");
  addons_manifesto_lido(5,
    "{\"id\":\"number-catalog-type\",\"name\":\"NumCatType\",\"types\":[\"movie\"],\"catalogs\":[{\"id\":\"top\",\"type\":5}],\"resources\":[\"stream\"]}");
  addons_manifesto_lido(6, "null");

  // Good add-on remains unaffected with stream capability.
  assert(addons_sondado(0) == 1);
  assert(addons_fornece(0, ADD_STREAM) == 1);
  assert(addons_fornece(0, ADD_CATALOGO) == 0);

  // Non-array "resources": "stream" must NOT grant stream capability.
  assert(addons_sondado(4) == 1);
  assert(addons_fornece(4, ADD_STREAM) == 0);
  assert(addons_fornece(4, ADD_CATALOGO) == 0);
  assert(addons_fornece(4, ADD_LEGENDA) == 0);
  assert(addons_fornece(4, ADD_META) == 0);

  // Non-object body "null" must clear capabilities and catalogs.
  assert(addons_sondado(6) == 1);
  assert(addons_fornece(6, ADD_STREAM) == 0);
  assert(addons_fornece(6, ADD_CATALOGO) == 0);
  AddCatCanal ch[2];
  assert(addons_catalogos_canal(6, ch, 2) == -1);

  // Invalid catalog shapes ([null], {}, {"type":5}) yield zero channels without affecting Good.
  assert(addons_catalogos_canal(1, ch, 2) == 0);
  assert(addons_catalogos_canal(2, ch, 2) == 0);
  assert(addons_catalogos_canal(5, ch, 2) == 0);

  // Number types must not crash or leak into meta prefixes.
  assert(addons_sondado(3) == 1);
  assert(addons_aceita_id(3, "movie", "tt1234567") == 0 || addons_aceita_id(3, "movie", "tt1234567") == -1);

  puts("addons_malformed_manifest: ok");
  return 0;
}
