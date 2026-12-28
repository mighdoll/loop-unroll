#include "report.h"

#include <string.h>

const char *const setDirs[SET_COUNT] = {"tint", "tint-arm", "tint-arm-noguard", "tint-reconv",
                                        "naga"};
const char *const variantFiles[VARIANT_COUNT] = {"loop", "unroll", "dontunroll", "let"};

static const char *const programName = "loop-unroll-vulkan 1";
static const char *const setTitles[SET_COUNT] = {
    "Tint's SPIR-V, as Chrome sends it to GPUs without control-flow guards",
    "Tint's SPIR-V, as Chrome 160 sends it to Arm GPUs, with control-flow guards",
    "The same as Chrome 160 sends to Arm GPUs, without the guards",
    "Tint's SPIR-V with maximal reconvergence, which Chrome doesn't use yet",
    "naga's SPIR-V, as Firefox sends it"};
static const char *const setNames[SET_COUNT] = {
    "Tint", "Tint for Arm GPUs, with guards", "Tint for Arm GPUs, without guards",
    "Tint with maximal reconvergence", "naga"};
static const char *const variantNames[VARIANT_COUNT] = {"loop", "Unroll", "DontUnroll",
                                                        "WGSL let"};
enum { width = 78, indent = 10 };

static void print_table(FILE *f, const Report *r, Set s);
static void print_conclusions(FILE *f, const Report *r, Set s);
static void print_guards(FILE *f, const Report *r);
static void print_reconvergence(FILE *f, const Report *r, int full);
static void print_details(FILE *f, const Report *r);
static void print_wrapped(FILE *f, const char *label, const char *text);

void report_order(const Gpu *g, Set order[SET_COUNT]) {
  static const Set arm[] = {SET_ARM, SET_ARM_NOGUARD, SET_TINT, SET_NAGA, SET_RECONV};
  static const Set other[] = {SET_TINT, SET_NAGA, SET_ARM, SET_ARM_NOGUARD, SET_RECONV};
  memcpy(order, g->device->props.vendorID == armVendor ? arm : other, sizeof arm);
}

void set_measured(const SetResult *s, Measured m[VARIANT_COUNT]) {
  for (int v = 0; v < VARIANT_COUNT; v++) {
    const VariantResult *vr = &s->v[v];
    m[v] = (Measured){vr->present, vr->time, vr->code, vr->outputOk};
  }
}

static const char *type_name(VkPhysicalDeviceType type) {
  switch (type) {
    case VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU:
      return "discrete GPU";
    case VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU:
      return "integrated GPU";
    case VK_PHYSICAL_DEVICE_TYPE_VIRTUAL_GPU:
      return "virtual GPU";
    case VK_PHYSICAL_DEVICE_TYPE_CPU:
      return "CPU";
    default:
      return "other device";
  }
}

void report_header(FILE *f, const Report *r) {
  const Gpu *g = r->gpu;
  const Device *d = g->device;
  char driver[48], api[24], loader[24];
  gpu_driver_version(d, driver, sizeof driver);
  gpu_version(d->props.apiVersion, api, sizeof api);
  gpu_version(g->loaderVersion, loader, sizeof loader);
  fprintf(f, "%s, loops with and without SPIR-V unroll hints\n\n", programName);
  fprintf(f, "%-23s%s, %s, vendor 0x%04x, device 0x%04x\n", "GPU", d->props.deviceName,
          type_name(d->props.deviceType), d->props.vendorID, d->props.deviceID);
  if (d->driverName[0]) {
    fprintf(f, "%-23s%s, %s, version %s\n", "Driver", d->driverName, d->driverInfo, driver);
  } else {
    fprintf(f, "%-23sversion %s\n", "Driver", driver);
  }
  fprintf(f, "%-23s%s, loader %s\n", "Vulkan", api, loader);
  fprintf(f, "%-23s%s\n", "OS", r->os);
  fprintf(f, "%-23s%s\n", "Driver statistics", g->hasStatistics ? "yes" : "no");
  fprintf(f, "%-23s%s\n", "Maximal reconvergence",
          g->hasReconvergence ? "yes" : "not supported");
  if (r->clock.name) {
    fprintf(f, "%-23s%s, passes of about %.0f ms\n", "Clock", r->clock.name, r->clock.target);
  }
}

