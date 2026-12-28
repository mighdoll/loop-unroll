import { type Kernel, threadPeriod, workgroupSize } from "./Kernels.ts";
import { type Style, styles } from "./Loops.ts";
import { imageSize, type Pixels } from "./TestImage.ts";

export interface Timing {
  /** milliseconds per million threads */
  median: number;
  p10: number;
  p90: number;
}

export interface KernelResult {
  kernel: Kernel;
  timings: Record<Style, Timing>;
  /** styles whose output differs from the loop's */
  mismatches: Style[];
}

export interface BenchResult {
  clock: ClockName;
  results: KernelResult[];
}

/** Where times come from: GPU timestamps, or the wall clock around a submit. */
export type ClockName = "GPU timestamps" | "wall clock";

export interface BenchOptions {
  onProgress?: (done: number, total: number, label: string) => void;
  rounds?: number;
  /** false uses the wall clock even if the device has GPU timestamps */
  useTimestamps?: boolean;
}

export interface Run {
  pipeline: GPUComputePipeline;
  bindGroup: GPUBindGroup;
  workgroups: number;
  /** dispatches per pass */
  repeats: number;
}

export interface Gpu {
  device: GPUDevice;
  src: GPUBuffer;
  dst: GPUBuffer;
  readback: GPUBuffer;
}

export interface Clock {
  name: ClockName;
  /** pass length to aim for, in ms */
  target: number;
  /** Runs one pass per entry. @return the passes' durations in ms */
  time: (runs: Run[]) => Promise<number[]>;
}

const maxWorkgroups = 32768;
const maxRepeats = 4096;
const warmupRounds = 2;

/** Times each kernel in each style on `device`. */
export async function runBench(
  device: GPUDevice,
  kernels: Kernel[],
  { onProgress, rounds = 12, useTimestamps = true }: BenchOptions = {},
): Promise<BenchResult> {
  const gpu = createGpu(device);
  const probe = await createRun(gpu, kernels[0], "loop");
  const maxRuns = (rounds + warmupRounds) * styles.length;
  const clock = await pickClock(gpu, probe, maxRuns, useTimestamps);
  const results: KernelResult[] = [];
  for (const [i, kernel] of kernels.entries()) {
    onProgress?.(i, kernels.length, kernel.label);
    results.push(await benchKernel(gpu, clock, kernel, rounds));
  }
  onProgress?.(kernels.length, kernels.length, "done");
  return { clock: clock.name, results };
}

/** @return the optional features that the benchmark uses, if available */
export function benchFeatures(adapter: GPUAdapter): GPUFeatureName[] {
  return adapter.features.has("timestamp-query") ? ["timestamp-query"] : [];
}

export function createGpu(device: GPUDevice): Gpu {
  const size = threadPeriod * 16;
  const { STORAGE, COPY_DST, COPY_SRC, MAP_READ } = GPUBufferUsage;
  const src = device.createBuffer({ size, usage: STORAGE | COPY_DST });
  device.queue.writeBuffer(src, 0, inputData());
  const dst = device.createBuffer({ size, usage: STORAGE | COPY_SRC | COPY_DST });
  const readback = device.createBuffer({ size, usage: MAP_READ | COPY_DST });
  return { device, src, dst, readback };
}

/** @return repeatable random values in [0, 1) */
function inputData(): Float32Array<ArrayBuffer> {
  let x = 1;
  return Float32Array.from({ length: threadPeriod * 4 }, () => {
    x = (Math.imul(x, 1664525) + 1013904223) >>> 0;
    return x / 2 ** 32;
  });
}

export async function createRun(gpu: Gpu, kernel: Kernel, style: Style): Promise<Run> {
  const { device, src, dst } = gpu;
  const module = device.createShaderModule({ code: kernel.wgsl(style) });
  const descriptor = { layout: "auto", compute: { module } } as const;
  const pipeline = await device.createComputePipelineAsync(descriptor);
  const usage = GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST;
  const params = device.createBuffer({ size: kernel.params.byteLength, usage });
  device.queue.writeBuffer(params, 0, kernel.params);
  const [image, secondImage] = kernel.images?.().map(p => textureView(device, p)) ?? [];
  const resources = [image ?? { buffer: src }, { buffer: dst }, { buffer: params }];
  if (secondImage) resources.push(secondImage);
  const entries = resources.map((resource, binding) => ({ binding, resource }));
  const bindGroup = device.createBindGroup({ layout: pipeline.getBindGroupLayout(0), entries });
  return { pipeline, bindGroup, workgroups: 64, repeats: 1 };
}

