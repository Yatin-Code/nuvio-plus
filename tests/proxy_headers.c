#include "streams.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>
int main(void) {
  Stream *v = NULL;
  int n = stream_extrair("{\"streams\":[{\"url\":\"https://example.invalid/a\","
    "\"behaviorHints\":{\"proxyHeaders\":{\"request\":{"
    "\"X-Good\":\"ascii\\tvalue\",\"X-Bäd\":\"bad\",\"X-NonAscii\":\"café\","
    "\"X-CRLF\":\"a\\r\\nb\",\"Bad Url\":\"ignored\",\"X-Null\":\"a\\u0000b\","
    "\"X-Meta\":{},\"X-Empty\":\"  \",\" X-Ok \":\"  hi  \",\"X-Last\":\"a\\\"b\"}}}},"
    "{\"url\":\"https://example.invalid/b\",\"behaviorHints\":{},"
    "\"proxyHeaders\":{\"request\":{\"X-Wrong\":\"ignored\"}}}]}", "Local", &v);
  assert(n == 2 && v);
  assert(!strcmp(v[0].cabecalhos, "X-Good: ascii\tvalue\nX-Ok: hi\nX-Last: a\"b"));
  assert(!v[1].cabecalhos[0]);
  free(v);
}
