#include "verdict.h"

#include <stdio.h>
#include <string.h>

/* Whether a hint changed what the driver compiled. */
typedef enum { CHANGE_NO, CHANGE_YES, CHANGE_UNKNOWN } Change;

static const char *const variantNames[] = {"the loop", "Unroll", "DontUnroll", "WGSL let"};

static double speedup(const Measured m[], Variant v);
static void let_clause(const Measured m[], char *out, size_t size);

Speed speed_compare(Timing loop, Timing variant) {
  double ratio = loop.median / variant.median;
  if (ratio >= 1.10 && variant.p90 < loop.p10) return SPEED_FASTER;
  if (ratio <= 1 / 1.10 && variant.p10 > loop.p90) return SPEED_SLOWER;
  if (ratio <= 1.05 && ratio >= 1 / 1.05) return SPEED_SAME;
  return SPEED_UNCLEAR;
}

/* @return whether the driver compiled `v` differently from the loop. The
 * driver's code decides when it's known, and the speed otherwise. */
static Change changed(const Measured *loop, const Measured *v) {
  if (v->code == CODE_SAME) return CHANGE_NO;
  if (v->code == CODE_DIFFERENT) return CHANGE_YES;
  switch (speed_compare(loop->time, v->time)) {
    case SPEED_SAME:
      return CHANGE_NO;
    case SPEED_UNCLEAR:
      return CHANGE_UNKNOWN;
    default:
      return CHANGE_YES;
  }
}

Outcome conclude(const Measured m[VARIANT_COUNT]) {
  for (int v = 0; v < VARIANT_COUNT; v++) {
    if (m[v].present && !m[v].outputOk) return OUTCOME_BAD_OUTPUT;
  }
  const Measured *loop = &m[VARIANT_LOOP];
  Change unroll = changed(loop, &m[VARIANT_UNROLL]);
  if (unroll == CHANGE_YES) {
    Speed speed = speed_compare(loop->time, m[VARIANT_UNROLL].time);
    if (speed == SPEED_FASTER) return OUTCOME_ACTED;
    if (speed == SPEED_SLOWER) return OUTCOME_ACTED_SLOWER;
    return OUTCOME_ACTED_SAME_SPEED;
  }
  if (unroll == CHANGE_UNKNOWN) return OUTCOME_UNCLEAR;

  // Unroll changed nothing. DontUnroll shows whether the driver reads the
  // loop control at all, and unrolling in WGSL whether there was anything to
  // gain.
  Change dontUnroll = changed(loop, &m[VARIANT_DONT_UNROLL]);
  if (m[VARIANT_LET].present) {
    Speed gain = speed_compare(loop->time, m[VARIANT_LET].time);
    if (gain == SPEED_FASTER) return dontUnroll == CHANGE_NO ? OUTCOME_IGNORED : OUTCOME_NO_GAIN;
    if (gain == SPEED_UNCLEAR) return OUTCOME_UNCLEAR;
  }
  if (dontUnroll == CHANGE_YES) return OUTCOME_ALREADY_UNROLLS;
  // The same code as the `let` variant means that the loop is gone, even on a
  // driver that ignores DontUnroll, such as Arm's.
  if (m[VARIANT_LET].present && m[VARIANT_LET].code == CODE_SAME) return OUTCOME_ALREADY_UNROLLS;
  if (dontUnroll == CHANGE_NO) return OUTCOME_NO_DIFFERENCE;
  return OUTCOME_UNCLEAR;
}

/* @return whether only the control's loop is unrolled, on a driver that
 * ignores DontUnroll, by comparing each loop with its `let` variant */
static int only_control_matches_let(const Measured guarded[VARIANT_COUNT],
                                    const Measured control[VARIANT_COUNT]) {
  if (!guarded[VARIANT_LET].present || !control[VARIANT_LET].present) return 0;
  Timing loop = guarded[VARIANT_LOOP].time;
  return changed(&control[VARIANT_LOOP], &control[VARIANT_LET]) == CHANGE_NO &&
         speed_compare(loop, guarded[VARIANT_LET].time) == SPEED_FASTER &&
         speed_compare(loop, control[VARIANT_LOOP].time) == SPEED_FASTER;
}

