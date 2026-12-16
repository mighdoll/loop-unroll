#!/usr/bin/env node
// Times WGSL kernels through Dawn (the `webgpu` npm package), with the same
// inputs, dispatch, and rounds as the harness: one command buffer per
// dispatch, variants taking turns, 5 warmup and 50 timed rounds. GPU time is
// the difference of timestamps written at the start and end of the compute
// pass. Dawn quantizes timestamps to 65.536 us by default, so this turns the
// timestamp_quantization toggle off.
// Prints the timings, and writes them to <out dir>/timings.json. Writes each
// kernel's output to <out dir>/<name>.out.bin.
// Usage: lockf -k /tmp/gpu-timing.lock node dawn-time.ts <out dir> wgsl/*.wgsl
import { mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { basename } from "node:path";
import { webgpuPackage } from "./Dawn.ts";
import { inputData, stats, type Timing } from "./Timing.ts";

const { create, globals } = await import(webgpuPackage);
Object.assign(globalThis, globals);
const [outDir, ...files] = process.argv.slice(2);
const gpu = create(["disable-dawn-features=timestamp_quantization"]);
const adapter = await gpu.requestAdapter({ powerPreference: "high-performance" });
const device = await adapter.requestDevice({ requiredFeatures: ["timestamp-query"] });

const storage = GPUBufferUsage.STORAGE | GPUBufferUsage.COPY_DST | GPUBufferUsage.COPY_SRC;
const src = buffer(storage, inputData());
const dst = buffer(storage, new Float32Array(1 << 20));
const steps = buffer(GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST, new Uint32Array([256]));
const querySet = device.createQuerySet({ type: "timestamp", count: 2 });
const resolve = device.createBuffer({ size: 16, usage: GPUBufferUsage.QUERY_RESOLVE | GPUBufferUsage.COPY_SRC });
const readback = device.createBuffer({ size: dst.size, usage: GPUBufferUsage.MAP_READ | GPUBufferUsage.COPY_DST });

const kernels = files.map(f => kernel(f));
mkdirSync(outDir, { recursive: true });
for (const k of kernels) {
  await dispatch(k);
  writeFileSync(`${outDir}/${k.name}.out.bin`, new Uint8Array(await read(dst, dst.size)));
}
const samples: number[][] = kernels.map(() => []);
for (let round = 0; round < 55; round++) {
  for (const [i, k] of kernels.entries()) {
    const ms = await dispatch(k);
    if (round >= 5) samples[i].push(ms);
  }
}
const timings: Timing[] = kernels.map((k, i) => ({ name: k.name, ...stats(samples[i]) }));
writeFileSync(`${outDir}/timings.json`, JSON.stringify(timings, null, 1) + "\n");
const { vendor, architecture, description } = adapter.info;
console.log(`${vendor} ${architecture} ${description}, ${process.platform}`);
for (const t of timings) {
  const [median, p10, p90] = [t.median, t.p10, t.p90].map(ms => ms.toFixed(3).padStart(9));
  console.log(`${t.name.padEnd(12)}${median} ms  p10${p10}  p90${p90}`);
}
process.exit(0);

interface Kernel {
  name: string;
  pipeline: GPUComputePipeline;
  bindGroup: GPUBindGroup;
}

function kernel(file: string): Kernel {
  const module = device.createShaderModule({ code: readFileSync(file, "utf8") });
  const pipeline = device.createComputePipeline({ layout: "auto", compute: { module } });
  const entries = [src, dst, steps].map((b, binding) => ({ binding, resource: { buffer: b } }));
  const bindGroup = device.createBindGroup({ layout: pipeline.getBindGroupLayout(0), entries });
  return { name: basename(file, ".wgsl"), pipeline, bindGroup };
}

/** Runs `k` once in its own command buffer. @return its GPU time in ms */
async function dispatch(k: Kernel): Promise<number> {
  const encoder = device.createCommandEncoder();
  const timestampWrites = { querySet, beginningOfPassWriteIndex: 0, endOfPassWriteIndex: 1 };
  const pass = encoder.beginComputePass({ timestampWrites });
  pass.setPipeline(k.pipeline);
  pass.setBindGroup(0, k.bindGroup);
  pass.dispatchWorkgroups(262144 / 64);
  pass.end();
  encoder.resolveQuerySet(querySet, 0, 2, resolve, 0);
  device.queue.submit([encoder.finish()]);
  const [start, end] = new BigUint64Array(await read(resolve, 16));
  return Number(end - start) / 1e6;
}

async function read(from: GPUBuffer, size: number): Promise<ArrayBuffer> {
  const encoder = device.createCommandEncoder();
  encoder.copyBufferToBuffer(from, 0, readback, 0, size);
  device.queue.submit([encoder.finish()]);
  await readback.mapAsync(GPUMapMode.READ, 0, size);
  const data = readback.getMappedRange(0, size).slice(0);
  readback.unmap();
  return data;
}

function buffer(usage: number, data: ArrayBufferView): GPUBuffer {
  const b = device.createBuffer({ size: data.byteLength, usage });
  device.queue.writeBuffer(b, 0, data);
  return b;
}
