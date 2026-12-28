/* Checks each conclusion in verdict.c with made-up timings.
 * Build and run: cc -Isrc test/verdict_test.c src/verdict.c -o verdict_test */
#include <stdio.h>
#include <string.h>

#include "verdict.h"

static int failures;

#define EXPECT(cond)                                         \
  do {                                                       \
    if (!(cond)) {                                           \
      printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #cond); \
      failures++;                                            \
    }                                                        \
  } while (0)

/* @return a timing with a 2% spread around `median` */
static Timing ms(double median) { return (Timing){median, median * 0.98, median * 1.02}; }

/* @return a kernel's variants with these medians, all outputs correct, and
 * the code unknown. A `let` of 0 leaves that variant out, as for array-64. */
static void variants(Measured m[VARIANT_COUNT], double loop, double unroll, double dontUnroll,
                     double let) {
  double medians[] = {loop, unroll, dontUnroll, let};
  for (int v = 0; v < VARIANT_COUNT; v++) {
    m[v] = (Measured){.present = medians[v] > 0, .time = ms(medians[v]), .outputOk = 1};
  }
}

/* @return the explanation of `m`'s outcome */
static const char *explain(const Measured m[VARIANT_COUNT]) {
  static char text[400];
  outcome_explain(conclude(m), m, text, sizeof text);
  return text;
}

static void test_speed_compare(void) {
  EXPECT(speed_compare(ms(10), ms(9)) == SPEED_FASTER);
  EXPECT(speed_compare(ms(10), ms(11.1)) == SPEED_SLOWER);
  EXPECT(speed_compare(ms(10), ms(10.4)) == SPEED_SAME);
  EXPECT(speed_compare(ms(10), ms(9.6)) == SPEED_SAME);
  EXPECT(speed_compare(ms(10), ms(9.3)) == SPEED_UNCLEAR);
  // 20% faster, but the rounds overlap.
  Timing noisy = {8, 5, 12};
  EXPECT(speed_compare(ms(10), noisy) == SPEED_UNCLEAR);
}

static void test_acted(void) {
  Measured m[VARIANT_COUNT];
  variants(m, 10, 1, 10, 0.9);
  EXPECT(conclude(m) == OUTCOME_ACTED);
  EXPECT(strstr(explain(m), "Unroll 10.00x") != NULL);

  variants(m, 10, 15, 10, 1);
  EXPECT(conclude(m) == OUTCOME_ACTED_SLOWER);

  // Different code with the same speed counts as acting on the hint.
  variants(m, 10, 10.1, 10, 1);
  m[VARIANT_UNROLL].code = CODE_DIFFERENT;
  EXPECT(conclude(m) == OUTCOME_ACTED_SAME_SPEED);
  EXPECT(strstr(explain(m), "with different code") != NULL);
}

static void test_already_unrolls(void) {
  Measured m[VARIANT_COUNT];
  variants(m, 1, 1, 2, 0.99);
  m[VARIANT_UNROLL].code = CODE_SAME;
  m[VARIANT_DONT_UNROLL].code = CODE_DIFFERENT;
  EXPECT(conclude(m) == OUTCOME_ALREADY_UNROLLS);

  // Without the driver's code, the speeds decide.
  variants(m, 1, 1.01, 2, 1);
  EXPECT(conclude(m) == OUTCOME_ALREADY_UNROLLS);

  // array-64 has no `let` variant, so DontUnroll decides.
  variants(m, 1, 1, 2, 0);
  EXPECT(conclude(m) == OUTCOME_ALREADY_UNROLLS);
  EXPECT(strstr(explain(m), "WGSL") == NULL);

  // The same code outweighs a difference in speed.
  variants(m, 1, 0.8, 2, 1);
  m[VARIANT_UNROLL].code = CODE_SAME;
  EXPECT(conclude(m) == OUTCOME_ALREADY_UNROLLS);
}

static void test_already_unrolls_ignoring_hints(void) {
  // array-8 without guards on a Mali-G78, whose driver ignores both hints.
  Measured m[VARIANT_COUNT];
  variants(m, 12.78, 12.79, 12.78, 12.84);
  for (int v = VARIANT_UNROLL; v < VARIANT_COUNT; v++) m[v].code = CODE_SAME;
  EXPECT(conclude(m) == OUTCOME_ALREADY_UNROLLS);
  EXPECT(strstr(explain(m), "DontUnroll doesn't stop it") != NULL);
}

static void test_ignored(void) {
  Measured m[VARIANT_COUNT];
  variants(m, 10, 10, 10, 1);
  EXPECT(conclude(m) == OUTCOME_IGNORED);
  EXPECT(strstr(explain(m), "ignored DontUnroll too") != NULL);

  // The same code from the driver counts as no change, whatever the speed.
  variants(m, 10, 9, 10, 1);
  m[VARIANT_UNROLL].code = CODE_SAME;
  m[VARIANT_DONT_UNROLL].code = CODE_SAME;
  EXPECT(conclude(m) == OUTCOME_IGNORED);
}

static void test_no_gain(void) {
  // The driver reads DontUnroll, but Unroll gains nothing that unrolling in
  // WGSL gains, as with naga's loop counter.
  Measured m[VARIANT_COUNT];
  variants(m, 10, 10, 20, 5);
  EXPECT(conclude(m) == OUTCOME_NO_GAIN);
  EXPECT(strstr(explain(m), "reads the loop control") != NULL);

  variants(m, 10, 10, 9.3, 5);
  EXPECT(conclude(m) == OUTCOME_NO_GAIN);
  EXPECT(strstr(explain(m), "is unclear") != NULL);
}

