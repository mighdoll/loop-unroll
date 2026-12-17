#include "bench.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "kernels.h"
#include "platform.h"
#include "util.h"

enum { maxWorkgroups = 32768, maxRepeats = 4096, warmupRounds = 2 };

static int time_passes(Gpu *g, const Clock *clock, Run *const *runs, int count, double *ms);
static void bind(VkCommandBuffer cb, const Run *run);

Clock bench_clock(Gpu *g, Run probe, int allowTimestamps) {
  if (allowTimestamps && g->timestampBits) {
    // The test page's target. Native timestamps are exact enough for shorter
    // passes, but longer ones vary less.
    Clock clock = {"GPU timestamps", 10, 1};
    double ms[3];
    Run *three[] = {&probe, &probe, &probe};
    if (bench_calibrate(g, &clock, &probe) == 0 && time_passes(g, &clock, three, 3, ms) == 0) {
      return clock;
    }
  }
  // The wall clock includes the time to submit and to wait, so its passes
  // are long compared with that delay.
  double delay = 0;
  for (int i = 0; i < 2; i++) {
    double start = clock_ms();
    gpu_submit(g, NULL, 0);
    delay = clock_ms() - start;
  }
  return (Clock){"wall clock", fmax(40, delay * 8), 0};
}

int bench_calibrate(Gpu *g, const Clock *clock, Run *run) {
  while (run->repeats < maxRepeats) {
    double ms[3];
    Run *three[] = {run, run, run};
    if (time_passes(g, clock, three, 3, ms)) return -1;
    double fastest = fmin(ms[0], fmin(ms[1], ms[2]));
    if (fastest >= clock->target * 0.7) return 0;
    double growth = fmin(4, fmax(1.5, clock->target / fmax(fastest, 0.01)));
    if (run->workgroups < maxWorkgroups) {
      run->workgroups = (uint32_t)fmin(maxWorkgroups, ceil(run->workgroups * growth));
    } else {
      run->repeats = (uint32_t)ceil(run->repeats * growth);
    }
  }
  return -1;
}

int bench_rounds(Gpu *g, const Clock *clock, Run *const *runs, int count, int rounds,
                 Timing *timings) {
  // Variants take turns, so that a change in clock speed affects them alike.
  int total = (rounds + warmupRounds) * count;
  Run **all = xcalloc(total, sizeof *all);
  for (int i = 0; i < total; i++) all[i] = runs[i % count];
  double *ms = xcalloc(total, sizeof *ms);
  int result = time_passes(g, clock, all, total, ms);
  double *own = xcalloc(rounds, sizeof *own);
  for (int v = 0; v < count; v++) {
    double millions = (double)runs[v]->workgroups * WORKGROUP_SIZE * runs[v]->repeats / 1e6;
    for (int r = 0; r < rounds; r++) own[r] = ms[(r + warmupRounds) * count + v] / millions;
    timings[v] = bench_stats(own, rounds);
  }
  free(own);
  free(ms);
  free(all);
  return result;
}

void bench_output(Gpu *g, const Run *run, uint32_t workgroups, float *out) {
  VkCommandBuffer cb = gpu_commands(g, 1)[0];
  gpu_begin(cb);
  // Zeroes the output first, so that a variant that writes nothing can't
  // pass with the output of the one before.
  gpu_barrier(cb, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_ACCESS_SHADER_WRITE_BIT,
              VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT);
  vkCmdFillBuffer(cb, g->dst.buffer, 0, VK_WHOLE_SIZE, 0);
  gpu_barrier(cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT,
              VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
              VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT);
  bind(cb, run);
  vkCmdDispatch(cb, workgroups, 1, 1);
  gpu_barrier(cb, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_ACCESS_SHADER_WRITE_BIT,
              VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_READ_BIT);
  VkBufferCopy region = {.size = THREAD_PERIOD * 16};
  vkCmdCopyBuffer(cb, g->dst.buffer, g->readback.buffer, 1, &region);
  gpu_barrier(cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT,
              VK_PIPELINE_STAGE_HOST_BIT, VK_ACCESS_HOST_READ_BIT);
  CHECK(vkEndCommandBuffer(cb));
  gpu_submit(g, &cb, 1);
  memcpy(out, g->readback.mapped, THREAD_PERIOD * 16);
}

static int compare_doubles(const void *a, const void *b) {
  double x = *(const double *)a, y = *(const double *)b;
  return (x > y) - (x < y);
}

