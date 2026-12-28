/* The results, and the text that shows them: a short summary on the
 * console, and a fuller report file to send back. */
#ifndef REPORT_H
#define REPORT_H

#include <stdint.h>
#include <stdio.h>

#include "bench.h"
#include "compile.h"
#include "gpu.h"
#include "kernels.h"
#include "spirv.h"
#include "verdict.h"

/* The sets of modules. report_order() gives the order they run and appear
 * in. */
typedef enum { SET_TINT, SET_ARM, SET_ARM_NOGUARD, SET_RECONV, SET_NAGA, SET_COUNT } Set;

/* the PCI vendor ID of Arm's GPUs */
enum { armVendor = 0x13b5 };

/* the directories under spv/ */
extern const char *const setDirs[SET_COUNT];
/* the file name endings in spv/, by Variant */
extern const char *const variantFiles[VARIANT_COUNT];

typedef struct {
  int present;
  const SpvModule *module;
  LoopControls controls;
  Compiled compiled;
  Run run;
  Timing time;
  int outputOk;
  /* the largest difference from Tint's loop, as a fraction of the tolerance */
  double worst;
  /* compared with the loop of the same set */
  Code code;
  /* the pipeline cache data, which the report records but which doesn't
   * decide anything */
  size_t cacheSize;
  uint64_t cacheHash;
} VariantResult;

typedef struct {
  int ran;
  /* why the set didn't run */
  char note[240];
  /* 1 if it might crash the driver, so that it runs after everything else */
  int deferred;
  /* 1 if the driver's statistics compare the variants' code */
  int byStatistics;
  VariantResult v[VARIANT_COUNT];
  Outcome outcome;
} SetResult;

typedef struct {
  const Kernel *kernel;
  int done;
  /* why the kernel didn't run */
  char skipped[240];
  uint32_t checkedThreads;
  double seconds;
  /* the loop's code with maximal reconvergence, compared with Tint's loop */
  Code reconvergenceLoopCode;
  SetResult sets[SET_COUNT];
} KernelResult;

typedef struct {
  Gpu *gpu;
  char os[256];
  /* name is null until the first kernel runs */
  Clock clock;
  int rounds;
  /* 1 with --compile-only, which compares the code without timing */
  int compileOnly;
  KernelResult *kernels;
  int kernelCount;
  /* the reason the run stopped early, or empty */
  char stopped[600];
} Report;

/* Writes the order of the sets: on an Arm GPU, the set that Chrome sends to
 * Arm GPUs first. */
void report_order(const Gpu *g, Set order[SET_COUNT]);

/* Fills `m` from a set's results, for conclude() and outcome_explain(). */
void set_measured(const SetResult *s, Measured m[VARIANT_COUNT]);

/* Prints the device, the driver, and the operating system. */
void report_header(FILE *f, const Report *r);

/* Prints the tables and conclusions. `full` adds every conclusion for the
 * set with maximal reconvergence, where the summary has only those that
 * differ from Tint's set. */
void report_results(FILE *f, const Report *r, int full);

/* Writes the report file: the header, the results, the measurements behind
 * them, and the notice for the Kuwahara kernel.
 * @return 0, or -1 if the file couldn't be written */
int report_write(const Report *r, const char *path);

/* Prints what the program does, and the license notice. */
void report_about(FILE *f);

#endif