function textureView(device: GPUDevice, pixels: Pixels): GPUTextureView {
  const size = [imageSize, imageSize];
  const usage = GPUTextureUsage.TEXTURE_BINDING | GPUTextureUsage.COPY_DST;
  const texture = device.createTexture({ size, format: "rgba32float", usage });
  device.queue.writeTexture({ texture }, pixels, { bytesPerRow: imageSize * 16 }, size);
  return texture.createView();
}

/** @return a clock based on GPU timestamps, or on the wall clock if the device
 *  has no timestamps or they don't work */
export async function pickClock(gpu: Gpu, probe: Run, maxRuns: number, useTimestamps: boolean) {
  if (useTimestamps && gpu.device.features.has("timestamp-query")) {
    const clock = timestampClock(gpu, maxRuns);
    const run = { ...probe };
    try {
      await calibrate(clock, run);
      await clock.time([run, run, run]);
      return clock;
    } catch (e) {
      console.warn("falling back to the wall clock:", e);
    }
  }
  return wallClock(gpu);
}

/** @return a clock that gives each pass its own pair of GPU timestamps. It
 *  queues all the passes before waiting, so that the GPU stays busy. An idle
 *  GPU lowers its clock speed, and some browsers take 100 ms to report that a
 *  pass is done. It throws if the timestamps are out of order. */
function timestampClock(gpu: Gpu, maxRuns: number): Clock {
  const { device } = gpu;
  const querySet = device.createQuerySet({ type: "timestamp", count: maxRuns * 2 });
  const usage = GPUBufferUsage.QUERY_RESOLVE | GPUBufferUsage.COPY_SRC;
  const resolve = device.createBuffer({ size: maxRuns * 16, usage });

  async function time(runs: Run[]): Promise<number[]> {
    for (const [i, run] of runs.entries()) {
      const [beginningOfPassWriteIndex, endOfPassWriteIndex] = [i * 2, i * 2 + 1];
      submitPass(gpu, run, { querySet, beginningOfPassWriteIndex, endOfPassWriteIndex });
    }
    // Resolve after the passes finish, because some implementations can
    // otherwise resolve before the last timestamp is written.
    await device.queue.onSubmittedWorkDone();
    const encoder = device.createCommandEncoder();
    encoder.resolveQuerySet(querySet, 0, runs.length * 2, resolve, 0);
    device.queue.submit([encoder.finish()]);
    const times = [...new BigInt64Array(await read(gpu, resolve, runs.length * 16))];
    if (times[0] === 0n || times.some((t, i) => i > 0 && t < times[i - 1])) {
      throw new Error("GPU timestamps are out of order");
    }
    return runs.map((_, i) => Number(times[i * 2 + 1] - times[i * 2]) / 1e6);
  }
  // Browsers round timestamps to about 0.1 ms.
  return { name: "GPU timestamps", target: 10, time };
}

/** @return a clock that waits for each pass in turn. Its passes are long
 *  compared with the browser's delay in reporting that work is done. */
async function wallClock(gpu: Gpu): Promise<Clock> {
  const { queue } = gpu.device;

  async function waitFor(submit: () => void): Promise<number> {
    const start = performance.now();
    submit();
    await queue.onSubmittedWorkDone();
    return performance.now() - start;
  }

  async function time(runs: Run[]): Promise<number[]> {
    const times: number[] = [];
    for (const run of runs) times.push(await waitFor(() => submitPass(gpu, run)));
    return times;
  }
  await waitFor(() => queue.submit([]));
  const delay = await waitFor(() => queue.submit([]));
  return { name: "wall clock", target: Math.max(40, delay * 8), time };
}

