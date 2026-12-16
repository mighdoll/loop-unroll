/* Decides what a driver did with a kernel's hints, from the timings and the
 * driver's code. README.md states the same rules for the people who read the
 * results. */
#ifndef VERDICT_H
#define VERDICT_H

#include <stddef.h>

/* Milliseconds per million threads, over the timed rounds. */
typedef struct {
  double median, p10, p90;
} Timing;

typedef enum {
  VARIANT_LOOP,
  VARIANT_UNROLL,
  VARIANT_DONT_UNROLL,
  VARIANT_LET,
  VARIANT_COUNT
} Variant;

/* Whether the driver's compiled code for a variant matches the loop's. */
typedef enum { CODE_UNKNOWN, CODE_SAME, CODE_DIFFERENT } Code;

/* How a variant's speed compares with the loop's. */
typedef enum { SPEED_SAME, SPEED_FASTER, SPEED_SLOWER, SPEED_UNCLEAR } Speed;

typedef struct {
  int present;  // array-64 has no `let` variant
  Timing time;
  Code code;
  int outputOk;
} Measured;

typedef enum {
  OUTCOME_BAD_OUTPUT,
  OUTCOME_ACTED,
  OUTCOME_ACTED_SLOWER,
  OUTCOME_ACTED_SAME_SPEED,
  OUTCOME_ALREADY_UNROLLS,
  OUTCOME_IGNORED,
  OUTCOME_NO_GAIN,
  OUTCOME_NO_DIFFERENCE,
  OUTCOME_UNCLEAR
} Outcome;

/* @return SPEED_FASTER or SPEED_SLOWER if the medians differ by 10% or more
 * and the p10 to p90 ranges don't overlap, SPEED_SAME if the medians are
 * within 5%, and SPEED_UNCLEAR otherwise */
Speed speed_compare(Timing loop, Timing variant);

/* @param m the loop, Unroll, DontUnroll, and `let` variants, by Variant */
Outcome conclude(const Measured m[VARIANT_COUNT]);

/* @return a few words for the results table */
const char *outcome_label(Outcome outcome);

/* Writes a sentence or two that give the conclusion and the numbers that
 * decided it. */
void outcome_explain(Outcome outcome, const Measured m[VARIANT_COUNT], char *out,
                     size_t size);

#endif
