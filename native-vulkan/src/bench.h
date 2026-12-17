/* Times passes of compute dispatches as web/src/Bench.ts does: each pass is
 * sized to take about the clock's target time, variants take turns, the
 * first rounds are dropped, and the result is the median. */
#ifndef BENCH_H
#define BENCH_H

#include <stdint.h>

#include "gpu.h"
#include "verdict.h"

/* One variant's pipeline, and the dispatches in each of its passes. */
typedef struct {
  VkPipeline pipeline;
  VkPipelineLayout layout;
  VkDescriptorSet set;
  /* 1 if the pipeline reads a zero from its push constants, as Dawn's
   * control-flow guards do */
  int pushZero;
  uint32_t workgroups;
  /* dispatches per pass */
  uint32_t repeats;
} Run;

typedef struct {
  /* "GPU timestamps" or "wall clock" */
  const char *name;
  /* the pass length to aim for, in ms */
  double target;
  int timestamps;
} Clock;

/* @return a clock based on GPU timestamps if `allowTimestamps` and they work
 * for `probe`, and the wall clock otherwise */
Clock bench_clock(Gpu *g, Run probe, int allowTimestamps);

/* Raises the run's dispatch size, and then its dispatch count, until a pass
 * takes about the clock's target time. It grows in steps of at most 4x,
 * because a pass that takes seconds can reset the GPU.
 * @return 0, or -1 if no size takes a measurable time or the timestamps are
 * out of order */
int bench_calibrate(Gpu *g, const Clock *clock, Run *run);

/* Times `rounds` rounds of `runs`, after warmup rounds that it drops.
 * @return 0, or -1 if the timestamps are out of order */
int bench_rounds(Gpu *g, const Clock *clock, Run *const *runs, int count, int rounds,
                 Timing *timings);

/* Runs `workgroups` workgroups once and copies the output to `out`, which
 * holds a vec4 per thread. */
void bench_output(Gpu *g, const Run *run, uint32_t workgroups, float *out);

/* @return the median, p10, and p90 of `samples`, which it sorts */
Timing bench_stats(double *samples, int count);

#endif