void report_results(FILE *f, const Report *r, int full) {
  if (r->compileOnly) {
    fprintf(f,
            "\nCompiled without timing. Each column says whether the driver compiled the\n"
            "variant to the same code as the loop, where the driver reports\n"
            "statistics.\n");
  } else {
    fprintf(f,
          "\nEach number is a speedup over the loop, from the median of %d rounds:\n"
          "2.00x is twice as fast. = marks a variant that the driver compiled to the\n"
          "same code as the loop, and ~ one with different code, where the driver\n"
          "reports statistics. loop ms is the loop's time in ms per million threads.\n"
          "The guards column says what Dawn's control-flow guards change, from the\n"
          "set without them. README.md explains each conclusion.\n",
          r->rounds);
  }
  // The summary has the conclusions for the first set, and the file has
  // them for every set.
  Set order[SET_COUNT];
  report_order(r->gpu, order);
  for (int i = 0; i < SET_COUNT; i++) {
    Set s = order[i];
    if (s == SET_RECONV) {
      print_reconvergence(f, r, full);
      continue;
    }
    print_table(f, r, s);
    if (full || i == 0) print_conclusions(f, r, s);
    if (s == SET_ARM) print_guards(f, r);
  }
  if (r->stopped[0]) fprintf(f, "\nThe run stopped early. %s\n", r->stopped);
}

int report_write(const Report *r, const char *path) {
  FILE *f = fopen(path, "w");
  if (!f) return -1;
  report_header(f, r);
  report_results(f, r, 1);
  print_details(f, r);
  fprintf(f, "\n");
  report_about(f);
  return fclose(f) == 0 ? 0 : -1;
}

void report_about(FILE *f) {
  fprintf(f,
          "%s times shader loops on this computer's GPU through Vulkan,\n"
          "as written, with SPIR-V's Unroll and DontUnroll loop controls, and\n"
          "unrolled in WGSL. It shows whether the GPU driver acts on the Unroll hint,\n"
          "and what that's worth in speed. It doesn't use the network. Its report\n"
          "holds the GPU, the driver, the Vulkan and OS versions, and the\n"
          "measurements.\n"
          "\n"
          "The kuwahara kernel is compiled from a WGSL port of Blender's anisotropic\n"
          "Kuwahara filter (compositor_kuwahara_anisotropic.glsl at commit\n"
          "34c1fdf851cf), changed in 2026 to run as a benchmark.\n"
          "  SPDX-FileCopyrightText: 2023 Blender Authors\n"
          "  SPDX-License-Identifier: GPL-2.0-or-later\n"
          "Because the program includes it, the program as a whole is licensed under\n"
          "the GNU General Public License, version 2 or (at your option) any later\n"
          "version. The license is in LICENSE-GPL-2.0-or-later.txt, and the source\n"
          "code in source.tar.gz, in the package that this program came in. The\n"
          "program comes with ABSOLUTELY NO WARRANTY.\n",
          programName);
}

/* Writes a speedup such as "1.00x", with 3 significant digits. */
static void format_speedup(double ratio, char *out, size_t size) {
  if (ratio >= 100) snprintf(out, size, "%.0fx", ratio);
  else if (ratio >= 10) snprintf(out, size, "%.1fx", ratio);
  else snprintf(out, size, "%.2fx", ratio);
}

