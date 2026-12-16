#include "verdict.h"

#include <stdio.h>
#include <string.h>

/* Whether a hint changed what the driver compiled. */
typedef enum { CHANGE_NO, CHANGE_YES, CHANGE_UNKNOWN } Change;

static const char *const variantNames[] = {"the loop", "Unroll", "DontUnroll", "WGSL let"};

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
  if (dontUnroll == CHANGE_NO) return OUTCOME_NO_DIFFERENCE;
  return OUTCOME_UNCLEAR;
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
