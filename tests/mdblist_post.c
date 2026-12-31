// Actual auth + HTTP adapter, offline fake disk and network.
#define main mdblistrede_unused_main
#include "mdblistrede.c"
#undef main
char *mdblistrede_postar(const MbaEscopo *, const char *, const char *, const char *, int *);
int main(void) {
  MbaEscopo scope; char *body; int status, before;
  assert(dados_gravar("mdblist-v2-anon-p1.txt", "fake-a\tfake-r\t4102444800\t42\tfixture\taaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\n"));
  assert(mdblistauth_carregar_perfil(1)); assert(mdblistauth_escopo(&scope));
  stFake = 200; snprintf(respCorpo, sizeof respCorpo, "{\"action\":\"start\"}");
  body = mdblistrede_postar(&scope, "/v2/scrobble/start", "min_progress=85", "{\"progress\":27}", &status);
  assert(body && status == 200 && !strcmp(body, respCorpo)); free(body);
  assert(!strcmp(reqMethod, "POST") && !strcmp(reqBody, "{\"progress\":27}"));
  assert(!strcmp(reqType, " application/json") && !strcmp(reqBearer, "fake-a") && !seguiaRedirect);
  assert(!strcmp(reqUrl, "https://api.mdblist.com/v2/scrobble/start?min_progress=85"));
  // Authenticated retry must preserve method/body when the token rotates.
  chamadasRede = 0; primeiro401 = 1; stPoll = 200;
  snprintf(respPoll, sizeof respPoll, "{\"access_token\":\"fake-new\",\"refresh_token\":\"fake-r2\",\"token_type\":\"Bearer\",\"expires_in\":3600,\"scope\":\"write\"}");
  snprintf(respUser, sizeof respUser, "{\"user_id\":42,\"username\":\"fixture\"}");
  body = mdblistrede_postar(&scope, "/v2/scrobble/start", "min_progress=85", "{\"progress\":27}", &status);
  primeiro401 = 0;
  assert(body && status == 200 && chamadasRede == 2 && !strcmp(reqBearer, "fake-new"));
  assert(!strcmp(reqMethod, "POST") && !strcmp(reqBody, "{\"progress\":27}")); free(body);
  { char big[900]; memset(big, 'x', sizeof big - 1); big[sizeof big - 1] = 0;
    before = chamadasRede; body = mdblistrede_postar(&scope, "/v2/scrobble/start", big, "{}", &status);
    assert(!body && status == -1 && chamadasRede == before);
    body = mdblistrede_postar(&scope, "/v2/scrobble/start", "", NULL, &status);
    assert(!body && status == -1 && chamadasRede == before);
  }
  stFake = 409; body = mdblistrede_postar(&scope, "/v2/scrobble/stop", "min_progress=80", "{}", &status);
  assert(!body && status == 409);
  before = chamadasRede;
  body = mdblistrede_postar(&scope, "//bad", "", "{}", &status);
  assert(!body && status == -1 && chamadasRede == before);
  assert(dados_gravar("mdblist-v2-anon-p2.txt", "fake-b\tfake-r\t4102444800\t43\tfixture\tbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\n"));
  stFake = 200; trocarPerfilNoPedido = 1;
  body = mdblistrede_postar(&scope, "/v2/scrobble/start", "", "{}", &status);
  assert(!body && status == -1);
  before = chamadasRede; body = mdblistrede_postar(&scope, "/v2/scrobble/start", "", "{}", &status);
  assert(!body && chamadasRede == before);
  puts("PASS MDBList scoped fake HTTP POST");
  return 0;
}