Timing bench_stats(double *samples, int count) {
  qsort(samples, count, sizeof *samples, compare_doubles);
#define AT(p) samples[(int)round((p) * (count - 1))]
  return (Timing){AT(0.5), AT(0.1), AT(0.9)};
#undef AT
}

/* Binds the run's pipeline and descriptor set, and sets the zero that Dawn
 * passes to its control-flow guards. */
static void bind(VkCommandBuffer cb, const Run *run) {
  vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_COMPUTE, run->pipeline);
  vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_COMPUTE, run->layout, 0, 1, &run->set, 0,
                          NULL);
  const uint32_t zero = 0;
  if (run->pushZero) {
    vkCmdPushConstants(cb, run->layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof zero, &zero);
  }
}

/* Records one pass: `run->repeats` dispatches, between timestamps `query`
 * and `query` + 1 unless `query` is negative. */
static void record_pass(Gpu *g, VkCommandBuffer cb, const Run *run, int query) {
  gpu_begin(cb);
  // The barrier makes the pass wait for the one before, so that passes don't
  // overlap, and the first timestamp marks this pass's start.
  gpu_compute_barrier(cb);
  if (query >= 0) {
    vkCmdWriteTimestamp(cb, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, g->queries, (uint32_t)query);
  }
  bind(cb, run);
  for (uint32_t i = 0; i < run->repeats; i++) {
    // WebGPU orders dispatches that write the same buffer, as this does.
    if (i) gpu_compute_barrier(cb);
    vkCmdDispatch(cb, run->workgroups, 1, 1);
  }
  if (query >= 0) {
    vkCmdWriteTimestamp(cb, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, g->queries, (uint32_t)query + 1);
  }
  CHECK(vkEndCommandBuffer(cb));
}

/* Gives each pass its own pair of timestamps, and submits all the passes
 * before it waits, so that the GPU stays busy. An idle GPU lowers its clock
 * speed. @return -1 if the timestamps are out of order or don't advance */
static int time_with_timestamps(Gpu *g, Run *const *runs, int count, double *ms) {
  uint32_t queries = 2 * (uint32_t)count;
  gpu_reserve_queries(g, queries);
  VkCommandBuffer *cbs = gpu_commands(g, (uint32_t)count + 1);
  gpu_begin(cbs[0]);
  vkCmdResetQueryPool(cbs[0], g->queries, 0, queries);
  CHECK(vkEndCommandBuffer(cbs[0]));
  for (int i = 0; i < count; i++) record_pass(g, cbs[i + 1], runs[i], 2 * i);
  gpu_submit(g, cbs, (uint32_t)count + 1);
  uint64_t *t = xcalloc(queries, sizeof *t);
  CHECK(vkGetQueryPoolResults(g->dev, g->queries, 0, queries, queries * sizeof *t, t, sizeof *t,
                              VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WAIT_BIT));
  // A timestamp counter can wrap around within its valid bits, so each step
  // is taken modulo `mask`, and a step of more than half of it is a step back.
  uint64_t mask = g->timestampBits >= 64 ? ~0ull : (1ull << g->timestampBits) - 1;
  int ordered = ((t[queries - 1] - t[0]) & mask) != 0;
  for (uint32_t i = 1; i < queries; i++) ordered &= ((t[i] - t[i - 1]) & mask) <= mask / 2;
  double period = g->device->props.limits.timestampPeriod;
  for (int i = 0; i < count; i++) ms[i] = (double)((t[2 * i + 1] - t[2 * i]) & mask) * period / 1e6;
  free(t);
  return ordered ? 0 : -1;
}

/* Submits each pass alone, and times it from submit to finish. */
static void time_with_wall_clock(Gpu *g, Run *const *runs, int count, double *ms) {
  for (int i = 0; i < count; i++) {
    VkCommandBuffer cb = gpu_commands(g, 1)[0];
    record_pass(g, cb, runs[i], -1);
    double start = clock_ms();
    gpu_submit(g, &cb, 1);
    ms[i] = clock_ms() - start;
  }
}

/* Runs one pass per entry of `runs`. @return 0, or -1 if the timestamps
 * failed */
static int time_passes(Gpu *g, const Clock *clock, Run *const *runs, int count, double *ms) {
  if (clock->timestamps) return time_with_timestamps(g, runs, count, ms);
  time_with_wall_clock(g, runs, count, ms);
  return 0;
}
