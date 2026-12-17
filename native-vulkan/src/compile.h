/* Compiles each variant into a pipeline, and records what the driver tells
 * about the code: its statistics, and the size of its pipeline cache data. */
#ifndef COMPILE_H
#define COMPILE_H

#include <stddef.h>
#include <stdint.h>

#include "gpu.h"
#include "spirv.h"
#include "verdict.h"

typedef struct {
  /* after the executable's name when the pipeline has several */
  char name[160];
  char value[40];
  /* set on the loop's statistics for those that can't show a difference in
   * code, by compile_mark_unstable() */
  int ignored;
} Statistic;

typedef struct {
  Statistic *items;
  int count;
} Statistics;

typedef struct {
  uint8_t *data;
  size_t size;
} Blob;

typedef struct {
  VkResult result;
  VkPipeline pipeline;
  double ms;
  /* empty without VK_KHR_pipeline_executable_properties */
  Statistics stats;
  Blob cache;
} Compiled;

/* Compiles `module` as browsers do, with an empty pipeline cache of its own,
 * for timing. With VK_KHR_pipeline_executable_properties it compiles the
 * module again with VK_PIPELINE_CREATE_CAPTURE_STATISTICS_BIT_KHR, which
 * browsers don't set, to read the statistics. */
Compiled compile(Gpu *g, VkPipelineLayout layout, const SpvModule *module);
void compiled_free(Gpu *g, Compiled *c);

/* Marks the loop's statistics that can't show a difference in code: those
 * named as hashes, since a driver may compute them from the SPIR-V, which
 * the hints change, and those that differ in `again`, a second compile of the
 * loop. */
void compile_mark_unstable(Statistics *loop, const Statistics *again);

/* @return CODE_SAME if every statistic that the loop doesn't ignore is the
 * same, CODE_DIFFERENT if one differs, and CODE_UNKNOWN without statistics */
Code compare_statistics(const Statistics *loop, const Statistics *variant);

/* @return an FNV-1a hash of the data after the 32 byte cache header */
uint64_t blob_hash(const Blob *b);

#endif
