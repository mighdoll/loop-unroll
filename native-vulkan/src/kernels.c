#include "kernels.h"

#include <math.h>
#include <stdlib.h>

/* The float bits of the Kuwahara kernel's filter size, eccentricity, and
 * sharpness: 8, 1, and 16. */
#define F8 0x41000000u
#define F1 0x3f800000u
#define F16 0x41800000u

const Kernel kernels[] = {
    {"array-8", "Small arrays, 8 iterations", 2, 0, 1, {64}},
    {"array-16", "Small arrays, 16 iterations", 2, 0, 1, {64}},
    {"array-32", "Small arrays, 32 iterations", 2, 0, 1, {64}},
    {"filter-8", "Image filter, 8 sectors", 2, 0, 1, {6}},
    {"kuwahara", "Blender's Kuwahara filter", 4, 1, 1, {F8, F1, F16}},
    {"noise-8", "Noise, 8 octaves, no arrays", 1, 0, 1, {16}},
    {"array-64", "Small arrays, 64 iterations, loops only", 2, 0, 0, {64}},
};
const int kernelCount = sizeof kernels / sizeof kernels[0];

/* These follow web/src/Bench.ts and web/src/TestImage.ts, in double
 * precision, rounding to float where the TypeScript stores to a
 * Float32Array. */

float *input_data(void) {
  float *data = malloc(sizeof(float) * THREAD_PERIOD * 4);
  uint32_t x = 1;
  for (int i = 0; i < THREAD_PERIOD * 4; i++) {
    x = x * 1664525u + 1013904223u;
    data[i] = (float)(x / 4294967296.0);
  }
  return data;
}

static double shape_at(int x, int y) {
  const int half = IMAGE_SIZE / 2;
  double u = x % half, v = y % half;
  double fromCenter = hypot(u - half / 2, v - half / 2);
  if (x < half && y < half) return sin(u / 3 + sin(v / 20) * 4) > 0 ? 0.9 : 0.2;
  if (y < half) return 0.5 + 0.4 * sin(fromCenter / 2);
  if (x < half) return fromCenter < half / 3.0 ? 0.85 : 0.25;
  return 0.2 + 0.6 * (u / half);
}

float *test_image(void) {
  float *pixels = malloc(sizeof(float) * IMAGE_SIZE * IMAGE_SIZE * 4);
  uint32_t noise = 1;
  for (int y = 0; y < IMAGE_SIZE; y++) {
    for (int x = 0; x < IMAGE_SIZE; x++) {
      double shade = shape_at(x, y);
      float *p = &pixels[(y * IMAGE_SIZE + x) * 4];
      for (int c = 0; c < 3; c++) {
        noise = noise * 1664525u + 1013904223u;
        double tint = 0.6 + 0.4 * cos((x + y) / 90.0 + c * 2);
        p[c] = (float)(shade * tint + (noise / 4294967296.0) * 0.03);
      }
      p[3] = 1;
    }
  }
  return pixels;
}

static int clamp(int v) {
  if (v < 0) return 0;
  return v < IMAGE_SIZE ? v : IMAGE_SIZE - 1;
}

/* @return the index of a pixel's first channel, clamped to the image */
static int at(int x, int y) { return (clamp(y) * IMAGE_SIZE + clamp(x)) * 4; }

/* @return `pixels` after a Gaussian blur of radius 4 along one axis */
static float *blur(const float *pixels, int stepX, int stepY) {
  double weights[9], total = 0;
  for (int i = 0; i < 9; i++) total += weights[i] = exp(-(i - 4.0) * (i - 4.0) / 8);
  float *result = calloc(IMAGE_SIZE * IMAGE_SIZE * 4, sizeof(float));
  for (int y = 0; y < IMAGE_SIZE; y++) {
    for (int x = 0; x < IMAGE_SIZE; x++) {
      for (int i = 0; i < 9; i++) {
        int from = at(x + (i - 4) * stepX, y + (i - 4) * stepY);
        for (int c = 0; c < 4; c++) {
          float *r = &result[at(x, y) + c];
          *r = (float)(*r + (double)pixels[from + c] * weights[i] / total);
        }
      }
    }
  }
  return result;
}

float *structure_tensor(const float *image) {
  float *tensor = malloc(sizeof(float) * IMAGE_SIZE * IMAGE_SIZE * 4);
  for (int y = 0; y < IMAGE_SIZE; y++) {
    for (int x = 0; x < IMAGE_SIZE; x++) {
      double xx = 0, xy = 0, yy = 0;
      for (int c = 0; c < 3; c++) {
        double dx = ((double)image[at(x + 1, y) + c] - image[at(x - 1, y) + c]) / 2;
        double dy = ((double)image[at(x, y + 1) + c] - image[at(x, y - 1) + c]) / 2;
        xx += dx * dx;
        xy += dx * dy;
        yy += dy * dy;
      }
      float *t = &tensor[at(x, y)];
      t[0] = (float)xx, t[1] = (float)xy, t[2] = (float)xy, t[3] = (float)yy;
    }
  }
  float *horizontal = blur(tensor, 1, 0);
  float *result = blur(horizontal, 0, 1);
  free(tensor);
  free(horizontal);
  return result;
}
