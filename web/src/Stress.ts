import {
  type Clock,
  type ClockName,
  calibrate,
  createGpu,
  createRun,
  type Gpu,
  isClose,
  output,
  pickClock,
  type Run,
  stats,
  type Timing,
} from "./Bench.ts";
import { entry, header, type Kernel, noiseFunctions, threadPeriod, workgroupSize } from "./Kernels.ts";
import { counted, type Style } from "./Loops.ts";

/** A loop body to unroll at several iteration counts. */
export interface Body {
  id: string;
  label: string;
  /** WGSL functions that the body calls */
  functions?: string;
  /** the arrays that the body indexes, if it has any */
  declare?: (count: number) => string;
  /** the body, which reads `v` and may add to `sum` */
  step: (count: number) => string;
  /** the body of a second loop, which adds the arrays to `sum` */
  finish?: string;
}

/** The stress test compares only these, to have half as much to compile. */
export const stressStyles = ["loop", "let"] as const satisfies Style[];
export type StressStyle = (typeof stressStyles)[number];

export interface StyleResult {
  /** ms to create the pipeline */
  compile: number;
  /** ms for one small dispatch right after that. Some drivers finish
   *  compiling here. */
  firstRun: number;
  timing?: Timing;
}

export interface CaseResult {
  body: string;
  count: number;
  /** what timed it. A skipped case has none. */
  clock?: ClockName;
  styles: Partial<Record<StressStyle, StyleResult>>;
  /** true if the unrolled version's output differs from the loop's */
  mismatch?: boolean;
  /** what went wrong, which ends the tests of this body */
  problem?: string;
  /** true if a shorter loop with this body had a problem */
  skipped?: boolean;
}

export interface StressOptions {
  bodies?: Body[];
  counts?: number[];
  rounds?: number;
  /** ms to wait for one step, such as a compile */
  timeout?: number;
  /** results of an earlier run to continue from */
  done?: CaseResult[];
  /** called before each step, with the case so far and what comes next, so
   *  that the caller can save them in case the step crashes the browser */
  onStep?: (current: CaseResult, step: string) => void;
  onResult?: (results: CaseResult[]) => void;
}

interface Session {
  gpu: Gpu;
  clock: Clock;
  /** rejects when the device is lost */
  lost: Promise<never>;
}

type Attempt = <T>(step: string, work: () => Promise<T>) => Promise<T>;

export const stressCounts = [8, 16, 32, 64, 128, 256];

const warmupRounds = 2;
/** The steps of the outer loop. It's lower than in the kernels of the main
 *  test, because these inner loops are up to 8 times as long. */
const outerSteps = 8;

const arrays = (n: number) => `var w: array<f32, ${n}>; var c: array<vec4f, ${n}>;`;
const finishArrays = "sum += c[i] / max(w[i], 1e-5);";
const fourNoises = `
    let p = v.xy * (1.0 + f32(i) * 0.1) + f32(i) * 0.37;
    let q = vec4f(noise(p), noise(p + 5.2), noise(p * 1.7), noise(p.yx + 9.1));`;

export const stressBodies: Body[] = [
  {
    id: "small-arrays",
    label: "Small body with arrays",
    declare: arrays,
    step: n => `
    let q = v.x * f32(i) + v.y;
    w[i] += q * q;
    c[i] += v * q;
    c[(i + ${n / 2}) % ${n}] += v.yxwz * w[i];`,
    finish: finishArrays,
  },
  {
    id: "large",
    label: "Large body, no arrays",
    functions: noiseFunctions,
    step: () => `${fourNoises}
    sum += q;`,
  },
  {
    id: "large-arrays",
    label: "Large body with arrays",
    functions: noiseFunctions,
    declare: arrays,
    step: n => `${fourNoises}
    w[i] += dot(q, q);
    c[i] += v * q;
    c[(i + ${n / 2}) % ${n}] += q.yxwz * w[i];`,
    finish: finishArrays,
  },
];

/** Compiles and times each body as a loop and unrolled, at growing iteration
 *  counts, until one fails.
 *  @param openDevice returns a new device. The test asks for another after a
 *    problem, because the device may be lost or still busy. */
export async function runStress(
  openDevice: () => Promise<GPUDevice>,
  options: StressOptions = {},
): Promise<CaseResult[]> {
  const { bodies = stressBodies, counts = stressCounts, done = [], onResult } = options;
  const results = [...done];
  let session: Session | undefined;
  for (const body of bodies) {
    for (const count of counts) {
      if (results.some(r => r.body === body.id && r.count === count)) continue;
      if (results.some(r => r.body === body.id && r.problem)) {
        results.push({ body: body.id, count, styles: {}, skipped: true });
        continue;
      }
      session ??= await openSession(await openDevice(), options);
      const result = await runCase(session, body, count, options);
      results.push(result);
      if (result.problem) {
        session.gpu.device.destroy();
        session = undefined;
      }
      onResult?.(results);
    }
  }
  session?.gpu.device.destroy();
  return results;
}

