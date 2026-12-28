/* Times the test page's kernels through Vulkan with their loops as written,
 * with SPIR-V's Unroll and DontUnroll loop controls, and unrolled in WGSL,
 * and concludes for each kernel whether the driver acted on the hint.
 * README.md describes the method and the conclusions. */
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bench.h"
#include "compile.h"
#include "gpu.h"
#include "kernels.h"
#include "platform.h"
#include "report.h"
#include "spirv.h"
#include "util.h"
#include "verdict.h"

typedef struct {
  int list;
  int device;
  int rounds;
  int timestamps;
  int skipNaga;
  int compileOnly;
  const char *kernels;
  const char *out;
} Options;

static Report *activeReport;
static char reportPath[1024];

static Options parse_options(int argc, char **argv);
static _Noreturn void finish(int status);
static void list_devices(const Gpu *g);
static int choose_report_path(const Options *o, const Device *d);
static void save_report(const Report *r);
static int kernel_selected(const Options *o, const Kernel *k);
static void run_kernel(Gpu *g, Report *r, KernelResult *kr, const Options *o);
static void run_deferred(Gpu *g, Report *r, KernelResult *kr, const Options *o);

int main(int argc, char **argv) {
  Options o = parse_options(argc, argv);
  static Gpu gpu;
  char error[512];
  if (vk_load(error, sizeof error) || gpu_init(&gpu, error, sizeof error)) {
    fprintf(stderr, "%s\n", error);
    finish(1);
  }
  if (o.list) {
    list_devices(&gpu);
    finish(0);
  }
  int index = o.device >= 0 ? o.device : gpu_default_device(&gpu);
  if (index >= gpu.deviceCount) {
    fprintf(stderr, "There's no device %d. --list shows the devices.\n", index);
    finish(1);
  }
  if (!gpu_device_usable(&gpu.devices[index])) {
    fprintf(stderr, "%s supports only Vulkan 1.0, and this program needs Vulkan 1.1.\n",
            gpu.devices[index].props.deviceName);
    finish(1);
  }
  gpu_open(&gpu, index);

  static Report report;
  report.gpu = &gpu;
  report.rounds = o.rounds;
  report.compileOnly = o.compileOnly;
  report.kernels = xcalloc(kernelCount, sizeof *report.kernels);
  os_describe(report.os, sizeof report.os);
  for (int k = 0; k < kernelCount; k++) {
    if (kernel_selected(&o, &kernels[k])) report.kernels[report.kernelCount++].kernel = &kernels[k];
  }
  if (choose_report_path(&o, gpu.device)) {
    fprintf(stderr, "Can't write the report file %s.\n", reportPath);
    finish(1);
  }
  activeReport = &report;
  report_header(stdout, &report);
  if (gpu.deviceCount > 1) {
    printf("\nThere are %d devices. --list shows them, and --device picks one.\n",
           gpu.deviceCount);
  }
  printf("\n");
  for (int k = 0; k < report.kernelCount; k++) {
    run_kernel(&gpu, &report, &report.kernels[k], &o);
    save_report(&report);
  }
  for (int k = 0; k < report.kernelCount; k++) {
    KernelResult *kr = &report.kernels[k];
    if (!kr->done || !kr->sets[SET_NAGA].deferred) continue;
    run_deferred(&gpu, &report, kr, &o);
    save_report(&report);
  }
  if (report.clock.name) {
    printf("\n%-23s%s, passes of about %.0f ms\n", "Clock", report.clock.name,
           report.clock.target);
  }
  report_results(stdout, &report, 0);
  printf("\nThe report is in %s. Please send that file back.\n", reportPath);
  finish(0);
}

_Noreturn void fatal(const char *format, ...) {
  char message[600];
  va_list args;
  va_start(args, format);
  vsnprintf(message, sizeof message, format, args);
  va_end(args);
  fprintf(stderr, "\n%s\n", message);
  Report *r = activeReport;
  activeReport = NULL;  // in case saving the report fails too
  if (r) {
    snprintf(r->stopped, sizeof r->stopped, "%s", message);
    save_report(r);
    fprintf(stderr, "The results so far are in %s.\n", reportPath);
  }
  finish(1);
}

/* Exits, after a keypress when the program has a window of its own, so that
 * a person who started it from Windows Explorer can read the results. */
static _Noreturn void finish(int status) {
  fflush(stdout);
  if (console_is_own()) {
    printf("\nPress Enter to close this window.\n");
    (void)getchar();
  }
  exit(status);
}

