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

/* What Dawn's control-flow guards do to a kernel's conclusion, from the
 * guarded set and its control without guards. */
typedef enum {
  GUARDS_UNCLEAR,
  GUARDS_SAME,
  GUARDS_STOP_UNROLLING,
  GUARDS_STOP_HINT,
  GUARDS_OTHER
} GuardEffect;

/* @return GUARDS_STOP_UNROLLING if the driver unrolls only the control by
 * itself. That's so if DontUnroll changes the control's loop and not the
 * guarded loop, or, on a driver that ignores DontUnroll, if the control's
 * loop matches its `let` variant and the guarded loop is slower than both its
 * own `let` variant and the control's loop.
 * @return GUARDS_STOP_HINT if Unroll changes only the control's loop,
 * GUARDS_SAME if each hint changes both loops or neither, GUARDS_UNCLEAR if
 * an output differs or a change is unclear, and GUARDS_OTHER otherwise
 * @param guarded the guarded set's variants, by Variant
 * @param control its control's */
GuardEffect guard_effect(const Measured guarded[VARIANT_COUNT],
                         const Measured control[VARIANT_COUNT]);

/* @return a few words for the results table */
const char *outcome_label(Outcome outcome);

/* @return a few words for the guards column */
const char *guard_label(GuardEffect effect);

/* Writes a sentence or two on what the guards do, with the numbers. */
void guard_explain(GuardEffect effect, const Measured guarded[VARIANT_COUNT],
                   const Measured control[VARIANT_COUNT], char *out, size_t size);

/* Writes a sentence or two that give the conclusion and the numbers that
 * decided it. */
void outcome_explain(Outcome outcome, const Measured m[VARIANT_COUNT], char *out,
                     size_t size);

#endif