/* Writes a variant's cell: its speedup, and = or ~ for its code. */
static void format_cell(const Report *r, const SetResult *s, Variant v, char *out, size_t size) {
  const VariantResult *vr = &s->v[v];
  if (!vr->present) {
    snprintf(out, size, "-  ");
    return;
  }
  if (r->compileOnly) {
    static const char *const words[] = {"?", "same", "differs"};  // by Code
    snprintf(out, size, "%s ", words[vr->code]);
    return;
  }
  char speedup[16];
  format_speedup(s->v[VARIANT_LOOP].time.median / vr->time.median, speedup, sizeof speedup);
  static const char *const marks[] = {" ", "=", "~"};  // by Code
  const char *mark = marks[vr->code];
  snprintf(out, size, "%s%s ", speedup, mark);
}

/* Writes milliseconds with 3 significant digits, as the test page shows
 * them. */
static void format_ms(double ms, char *out, size_t size) {
  if (ms >= 99.95) snprintf(out, size, "%.0f", ms);
  else snprintf(out, size, "%#.3g", ms);
}

/* Writes milliseconds with 4 significant digits, in at most 7 characters, for
 * the table of measurements. */
static void format_time(double ms, char *out, size_t size) {
  snprintf(out, size, ms >= 1000 ? "%.0f" : "%.4g", ms);
}

static int is_unclear(Outcome o) { return o == OUTCOME_UNCLEAR || o == OUTCOME_BAD_OUTPUT; }

/* @return whether maximal reconvergence changes the kernel's conclusion:
 * "same", "changed", or "unclear" */
static const char *reconvergence_change(const KernelResult *kr) {
  Outcome without = kr->sets[SET_TINT].outcome, with = kr->sets[SET_RECONV].outcome;
  if (is_unclear(with) || is_unclear(without)) return "unclear";
  return with == without ? "same" : "changed";
}

/* Fills `guarded` and `control` from the guarded set and its control.
 * @return 0, or -1 when either didn't run */
static int guard_sets(const KernelResult *kr, Measured guarded[VARIANT_COUNT],
                      Measured control[VARIANT_COUNT]) {
  if (!kr->sets[SET_ARM].ran || !kr->sets[SET_ARM_NOGUARD].ran) return -1;
  set_measured(&kr->sets[SET_ARM], guarded);
  set_measured(&kr->sets[SET_ARM_NOGUARD], control);
  return 0;
}

/* @return the header of the table's last column: the change that maximal
 * reconvergence makes, or that the guards make, or null for no column */
static const char *extra_header(const Report *r, Set s) {
  if (r->compileOnly) return NULL;
  if (s == SET_RECONV) return "change";
  if (s == SET_ARM) return "guards";
  return NULL;
}

static const char *extra_cell(const KernelResult *kr, Set s) {
  if (s == SET_RECONV) return reconvergence_change(kr);
  Measured guarded[VARIANT_COUNT], control[VARIANT_COUNT];
  if (guard_sets(kr, guarded, control)) return "-";
  return guard_label(guard_effect(guarded, control));
}

static void print_table(FILE *f, const Report *r, Set s) {
  const char *extra = extra_header(r, s);
  fprintf(f, "\n%s\n", setTitles[s]);
  fprintf(f, "%-9s%8s %9s %11s %9s  %-*s%s\n", "kernel", "loop ms", "Unroll ", "DontUnroll ",
          "WGSL let ", extra ? 18 : 0, r->compileOnly ? "" : "conclusion", extra ? extra : "");
  for (int k = 0; k < r->kernelCount; k++) {
    const KernelResult *kr = &r->kernels[k];
    const SetResult *sr = &kr->sets[s];
    if (kr->skipped[0]) {
      fprintf(f, "%-9sskipped: %s\n", kr->kernel->id, kr->skipped);
    } else if (!kr->done) {
      fprintf(f, "%-9snot run\n", kr->kernel->id);
    } else if (!sr->ran) {
      fprintf(f, "%-9snot run: %s\n", kr->kernel->id, sr->note);
    } else {
      char ms[16] = "-", cells[3][24];
      if (!r->compileOnly) format_ms(sr->v[VARIANT_LOOP].time.median, ms, sizeof ms);
      for (int v = VARIANT_UNROLL; v < VARIANT_COUNT; v++) {
        format_cell(r, sr, v, cells[v - 1], sizeof cells[0]);
      }
      fprintf(f, "%-9s%8s %9s %11s %9s  %-*s%s\n", kr->kernel->id, ms, cells[0], cells[1],
              cells[2], extra ? 18 : 0, r->compileOnly ? "" : outcome_label(sr->outcome),
              extra ? extra_cell(kr, s) : "");
    }
  }
}