static void usage(FILE *f) {
  fprintf(f,
          "Usage: loop-unroll-vulkan [options]\n"
          "  --list           list the GPUs\n"
          "  --device N       use GPU N from --list, rather than the discrete GPU\n"
          "  --kernels A,B    run only these kernels\n"
          "  --no-naga        skip naga's SPIR-V, to save time on a slow device\n"
          "  --rounds N       timed rounds per variant (12)\n"
          "  --wall-clock     time with the wall clock, not GPU timestamps\n"
          "  --out FILE       write the report to FILE\n"
          "  --compile-only   compare the driver's code without timing, as on a\n"
          "                   driver that compiles but doesn't run, such as drm-shim\n"
          "  --about          what the program does, and its license\n");
}

static Options parse_options(int argc, char **argv) {
  Options o = {.device = -1, .rounds = 12, .timestamps = 1};
  for (int i = 1; i < argc; i++) {
    const char *arg = argv[i];
    const char *value = i + 1 < argc ? argv[i + 1] : NULL;
    int takesValue = 1;
    if (!strcmp(arg, "--device") && value) {
      o.device = atoi(value);
    } else if (!strcmp(arg, "--kernels") && value) {
      o.kernels = value;
    } else if (!strcmp(arg, "--rounds") && value && atoi(value) > 0) {
      o.rounds = atoi(value);
    } else if (!strcmp(arg, "--out") && value) {
      o.out = value;
    } else {
      takesValue = 0;
    }
    if (takesValue) {
      i++;
    } else if (!strcmp(arg, "--list")) {
      o.list = 1;
    } else if (!strcmp(arg, "--no-naga")) {
      o.skipNaga = 1;
    } else if (!strcmp(arg, "--wall-clock")) {
      o.timestamps = 0;
    } else if (!strcmp(arg, "--compile-only")) {
      o.compileOnly = 1;
    } else if (!strcmp(arg, "--about")) {
      report_about(stdout);
      finish(0);
    } else if (!strcmp(arg, "--help") || !strcmp(arg, "-h")) {
      usage(stdout);
      finish(0);
    } else {
      fprintf(stderr, "Unknown option %s\n", arg);
      usage(stderr);
      finish(2);
    }
  }
  if (o.kernels) {
    for (int k = 0; k < kernelCount; k++) {
      if (kernel_selected(&o, &kernels[k])) return o;
    }
    fprintf(stderr, "--kernels names no kernel. The kernels are");
    for (int k = 0; k < kernelCount; k++) fprintf(stderr, "%s %s", k ? "," : "", kernels[k].id);
    fprintf(stderr, ".\n");
    finish(2);
  }
  return o;
}

static int kernel_selected(const Options *o, const Kernel *k) {
  if (!o->kernels) return 1;
  size_t length = strlen(k->id);
  for (const char *p = o->kernels; *p;) {
    size_t n = strcspn(p, ",");
    if (n == length && !strncmp(p, k->id, n)) return 1;
    p += n + (p[n] == ',');
  }
  return 0;
}

static void list_devices(const Gpu *g) {
  for (int i = 0; i < g->deviceCount; i++) {
    const Device *d = &g->devices[i];
    char api[24];
    gpu_version(d->props.apiVersion, api, sizeof api);
    printf("%d  %s, Vulkan %s%s\n", i, d->props.deviceName, api,
           i == gpu_default_device(g) ? ", the default" : "");
  }
}

/* Picks the report's path, beside the program when the working directory
 * can't be written, as with `adb shell` on Android, whose directory is /.
 * @return 0, or -1 if neither can be written */
