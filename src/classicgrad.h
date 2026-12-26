#ifndef NV_CLASSICGRAD_H
#define NV_CLASSICGRAD_H
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include "corviva.h"

static float classicGradToLinear(float v) {
  return v <= 0.04045f ? v / 12.92f : powf((v + 0.055f) / 1.055f, 2.4f);
}

static void classicGradMixOklab(const float from[3], const float to[3],
                                float t, float out[3]) {
  float a[3], b[3], m[3];
  corviva_srgb_para_oklab(from, a);
  corviva_srgb_para_oklab(to, b);
  m[0] = a[0] + (b[0] - a[0]) * t;
  m[1] = a[1] + (b[1] - a[1]) * t;
  m[2] = a[2] + (b[2] - a[2]) * t;
  corviva_oklab_para_srgb(m, out);
  for (int i = 0; i < 3; i++) out[i] = fminf(fmaxf(out[i], 0.0f), 1.0f);
}

static void classicGradStabilize(const float rgb[3], float out[3]) {
  float lum = 0.2126f * classicGradToLinear(rgb[0]) +
              0.7152f * classicGradToLinear(rgb[1]) +
              0.0722f * classicGradToLinear(rgb[2]);
  if (lum < 0.16f) {
    static const float white[3] = { 1.0f, 1.0f, 1.0f };
    classicGradMixOklab(rgb, white, 0.34f, out);
  } else if (lum > 0.72f) {
    static const float black[3] = { 0.0f, 0.0f, 0.0f };
    classicGradMixOklab(rgb, black, 0.32f, out);
  } else {
    out[0] = rgb[0]; out[1] = rgb[1]; out[2] = rgb[2];
  }
}

// Sample decoded RGBA artwork on the worker, before GPU upload.
static int classicGradSamplePixels(const unsigned char *px, int w, int h,
                                   int pitch, float out[3]) {
  if (!px || w <= 0 || h <= 0 || pitch <= 0 || w > pitch / 4 || (size_t)h > SIZE_MAX / (size_t)pitch || !out) return 0;
  int stepX = w / 14; if (stepX < 1) stepX = 1;
  int stepY = h / 14; if (stepY < 1) stepY = 1;
  double sum[3] = { 0.0, 0.0, 0.0 }, total = 0.0;
  for (size_t y = 0; y < (size_t)h; y += stepY) {
    const unsigned char *row = px + (size_t)y * (size_t)pitch;
    for (int x = 0; x < w; x += stepX) {
      const unsigned char *c = row + (size_t)x * 4u;
      float alpha = (float)c[3] / 255.0f;
      int maxC = c[0] > c[1] ? c[0] : c[1];
      if (c[2] > maxC) maxC = c[2];
      int minC = c[0] < c[1] ? c[0] : c[1];
      if (c[2] < minC) minC = c[2];
      float value = (float)maxC / 255.0f;
      if (alpha < 0.35f || value < 0.08f) continue;
      float sat = maxC > 0 ? (float)(maxC - minC) / (float)maxC : 0.0f;
      float weight = alpha * (0.35f + sat * 1.65f) * (0.5f + value);
      sum[0] += (double)c[0] * (double)weight;
      sum[1] += (double)c[1] * (double)weight;
      sum[2] += (double)c[2] * (double)weight;
      total += (double)weight;
    }
  }
  if (total <= 0.0) return 0;
  float raw[3] = {
    (float)(sum[0] / total / 255.0),
    (float)(sum[1] / total / 255.0),
    (float)(sum[2] / total / 255.0)
  };
  classicGradStabilize(raw, out);
  return 1;
}

#endif