GuardEffect guard_effect(const Measured guarded[VARIANT_COUNT],
                         const Measured control[VARIANT_COUNT]) {
  for (int v = 0; v < VARIANT_COUNT; v++) {
    if (guarded[v].present && !guarded[v].outputOk) return GUARDS_UNCLEAR;
    if (control[v].present && !control[v].outputOk) return GUARDS_UNCLEAR;
  }
  // DontUnroll changes a loop that the driver unrolls by itself, and Unroll
  // one that it unrolls only when asked.
  Change guardedDont = changed(&guarded[VARIANT_LOOP], &guarded[VARIANT_DONT_UNROLL]);
  Change controlDont = changed(&control[VARIANT_LOOP], &control[VARIANT_DONT_UNROLL]);
  Change guardedUnroll = changed(&guarded[VARIANT_LOOP], &guarded[VARIANT_UNROLL]);
  Change controlUnroll = changed(&control[VARIANT_LOOP], &control[VARIANT_UNROLL]);
  if (controlDont == CHANGE_YES && guardedDont == CHANGE_NO) return GUARDS_STOP_UNROLLING;
  if (controlDont == CHANGE_NO && guardedDont == CHANGE_NO &&
      only_control_matches_let(guarded, control)) {
    return GUARDS_STOP_UNROLLING;
  }
  if (controlUnroll == CHANGE_YES && guardedUnroll == CHANGE_NO) return GUARDS_STOP_HINT;
  Change all[] = {guardedDont, controlDont, guardedUnroll, controlUnroll};
  for (int i = 0; i < 4; i++) {
    if (all[i] == CHANGE_UNKNOWN) return GUARDS_UNCLEAR;
  }
  if (guardedDont == controlDont && guardedUnroll == controlUnroll) return GUARDS_SAME;
  return GUARDS_OTHER;
}

const char *guard_label(GuardEffect effect) {
  switch (effect) {
    case GUARDS_SAME:
      return "no change";
    case GUARDS_STOP_UNROLLING:
      return "stop unroll";
    case GUARDS_STOP_HINT:
      return "stop hint";
    case GUARDS_OTHER:
      return "changed";
    default:
      return "unclear";
  }
}

void guard_explain(GuardEffect effect, const Measured guarded[VARIANT_COUNT],
                   const Measured control[VARIANT_COUNT], char *out, size_t size) {
  double slowdown = guarded[VARIANT_LOOP].time.median / control[VARIANT_LOOP].time.median;
  char numbers[240];
  snprintf(numbers, sizeof numbers,
           "With the guards the loop takes %.2fx as long. Unroll makes the guarded loop "
           "%.2fx as fast",
           slowdown, speedup(guarded, VARIANT_UNROLL));
  let_clause(guarded, numbers, sizeof numbers);
  switch (effect) {
    case GUARDS_STOP_UNROLLING:
      if (changed(&control[VARIANT_LOOP], &control[VARIANT_DONT_UNROLL]) == CHANGE_NO) {
        snprintf(out, size,
                 "The guards stop the driver from unrolling this loop by itself. Without "
                 "them the loop matches the version unrolled in WGSL (%.2fx), and with them "
                 "it's slower. %s.",
                 speedup(control, VARIANT_LET), numbers);
        break;
      }
      snprintf(out, size,
               "The guards stop the driver from unrolling this loop by itself. Without them "
               "DontUnroll changes the loop (%.2fx), and with them it doesn't (%.2fx). %s.",
               speedup(control, VARIANT_DONT_UNROLL), speedup(guarded, VARIANT_DONT_UNROLL),
               numbers);
      break;
    case GUARDS_STOP_HINT:
      snprintf(out, size,
               "The guards stop the hint from working. Without them Unroll changes the loop "
               "(%.2fx), and with them it doesn't. %s.",
               speedup(control, VARIANT_UNROLL), numbers);
      break;
    case GUARDS_SAME:
      snprintf(out, size, "The guards don't change what the hints do. %s.", numbers);
      break;
    case GUARDS_OTHER:
      snprintf(out, size,
               "The guards change what the hints do. Without them DontUnroll makes the loop "
               "%.2fx as fast and Unroll %.2fx. %s.",
               speedup(control, VARIANT_DONT_UNROLL), speedup(control, VARIANT_UNROLL),
               numbers);
      break;
    default:
      snprintf(out, size, "Whether the guards change what the hints do is unclear. %s.",
               numbers);
  }
}

const char *outcome_label(Outcome outcome) {
  switch (outcome) {
    case OUTCOME_BAD_OUTPUT:
      return "output differs";
    case OUTCOME_ACTED:
      return "acted on the hint";
    case OUTCOME_ACTED_SLOWER:
      return "acted, slower";
    case OUTCOME_ACTED_SAME_SPEED:
      return "acted, same speed";
    case OUTCOME_ALREADY_UNROLLS:
      return "already unrolls";
    case OUTCOME_IGNORED:
      return "ignored the hint";
    case OUTCOME_NO_GAIN:
      return "hint didn't help";
    case OUTCOME_NO_DIFFERENCE:
      return "no difference";
    default:
      return "unclear";
  }
}