static void print_conclusion(FILE *f, const KernelResult *kr, Set s) {
  Measured m[VARIANT_COUNT];
  set_measured(&kr->sets[s], m);
  char text[800];
  outcome_explain(kr->sets[s].outcome, m, text, sizeof text);
  print_wrapped(f, kr->kernel->id, text);
}

static void print_conclusions(FILE *f, const Report *r, Set s) {
  if (r->compileOnly) return;
  int any = 0;
  for (int k = 0; k < r->kernelCount; k++) {
    const KernelResult *kr = &r->kernels[k];
    if (!kr->done || !kr->sets[s].ran) continue;
    if (!any++) fprintf(f, "\n");
    print_conclusion(f, kr, s);
  }
}

/* Prints, for each kernel, what the guards do. */
static void print_guards(FILE *f, const Report *r) {
  if (r->compileOnly) return;
  int any = 0;
  for (int k = 0; k < r->kernelCount; k++) {
    const KernelResult *kr = &r->kernels[k];
    Measured guarded[VARIANT_COUNT], control[VARIANT_COUNT];
    if (!kr->done || guard_sets(kr, guarded, control)) continue;
    char text[600];
    guard_explain(guard_effect(guarded, control), guarded, control, text, sizeof text);
    if (!any++) fprintf(f, "\n");
    print_wrapped(f, kr->kernel->id, text);
  }
}

/* Joins `count` items as "a", "a and b", or "a, b, and c". */
static void join(char items[][80], int count, char *out, size_t size) {
  out[0] = 0;
  for (int i = 0; i < count; i++) {
    const char *before = ", ";
    if (i == 0) before = "";
    else if (count == 2) before = " and ";
    else if (i == count - 1) before = ", and ";
    size_t n = strlen(out);
    snprintf(out + n, size - n, "%s%s", before, items[i]);
  }
}

static void print_reconvergence(FILE *f, const Report *r, int full) {
  if (!r->gpu->hasReconvergence) {
    fprintf(f,
            "\n%s\nThe device doesn't support VK_KHR_shader_maximal_reconvergence, so this\n"
            "set didn't run.\n",
            setTitles[SET_RECONV]);
    return;
  }
  print_table(f, r, SET_RECONV);
  if (r->compileOnly) return;
  // A change to or from "unclear" isn't a change in what the driver does.
  char changes[16][80], unclear[16][80];
  int changeCount = 0, unclearCount = 0, compared = 0;
  for (int k = 0; k < r->kernelCount && k < 16; k++) {
    const KernelResult *kr = &r->kernels[k];
    if (!kr->done || !kr->sets[SET_RECONV].ran) continue;
    compared++;
    Outcome without = kr->sets[SET_TINT].outcome, with = kr->sets[SET_RECONV].outcome;
    if (is_unclear(with) || is_unclear(without)) {
      snprintf(unclear[unclearCount++], 80, "%s", kr->kernel->id);
    } else if (with != without) {
      snprintf(changes[changeCount++], 80, "%s (%s -> %s)", kr->kernel->id,
               outcome_label(without), outcome_label(with));
    }
  }
  if (!compared) return;
  char text[1400], list[1200];
  join(changes, changeCount, list, sizeof list);
  if (changeCount) snprintf(text, sizeof text, "The mode changes the conclusion for %s.", list);
  else if (unclearCount < compared) snprintf(text, sizeof text, "The mode changes no conclusion.");
  else text[0] = 0;
  if (unclearCount) {
    join(unclear, unclearCount, list, sizeof list);
    size_t n = strlen(text);
    snprintf(text + n, sizeof text - n,
             "%sFor %s, the conclusion with or without the mode is unclear, so the two "
             "can't be compared.",
             n ? " " : "", list);
  }
  fprintf(f, "\n");
  print_wrapped(f, "", text);
  for (int k = 0; k < r->kernelCount; k++) {
    const KernelResult *kr = &r->kernels[k];
    if (!kr->done || !kr->sets[SET_RECONV].ran) continue;
    if (full || kr->sets[SET_RECONV].outcome != kr->sets[SET_TINT].outcome) {
      print_conclusion(f, kr, SET_RECONV);
    }
  }
}