async function benchKernel(
  gpu: Gpu,
  clock: Clock,
  kernel: Kernel,
  rounds: number,
): Promise<KernelResult> {
  const runs: Run[] = [];
  for (const style of styles) runs.push(await createRun(gpu, kernel, style));

  const outputs: Float32Array[] = [];
  for (const run of runs) outputs.push(await output(gpu, run));
  const mismatches = styles.filter((_, i) => !isClose(outputs[0], outputs[i]));

  for (const run of runs) await calibrate(clock, run);
  // Styles take turns, so that a change in clock speed affects them alike.
  const totalRounds = rounds + warmupRounds;
  const times = await clock.time(Array.from({ length: totalRounds }, () => runs).flat());
  const entries = styles.map((style, i) => {
    const { workgroups, repeats } = runs[i];
    const millions = (workgroups * workgroupSize * repeats) / 1e6;
    const own = times.filter((_, t) => t % styles.length === i).slice(warmupRounds);
    return [style, stats(own.map(ms => ms / millions))];
  });
  return { kernel, mismatches, timings: Object.fromEntries(entries) };
}

/** @return the output of the first `workgroups` workgroups, by default of every
 *  distinct thread */
export async function output(
  gpu: Gpu,
  run: Run,
  workgroups: number = threadPeriod / workgroupSize,
): Promise<Float32Array> {
  // Cleared, so that a shader that writes nothing doesn't pass for the last one.
  const encoder = gpu.device.createCommandEncoder();
  encoder.clearBuffer(gpu.dst);
  gpu.device.queue.submit([encoder.finish()]);
  submitPass(gpu, { ...run, workgroups, repeats: 1 });
  return new Float32Array(await read(gpu, gpu.dst, workgroups * workgroupSize * 16));
}

/** @return true if every value is within 1% of the reference. Unrolling can
 *  change the order of float operations, and so the rounding. */
export function isClose(reference: Float32Array, values: Float32Array): boolean {
  return values.every((v, i) => Math.abs(v - reference[i]) <= 0.01 * Math.abs(reference[i]) + 1e-4);
}

/** Raises the run's dispatch size, and then its dispatch count, until a pass
 *  takes about the target time. It grows in small steps, because a pass that
 *  takes seconds can reset the GPU. */
export async function calibrate(clock: Clock, run: Run): Promise<void> {
  while (run.repeats < maxRepeats) {
    const ms = Math.min(...(await clock.time([run, run, run])));
    if (ms >= clock.target * 0.7) return;
    const growth = Math.min(4, Math.max(1.5, clock.target / Math.max(ms, 0.01)));
    if (run.workgroups < maxWorkgroups) {
      run.workgroups = Math.min(maxWorkgroups, Math.ceil(run.workgroups * growth));
    } else {
      run.repeats = Math.ceil(run.repeats * growth);
    }
  }
  throw new Error("couldn't find a dispatch size that takes a measurable time");
}

function submitPass(
  { device }: Gpu,
  run: Run,
  timestampWrites?: GPUComputePassTimestampWrites,
): void {
  const encoder = device.createCommandEncoder();
  const pass = encoder.beginComputePass({ timestampWrites });
  pass.setPipeline(run.pipeline);
  pass.setBindGroup(0, run.bindGroup);
  for (let i = 0; i < run.repeats; i++) pass.dispatchWorkgroups(run.workgroups);
  pass.end();
  device.queue.submit([encoder.finish()]);
}

async function read(gpu: Gpu, from: GPUBuffer, size: number): Promise<ArrayBuffer> {
  const { device, readback } = gpu;
  const encoder = device.createCommandEncoder();
  encoder.copyBufferToBuffer(from, 0, readback, 0, size);
  device.queue.submit([encoder.finish()]);
  await readback.mapAsync(GPUMapMode.READ, 0, size);
  const data = readback.getMappedRange(0, size).slice(0);
  readback.unmap();
  return data;
}

export function stats(samples: number[]): Timing {
  const sorted = samples.toSorted((a, b) => a - b);
  const at = (p: number) => sorted[Math.round(p * (sorted.length - 1))];
  return { median: at(0.5), p10: at(0.1), p90: at(0.9) };
}