static double speedup(const Measured m[], Variant v) {
  return m[VARIANT_LOOP].time.median / m[v].time.median;
}

/* @return " with the same code" or " with different code", when the code
 * is known */
static const char *code_note(Code code) {
  if (code == CODE_SAME) return ", with the same code";
  if (code == CODE_DIFFERENT) return ", with different code";
  return "";
}

/* Appends ", and unrolled in WGSL N.NNx" when the kernel has a `let`
 * variant. */
static void let_clause(const Measured m[], char *out, size_t size) {
  if (!m[VARIANT_LET].present) return;
  size_t n = strlen(out);
  snprintf(out + n, size - n, ", and unrolled in WGSL %.2fx", speedup(m, VARIANT_LET));
}

void outcome_explain(Outcome outcome, const Measured m[VARIANT_COUNT], char *out,
                     size_t size) {
  double unroll = speedup(m, VARIANT_UNROLL), dontUnroll = speedup(m, VARIANT_DONT_UNROLL);
  const char *unrollCode = code_note(m[VARIANT_UNROLL].code);
  const char *dontCode = code_note(m[VARIANT_DONT_UNROLL].code);
  char speeds[160];
  snprintf(speeds, sizeof speeds, "Unroll %.2fx%s, DontUnroll %.2fx%s", unroll, unrollCode,
           dontUnroll, dontCode);
  let_clause(m, speeds, sizeof speeds);
  switch (outcome) {
    case OUTCOME_BAD_OUTPUT: {
      char names[80] = "";
      for (int v = 0; v < VARIANT_COUNT; v++) {
        if (!m[v].present || m[v].outputOk) continue;
        size_t n = strlen(names);
        snprintf(names + n, sizeof names - n, "%s%s", n ? ", " : "", variantNames[v]);
      }
      snprintf(out, size,
               "The output of %s differs from Tint's loop, so these timings aren't "
               "comparable.",
               names);
      break;
    }
    case OUTCOME_ACTED:
    case OUTCOME_ACTED_SLOWER:
    case OUTCOME_ACTED_SAME_SPEED: {
      const char *effect = "Whether the speed changed is unclear";
      if (outcome == OUTCOME_ACTED) effect = "The hint made the loop faster";
      else if (outcome == OUTCOME_ACTED_SLOWER) effect = "The hint made the loop slower";
      else if (speed_compare(m[VARIANT_LOOP].time, m[VARIANT_UNROLL].time) == SPEED_SAME) {
        effect = "The speed is about the same";
      }
      snprintf(out, size, "The driver acted on the hint. %s (%s).", effect, speeds);
      break;
    }
    case OUTCOME_IGNORED:
      snprintf(out, size,
               "The driver ignored the hint, though unrolling in WGSL makes the loop "
               "faster (%s). It ignored DontUnroll too.",
               speeds);
      break;
    case OUTCOME_NO_GAIN: {
      const char *reads =
          changed(&m[VARIANT_LOOP], &m[VARIANT_DONT_UNROLL]) == CHANGE_YES
              ? "DontUnroll does change the loop, so the driver reads the loop control. "
                "It may unroll the loop already, but not as well as unrolling in WGSL, or "
                "it may be unable to unroll it."
              : "Whether DontUnroll changes the loop is unclear.";
      snprintf(out, size,
               "The hint changes nothing, but unrolling in WGSL makes the loop faster "
               "(%s). %s",
               speeds, reads);
      break;
    }
    case OUTCOME_ALREADY_UNROLLS:
      if (changed(&m[VARIANT_LOOP], &m[VARIANT_DONT_UNROLL]) != CHANGE_YES) {
        snprintf(out, size,
                 "The driver already unrolls this loop, to the same code as unrolling in "
                 "WGSL. Unroll doesn't change it, and DontUnroll doesn't stop it (%s).",
                 speeds);
        break;
      }
      snprintf(out, size,
               "The driver already unrolls this loop. Unroll changes nothing, but "
               "DontUnroll does (%s).",
               speeds);
      break;
    case OUTCOME_NO_DIFFERENCE:
      snprintf(out, size,
               "Neither hint makes a difference (%s). Either the driver ignores loop "
               "controls, or unrolling doesn't matter for this loop.",
               speeds);
      break;
    default:
      snprintf(out, size,
               "The timings vary too much to tell (%s). Running again may help.", speeds);
  }
}
