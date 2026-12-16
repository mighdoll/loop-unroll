/* The kernels of the test page (web/src/Kernels.ts), and their inputs. */
#ifndef KERNELS_H
#define KERNELS_H

#include <stdint.h>

/* Threads whose index differs by a multiple of this do the same work and
 * write the same value to the same element, so any dispatch size is valid. */
#define THREAD_PERIOD 65536
#define WORKGROUP_SIZE 64
#define IMAGE_SIZE 256

typedef struct {
  const char *id;
  const char *label;
  /* the `for` loops over a constant count, which get the hints */
  int countedLoops;
  /* 1 if bindings 0 and 3 are textures. Otherwise binding 0 is a storage
   * buffer of random values. */
  int usesImages;
  /* 0 for array-64, which has no version unrolled in WGSL */
  int hasLet;
  /* the uniform at binding 2 */
  uint32_t params[4];
} Kernel;

extern const Kernel kernels[];
extern const int kernelCount;

/* @return THREAD_PERIOD vec4s of repeatable random values in [0, 1) */
float *input_data(void);

/* @return the image with stripes, rings, and edges that the Kuwahara kernel
 * filters, as IMAGE_SIZE squared rgba floats */
float *test_image(void);

/* @return `image`'s structure tensor (xx, xy, xy, yy), blurred */
float *structure_tensor(const float *image);

#endif