static int choose_report_path(const Options *o, const Device *d) {
  char file[64] = "";
  if (o->out) {
    snprintf(reportPath, sizeof reportPath, "%s", o->out);
  } else {
    char name[44] = "", *end = name;
    for (const char *p = d->props.deviceName; *p && end < name + 40; p++) {
      int keep = (*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9');
      if (keep) *end++ = *p;
      else if (end > name && end[-1] != '-') *end++ = '-';
    }
    while (end > name && end[-1] == '-') end--;
    *end = 0;
    snprintf(file, sizeof file, "loop-unroll-%s.txt", name);
    snprintf(reportPath, sizeof reportPath, "%s", file);
  }
  FILE *f = fopen(reportPath, "w");
  char dir[900];
  if (!f && file[0] && executable_dir(dir, sizeof dir) == 0) {
    snprintf(reportPath, sizeof reportPath, "%s/%s", dir, file);
    f = fopen(reportPath, "w");
  }
  if (!f) return -1;
  fclose(f);
  return 0;
}

static void save_report(const Report *r) {
  if (report_write(r, reportPath)) fprintf(stderr, "Couldn't write %s.\n", reportPath);
}

/* Fails unless the module's loop controls match its variant, which shows
 * that the hints are in the SPIR-V that goes to the driver. */
static void check_hints(const Kernel *k, Variant v, LoopControls c, const char *name) {
  int ok = c.other == 0;
  if (v == VARIANT_UNROLL) ok &= c.unroll == k->countedLoops && c.dontUnroll == 0;
  else if (v == VARIANT_DONT_UNROLL) ok &= c.dontUnroll == k->countedLoops && c.unroll == 0;
  else ok &= c.unroll == 0 && c.dontUnroll == 0;
  if (v == VARIANT_LOOP) ok &= c.none >= k->countedLoops;
  if (!ok) fatal("The embedded module %s doesn't have the expected loop controls.", name);
}

static void free_set(Gpu *g, SetResult *sr) {
  for (int v = 0; v < VARIANT_COUNT; v++) compiled_free(g, &sr->v[v].compiled);
}

/* Compiles a set's variants. With driver statistics, it compiles the loop a
 * second time to find the statistics that vary between compiles. */
static void compile_set(Gpu *g, const Bindings *b, const Kernel *k, Set s, SetResult *sr) {
  for (int v = 0; v < VARIANT_COUNT; v++) {
    VariantResult *vr = &sr->v[v];
    vr->module = spirv_module(setDirs[s], k->id, variantFiles[v]);
    if (!vr->module) continue;  // array-64 has no `let` variant
    vr->present = 1;
    vr->controls = spirv_loop_controls(vr->module->words, vr->module->count);
    check_hints(k, v, vr->controls, vr->module->name);
    // Dawn's control-flow guards read a zero from the push constants.
    int pushZero = spirv_has_push_constants(vr->module->words, vr->module->count);
    VkPipelineLayout layout = pushZero ? b->pushLayout : b->layout;
    vr->compiled = compile(g, layout, vr->module);
    if (vr->compiled.result != VK_SUCCESS) {
      snprintf(sr->note, sizeof sr->note, "the driver couldn't compile the %s variant (%s)",
               variantFiles[v], vk_result_name(vr->compiled.result));
      free_set(g, sr);
      return;
    }
    vr->run = (Run){vr->compiled.pipeline, layout, b->set, pushZero, 64, 1};
  }
  VariantResult *loop = &sr->v[VARIANT_LOOP];
  if (g->hasStatistics) {
    Compiled again = compile(g, loop->run.layout, loop->module);
    compile_mark_unstable(&loop->compiled.stats, &again.stats);
    compiled_free(g, &again);
  }
  sr->ran = 1;
}

/* Compiles a set's variants, unless the set can't or shouldn't run now. */
static void prepare_set(Gpu *g, const Bindings *b, const Kernel *k, Set s, SetResult *sr,
                        const Options *o) {
  if (s == SET_RECONV && !g->hasReconvergence) {
    snprintf(sr->note, sizeof sr->note, "the device doesn't support maximal reconvergence");
    return;
  }
  if (s == SET_NAGA && o->skipNaga) {
    snprintf(sr->note, sizeof sr->note, "skipped with --no-naga");
    return;
  }
  // Arm's compiler crashes on a texture passed as a function parameter (seen
  // with driver r54p3), which would end the run. The Arm sets have none,
  // because Dawn works around it there. naga passes a pointer to the texture,
  // which may crash too, so run_deferred() tries it once the rest is saved.
  int isArmSet = s == SET_ARM || s == SET_ARM_NOGUARD;
  if (k->usesImages && !isArmSet && g->device->props.vendorID == armVendor) {
    sr->deferred = s == SET_NAGA;
    snprintf(sr->note, sizeof sr->note, "%s",
             sr->deferred ? "the run ended before the program tried it"
                          : "its texture parameter can crash Arm's compiler");
    return;
  }
  compile_set(g, b, k, s, sr);
}

/* Calibrates and times the variants of `count` sets, which take turns. If
 * the GPU timestamps fail, it switches to the wall clock for the rest of the
 * run. */
static void time_sets(Gpu *g, Report *r, SetResult **sets, int count) {
  Run *runs[2 * VARIANT_COUNT];
  VariantResult *owners[2 * VARIANT_COUNT];
  int n = 0;
  for (int s = 0; s < count; s++) {
    for (int v = 0; v < VARIANT_COUNT; v++) {
      if (!sets[s]->ran || !sets[s]->v[v].present) continue;
      owners[n] = &sets[s]->v[v];
      runs[n++] = &sets[s]->v[v].run;
    }
  }
  if (!n) return;
  Timing timings[2 * VARIANT_COUNT];
  for (;;) {
    int failed = 0;
    for (int i = 0; i < n && !failed; i++) failed = bench_calibrate(g, &r->clock, runs[i]);
    if (!failed && bench_rounds(g, &r->clock, runs, n, r->rounds, timings) == 0) break;
    if (!r->clock.timestamps) fatal("No dispatch size takes a measurable time.");
    printf("\nThe GPU timestamps stopped working, so the wall clock times the rest.\n");
    r->clock = bench_clock(g, *runs[0], 0);
    for (int i = 0; i < n; i++) {
      runs[i]->workgroups = 64;
      runs[i]->repeats = 1;
    }
  }
  for (int i = 0; i < n; i++) owners[i]->time = timings[i];
}

/* @return the set whose loop is the reference for outputs and the clock:
 * Tint's, or the Arm set without guards where Tint's didn't run */
static SetResult *reference_set(KernelResult *kr) {
  SetResult *tint = &kr->sets[SET_TINT];
  return tint->ran ? tint : &kr->sets[SET_ARM_NOGUARD];
}

/* Compares every variant's output with the reference set's loop, over as many
 * threads as the smallest calibrated pass, so that a slow GPU's check stays
 * short. */
static void check_outputs(Gpu *g, KernelResult *kr) {
  uint32_t workgroups = THREAD_PERIOD / WORKGROUP_SIZE;
  for (int s = 0; s < SET_COUNT; s++) {
    for (int v = 0; v < VARIANT_COUNT; v++) {
      const VariantResult *vr = &kr->sets[s].v[v];
      if (kr->sets[s].ran && vr->present && vr->run.workgroups < workgroups) {
        workgroups = vr->run.workgroups;
      }
    }
  }
  kr->checkedThreads = workgroups * WORKGROUP_SIZE;
  size_t count = (size_t)kr->checkedThreads * 4;
  float *reference = xcalloc(THREAD_PERIOD * 4, sizeof(float));
  float *out = xcalloc(THREAD_PERIOD * 4, sizeof(float));
  bench_output(g, &reference_set(kr)->v[VARIANT_LOOP].run, workgroups, reference);
  for (int s = 0; s < SET_COUNT; s++) {
    for (int v = 0; v < VARIANT_COUNT; v++) {
      VariantResult *vr = &kr->sets[s].v[v];
      if (!kr->sets[s].ran || !vr->present) continue;
      bench_output(g, &vr->run, workgroups, out);
      // The test page's tolerance: unrolling can change the order of float
      // operations, and so the rounding.
      double worst = 0;
      int ok = 1;
      for (size_t i = 0; i < count; i++) {
        double tolerance = 0.01 * fabs(reference[i]) + 1e-4;
        double difference = fabs((double)out[i] - reference[i]);
        if (!(difference <= tolerance)) ok = 0;
        if (difference / tolerance > worst) worst = difference / tolerance;
      }
      vr->outputOk = ok;
      vr->worst = ok ? worst : fmax(worst, 1);
    }
  }
  free(reference);
  free(out);
}

/* Compares each variant's code with the loop's, and concludes unless
 * `compileOnly`. */
static void judge(Gpu *g, SetResult *sr, int compileOnly) {
  const Statistics *loop = &sr->v[VARIANT_LOOP].compiled.stats;
  sr->byStatistics = g->hasStatistics && loop->count;
  for (int v = 0; v < VARIANT_COUNT; v++) {
    VariantResult *vr = &sr->v[v];
    if (!vr->present) continue;
    vr->cacheSize = vr->compiled.cache.size;
    vr->cacheHash = blob_hash(&vr->compiled.cache);
    if (v != VARIANT_LOOP && sr->byStatistics) {
      vr->code = compare_statistics(loop, &vr->compiled.stats);
    }
  }
  if (compileOnly) return;
  Measured m[VARIANT_COUNT];
  set_measured(sr, m);
  sr->outcome = conclude(m);
}

/* Destroys the pipelines and the cache data, and keeps the statistics for
 * the report. */
static void release(Gpu *g, KernelResult *kr) {
  for (int s = 0; s < SET_COUNT; s++) {
    for (int v = 0; v < VARIANT_COUNT; v++) {
      Compiled *c = &kr->sets[s].v[v].compiled;
      if (c->pipeline) vkDestroyPipeline(g->dev, c->pipeline, NULL);
      c->pipeline = VK_NULL_HANDLE;
      free(c->cache.data);
      c->cache = (Blob){0};
    }
  }
}

/* Times the compiled sets, checks their outputs, and draws the conclusions. */
static void measure(Gpu *g, Report *r, KernelResult *kr, const Options *o) {
  if (!o->compileOnly) {
    Run loop = reference_set(kr)->v[VARIANT_LOOP].run;
    if (!r->clock.name) r->clock = bench_clock(g, loop, o->timestamps);
    // The guarded set and its control take turns, so that their loops'
    // times compare.
    Set order[SET_COUNT];
    report_order(g, order);
    for (int i = 0; i < SET_COUNT; i++) {
      Set s = order[i];
      int paired = s == SET_ARM;
      if (s == SET_ARM_NOGUARD) continue;
      if (!kr->sets[s].ran && !(paired && kr->sets[SET_ARM_NOGUARD].ran)) continue;
      SetResult *sets[] = {&kr->sets[s], &kr->sets[SET_ARM_NOGUARD]};
      time_sets(g, r, sets, paired ? 2 : 1);
      printf(", timed %s", setDirs[s]);
      fflush(stdout);
    }
    check_outputs(g, kr);
  }
  for (int s = 0; s < SET_COUNT; s++) {
    if (kr->sets[s].ran) judge(g, &kr->sets[s], o->compileOnly);
  }
  if (kr->sets[SET_TINT].ran && kr->sets[SET_RECONV].ran) {
    kr->reconvergenceLoopCode =
        compare_statistics(&kr->sets[SET_TINT].v[VARIANT_LOOP].compiled.stats,
                           &kr->sets[SET_RECONV].v[VARIANT_LOOP].compiled.stats);
  }
}

static void run_kernel(Gpu *g, Report *r, KernelResult *kr, const Options *o) {
  const Kernel *k = kr->kernel;
  double start = clock_ms();
  printf("%-10s", k->id);
  fflush(stdout);
  if (gpu_supports(g, k, kr->skipped, sizeof kr->skipped)) {
    printf("skipped: %s\n", kr->skipped);
    return;
  }
  Bindings b = gpu_bind(g, k);
  for (int s = 0; s < SET_COUNT; s++) prepare_set(g, &b, k, s, &kr->sets[s], o);
  SetResult *reference = reference_set(kr);
  if (!reference->ran) {
    snprintf(kr->skipped, sizeof kr->skipped, "%s", reference->note);
    printf("skipped: %s\n", kr->skipped);
    for (int s = 0; s < SET_COUNT; s++) free_set(g, &kr->sets[s]);
    gpu_unbind(g, &b);
    return;
  }
  printf("compiled");
  fflush(stdout);
  measure(g, r, kr, o);
  release(g, kr);
  gpu_unbind(g, &b);
  kr->done = 1;
  kr->seconds = (clock_ms() - start) / 1000;
  printf(", %.0f s\n", kr->seconds);
}

/* Runs a kernel's naga set, which might crash the driver. The report on disk
 * says so beforehand, because a crash ends the program. */
static void run_deferred(Gpu *g, Report *r, KernelResult *kr, const Options *o) {
  const Kernel *k = kr->kernel;
  SetResult *naga = &kr->sets[SET_NAGA];
  double start = clock_ms();
  snprintf(naga->note, sizeof naga->note,
           "the program tried it last and didn't finish, probably because the driver crashed");
  save_report(r);
  printf("%-10snaga's version, which might crash the driver. The other results are saved.\n%-10s",
         k->id, "");
  fflush(stdout);
  Bindings b = gpu_bind(g, k);
  // The Arm set without guards is the reference for naga's outputs.
  KernelResult attempt = {.kernel = k};
  compile_set(g, &b, k, SET_ARM_NOGUARD, &attempt.sets[SET_ARM_NOGUARD]);
  compile_set(g, &b, k, SET_NAGA, &attempt.sets[SET_NAGA]);
  if (attempt.sets[SET_ARM_NOGUARD].ran && attempt.sets[SET_NAGA].ran) {
    printf("compiled");
    fflush(stdout);
    measure(g, r, &attempt, o);
    if (attempt.checkedThreads < kr->checkedThreads) kr->checkedThreads = attempt.checkedThreads;
  }
  release(g, &attempt);
  gpu_unbind(g, &b);
  *naga = attempt.sets[SET_NAGA];
  double seconds = (clock_ms() - start) / 1000;
  kr->seconds += seconds;
  printf("%s, %.0f s\n", naga->note, seconds);
}