/* @return the loop controls of a module, such as "2 Unroll, 1 None" */
static void format_controls(LoopControls c, char *out, size_t size) {
  const int counts[] = {c.unroll, c.dontUnroll, c.none, c.other};
  const char *names[] = {"Unroll", "DontUnroll", "None", "other"};
  out[0] = 0;
  for (int i = 0; i < 4; i++) {
    if (!counts[i]) continue;
    size_t n = strlen(out);
    snprintf(out + n, size - n, "%s%d %s", n ? ", " : "", counts[i], names[i]);
  }
}

/* Prints the loop's statistics, and then each variant's that differ. */
static void print_statistics(FILE *f, const SetResult *sr) {
  const Statistics *loop = &sr->v[VARIANT_LOOP].compiled.stats;
  if (!loop->count) return;
  fprintf(f, "    Driver statistics:\n");
  char text[4096] = "";
  for (int i = 0; i < loop->count; i++) {
    const Statistic *s = &loop->items[i];
    size_t n = strlen(text);
    snprintf(text + n, sizeof text - n, "%s%s %s%s", i ? ", " : "", s->name, s->value,
             s->ignored ? " (ignored)" : "");
  }
  print_wrapped(f, "    loop", text);
  for (int v = VARIANT_UNROLL; v < VARIANT_COUNT; v++) {
    const VariantResult *vr = &sr->v[v];
    if (!vr->present) continue;
    text[0] = 0;
    for (int i = 0; i < vr->compiled.stats.count; i++) {
      const Statistic *s = &vr->compiled.stats.items[i];
      const Statistic *same = NULL;
      for (int j = 0; j < loop->count && !same; j++) {
        if (!strcmp(loop->items[j].name, s->name)) same = &loop->items[j];
      }
      if (same && (same->ignored || !strcmp(same->value, s->value))) continue;
      size_t n = strlen(text);
      snprintf(text + n, sizeof text - n, "%s%s %s", n ? ", " : "", s->name, s->value);
    }
    char label[24];
    snprintf(label, sizeof label, "    %s", variantNames[v]);
    print_wrapped(f, label, text[0] ? text : "the same as the loop's");
  }
}