static void test_no_difference(void) {
  Measured m[VARIANT_COUNT];
  variants(m, 1, 1, 1, 1.02);
  EXPECT(conclude(m) == OUTCOME_NO_DIFFERENCE);

  // Unrolling in WGSL is slower, which leaves nothing for the hint to gain.
  variants(m, 1, 1, 1, 1.5);
  EXPECT(conclude(m) == OUTCOME_NO_DIFFERENCE);

  variants(m, 1, 1, 1, 0);
  EXPECT(conclude(m) == OUTCOME_NO_DIFFERENCE);
}

static void test_unclear(void) {
  Measured m[VARIANT_COUNT];
  variants(m, 1, 0.93, 1, 1);
  EXPECT(conclude(m) == OUTCOME_UNCLEAR);

  variants(m, 1, 1, 1, 0.93);
  EXPECT(conclude(m) == OUTCOME_UNCLEAR);

  variants(m, 1, 1, 0.93, 1);
  EXPECT(conclude(m) == OUTCOME_UNCLEAR);
}

static void test_bad_output(void) {
  Measured m[VARIANT_COUNT];
  variants(m, 10, 1, 10, 1);
  m[VARIANT_UNROLL].outputOk = 0;
  EXPECT(conclude(m) == OUTCOME_BAD_OUTPUT);
  EXPECT(strstr(explain(m), "output of Unroll differs") != NULL);

  // An absent variant has no output to check.
  variants(m, 10, 1, 10, 0);
  m[VARIANT_LET].outputOk = 0;
  EXPECT(conclude(m) == OUTCOME_ACTED);
}

static void test_guard_effect(void) {
  Measured guarded[VARIANT_COUNT], control[VARIANT_COUNT];
  // Without the guards the driver unrolls the loop, and DontUnroll slows it.
  // With them it doesn't, and the loop is as slow as with DontUnroll.
  variants(control, 1, 1, 5, 1);
  variants(guarded, 6, 6, 6, 1);
  EXPECT(guard_effect(guarded, control) == GUARDS_STOP_UNROLLING);
  char text[400];
  guard_explain(guard_effect(guarded, control), guarded, control, text, sizeof text);
  EXPECT(strstr(text, "stop the driver from unrolling") != NULL);
  EXPECT(strstr(text, "takes 6.00x as long. Unroll makes the guarded loop 1.00x") != NULL);
  EXPECT(strstr(text, "takes 6.00x as long") != NULL);

  // Without the guards only Unroll unrolls the loop.
  variants(control, 6, 1, 6, 1);
  variants(guarded, 6, 6, 6, 1);
  EXPECT(guard_effect(guarded, control) == GUARDS_STOP_HINT);

  variants(control, 1, 1, 5, 1);
  variants(guarded, 1.2, 1.2, 6, 1);
  EXPECT(guard_effect(guarded, control) == GUARDS_SAME);

  // The guarded DontUnroll is 7% slower, which is neither a change nor none.
  variants(guarded, 6, 6, 6.42, 1);
  variants(control, 6, 6, 6, 1);
  EXPECT(guard_effect(guarded, control) == GUARDS_UNCLEAR);

  variants(control, 6, 6, 6, 1);
  variants(guarded, 6, 1, 6, 1);
  EXPECT(guard_effect(guarded, control) == GUARDS_OTHER);

  variants(control, 1, 1, 5, 1);
  variants(guarded, 6, 6, 6, 1);
  guarded[VARIANT_LET].outputOk = 0;
  EXPECT(guard_effect(guarded, control) == GUARDS_UNCLEAR);
}

static void test_guard_effect_ignoring_hints(void) {
  // array-8 on a Mali-G78, whose driver ignores both hints.
  Measured guarded[VARIANT_COUNT], control[VARIANT_COUNT];
  variants(guarded, 985, 1010, 1000, 13.3);
  variants(control, 12.78, 12.79, 12.78, 12.84);
  for (int v = VARIANT_UNROLL; v < VARIANT_COUNT; v++) {
    guarded[v].code = v == VARIANT_LET ? CODE_DIFFERENT : CODE_SAME;
    control[v].code = CODE_SAME;
  }
  EXPECT(guard_effect(guarded, control) == GUARDS_STOP_UNROLLING);
  char text[600];
  guard_explain(guard_effect(guarded, control), guarded, control, text, sizeof text);
  EXPECT(strstr(text, "matches the version unrolled in WGSL") != NULL);

  // array-32 there, where unrolling gains nothing.
  variants(guarded, 2675, 2552, 2579, 2987);
  variants(control, 2844, 3093, 3146, 3063);
  for (int v = VARIANT_UNROLL; v < VARIANT_COUNT; v++) {
    guarded[v].code = control[v].code = v == VARIANT_LET ? CODE_DIFFERENT : CODE_SAME;
  }
  EXPECT(guard_effect(guarded, control) == GUARDS_SAME);
}

int main(void) {
  test_speed_compare();
  test_acted();
  test_already_unrolls();
  test_already_unrolls_ignoring_hints();
  test_ignored();
  test_no_gain();
  test_no_difference();
  test_unclear();
  test_bad_output();
  test_guard_effect();
  test_guard_effect_ignoring_hints();
  if (failures) return 1;
  printf("verdict tests passed\n");
  return 0;
}