async function openSession(device: GPUDevice, { rounds = 6 }: StressOptions): Promise<Session> {
  const lost = device.lost.then((info): never => {
    throw new Error(`the GPU device was lost. ${info.message}`.trim());
  });
  lost.catch(() => {}); // handled where a step waits on it
  const gpu = createGpu(device);
  const probe = await createRun(gpu, stressKernel(stressBodies[0], 8), "loop");
  const maxRuns = (rounds + warmupRounds) * stressStyles.length;
  return { gpu, clock: await pickClock(gpu, probe, maxRuns, true), lost };
}

/** Runs one case. A failure in any step becomes the result's `problem`. */
async function runCase(
  session: Session,
  body: Body,
  count: number,
  { rounds = 6, timeout = 60_000, onStep }: StressOptions,
): Promise<CaseResult> {
  const result: CaseResult = { body: body.id, count, clock: session.clock.name, styles: {} };
  const attempt: Attempt = async (step, work) => {
    onStep?.(result, step);
    try {
      return await Promise.race([work(), session.lost, expire(timeout)]);
    } catch (e) {
      throw new Error(`${step}: ${e instanceof Error ? e.message : String(e)}`);
    }
  };
  try {
    await measureCase(session, stressKernel(body, count), result, rounds, attempt);
  } catch (e) {
    result.problem = (e as Error).message.replace(/\s+/g, " ").slice(0, 300);
  }
  return result;
}

/** Fills in `result` step by step, so that it keeps what it has if a later
 *  step fails. */
async function measureCase(
  { gpu, clock }: Session,
  kernel: Kernel,
  result: CaseResult,
  rounds: number,
  attempt: Attempt,
): Promise<void> {
  const names = { loop: "the loop", let: "the unrolled version" };
  const runs: Run[] = [];
  for (const style of stressStyles) {
    const start = performance.now();
    const run = await attempt(`compiling ${names[style]}`, () => createRun(gpu, kernel, style));
    const compiled = performance.now();
    await attempt(`first run of ${names[style]}`, () => output(gpu, run, 1));
    const firstRun = performance.now() - compiled;
    result.styles[style] = { compile: compiled - start, firstRun };
    runs.push(run);
  }
  for (const [i, run] of runs.entries()) {
    await attempt(`timing ${names[stressStyles[i]]}`, () => calibrate(clock, run));
  }
  // No more threads than a calibrated pass has, so that a slow GPU's pass
  // stays short.
  const workgroups = Math.min(threadPeriod / workgroupSize, ...runs.map(r => r.workgroups));
  const check = async () => [
    await output(gpu, runs[0], workgroups), // in turn, because they share a buffer
    await output(gpu, runs[1], workgroups),
  ];
  const [loop, unrolled] = await attempt("comparing the outputs", check);
  result.mismatch = !isClose(loop, unrolled);

  const turns = Array.from({ length: rounds + warmupRounds }, () => runs).flat();
  const times = await attempt("timing both versions", () => clock.time(turns));
  for (const [i, style] of stressStyles.entries()) {
    const millions = (runs[i].workgroups * workgroupSize * runs[i].repeats) / 1e6;
    const own = times.filter((_, t) => t % runs.length === i).slice(warmupRounds);
    result.styles[style]!.timing = stats(own.map(ms => ms / millions));
  }
}

function stressKernel(body: Body, count: number): Kernel {
  // A new constant in each shader keeps browsers and drivers from reusing
  // compiled code that they cached in an earlier run.
  const unique = (Math.random() * 1e-5).toExponential(8);
  const wgsl = (style: Style) => `${header}${body.functions ?? ""}${entry}
  ${body.declare?.(count) ?? ""}
  var sum = vec4f(${unique});
  for (var s = 0u; s < size; s++) {
    let v = src[(id + s) & ${threadPeriod - 1}u];
    ${counted(style, count, body.step(count))}
  }
  ${body.finish ? counted(style, count, body.finish) : ""}
  dst[id] = sum;
}`;
  return { id: `${body.id}-${count}`, label: body.label, params: new Uint32Array([outerSteps]), wgsl };
}

function expire(ms: number): Promise<never> {
  return new Promise((_, reject) => {
    setTimeout(() => reject(new Error(`no answer after ${ms / 1000} s`)), ms);
  });
}