static void print_set_details(FILE *f, const Report *r, const SetResult *sr, Set s) {
  fprintf(f, "  %s\n", setNames[s]);
  if (r->compileOnly) {
    fprintf(f, "    %-11s%8s  %s\n", "variant", "compile", "loop controls");
  } else {
    fprintf(f, "    %-11s%8s%8s%8s %10s %8s %8s %-8s %s\n", "variant", "median", "p10", "p90",
            "workgroups", "repeats", "compile", "output", "loop controls");
  }
  for (int v = 0; v < VARIANT_COUNT; v++) {
    const VariantResult *vr = &sr->v[v];
    if (!vr->present) continue;
    char controls[80], output[24];
    format_controls(vr->controls, controls, sizeof controls);
    if (r->compileOnly) {
      fprintf(f, "    %-11s%6.0fms  %s\n", variantNames[v], vr->compiled.ms, controls);
      continue;
    }
    snprintf(output, sizeof output, "%s %.2f", vr->outputOk ? "ok" : "DIFFERS", vr->worst);
    char median[16], p10[16], p90[16];
    format_time(vr->time.median, median, sizeof median);
    format_time(vr->time.p10, p10, sizeof p10);
    format_time(vr->time.p90, p90, sizeof p90);
    fprintf(f, "    %-11s%8s%8s%8s %10u %8u %6.0fms %-8s %s\n", variantNames[v], median, p10,
            p90, vr->run.workgroups, vr->run.repeats, vr->compiled.ms, output, controls);
  }
  char cache[400] = "";
  for (int v = 0; v < VARIANT_COUNT; v++) {
    const VariantResult *vr = &sr->v[v];
    if (!vr->present) continue;
    size_t n = strlen(cache);
    snprintf(cache + n, sizeof cache - n, "%s%s %zu bytes (%016llx)", n ? ", " : "",
             variantNames[v], vr->cacheSize, (unsigned long long)vr->cacheHash);
  }
  fprintf(f, "    Pipeline cache data:\n");
  print_wrapped(f, "    ", cache);
  print_statistics(f, sr);
}

static void print_details(FILE *f, const Report *r) {
  fprintf(f,
          "\nMeasurements\n\n"
          "Times are in ms per million threads: the median, p10, and p90 of %d\n"
          "rounds. A pass is `repeats` dispatches of `workgroups` workgroups of %d\n"
          "threads. The output column gives the largest difference from Tint's loop\n"
          "as a fraction of the tolerance, 1%% + 0.0001. Statistics marked (ignored)\n"
          "are hashes or differ between two compiles of the loop, so they can't show\n"
          "a difference in code. A variant's statistics list only those that differ\n"
          "from the loop's. The pipeline cache data's size and hash are recorded, but\n"
          "decide nothing, because they can change with the SPIR-V for the same code.\n",
          r->rounds, WORKGROUP_SIZE);
  for (int k = 0; k < r->kernelCount; k++) {
    const KernelResult *kr = &r->kernels[k];
    if (!kr->done) continue;
    fprintf(f, "\n%s, %s. ", kr->kernel->id, kr->kernel->label);
    if (r->compileOnly) fprintf(f, "Compiled only, %.0f s.\n", kr->seconds);
    else fprintf(f, "Outputs checked over %u threads, %.0f s.\n", kr->checkedThreads, kr->seconds);
    for (int s = 0; s < SET_COUNT; s++) {
      if (kr->sets[s].ran) print_set_details(f, r, &kr->sets[s], s);
      else fprintf(f, "  %s, not run: %s\n", setNames[s], kr->sets[s].note);
    }
    if (kr->sets[SET_RECONV].ran) {
      const char *code[] = {"unknown", "the same", "different"};
      fprintf(f, "  The loop's code with maximal reconvergence is %s.\n",
              code[kr->reconvergenceLoopCode]);
    }
  }
}

/* Prints `label` padded to the indent, and then `text`, wrapped at `width`
 * columns with each line after the first indented. */
static void print_wrapped(FILE *f, const char *label, const char *text) {
  int pad = label[0] ? indent : 0;
  int column = fprintf(f, "%-*s", pad, label);
  if (pad && (int)strlen(label) >= pad) {
    fprintf(f, "\n%*s", pad, "");
    column = pad;
  }
  const char *p = text;
  int first = 1;
  while (*p) {
    while (*p == ' ') p++;
    size_t word = strcspn(p, " ");
    if (!word) break;
    if (!first && column + 1 + (int)word > width) {
      fprintf(f, "\n%*s", pad, "");
      column = pad;
    } else if (!first) {
      fputc(' ', f);
      column++;
    }
    fprintf(f, "%.*s", (int)word, p);
    column += (int)word;
    p += word;
    first = 0;
  }
  fputc('\n', f);
}
