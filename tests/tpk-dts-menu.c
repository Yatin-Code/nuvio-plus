#define main reopen_suite
#include "tpk-dts-reabrir.c"
#undef main
int ajustes_audio_offset_ms(void) { return 0; }
void dts_remux_set_audio_offset_ms(int ms) { (void)ms; }

int main(void) {
  SDL_Init(0);
  nv_tpk_video_registrar(hAbrir, hSem, hPausar, hBuscar, hInt, hJanela, hPos);
  nv_tpk_video_registrar_faixas(hEscolher);
  for (int hidden = 0; hidden <= 1; hidden++) {
    { unsigned char t[512]; long n = 0;
      n += faixa(t + n, 1, 1, "V_MPEG4/ISO/AVC", "eng", 0);
      n += faixa(t + n, 2, 2, hidden ? "A_AC3" : "A_DTS", "eng", hidden ? 2 : 6);
      n += faixa(t + n, 3, 2, hidden ? "A_DTS" : "A_AC3", "eng", hidden ? 6 : 2);
      n += faixa(t + n, 4, 17, "S_TEXT/ASS", "eng", 0);
      cabN = 0; cab[cabN++] = 0x1A; cab[cabN++] = 0x45; cab[cabN++] = 0xDF; cab[cabN++] = 0xA3; cab[cabN++] = 0x80;
      cabN += el(cab + cabN, 0x1654AE6B, 4, t, n);
      { unsigned char z[64] = {0}; cabN += el(cab + cabN, 0xEC, 1, z, sizeof z); } }
    cabPronto = 1;
    video_definir_reconexao(1);
    video_tocar("http://h/menu.mkv");
    inicioStream = -1; posMs = 2000;
    playerPronto(); bombear(20);
    ok(!abriuConversor && video_n_audio() == 2 && video_audio(hidden)->numero < 0 &&
       video_audio(hidden)->stream_id == 2 + hidden && video_audio(1-hidden)->numero == 0 &&
       video_audio_atual() == 1-hidden,
       hidden ? "DTS last, AC3 selected" : "DTS first, AC3 selected");
    video_parar();
  }
  return falhas != 0;
}
