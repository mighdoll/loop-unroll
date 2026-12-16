import { expect, test } from "vitest";
import { create, globals } from "webgpu";
import { benchFeatures, type BenchOptions, type BenchResult, runBench } from "../Bench.ts";
import { type Kernel, kernels } from "../Kernels.ts";
import { speedup } from "../Report.ts";

Object.assign(globalThis, globals);
// Held for the whole run, because Dawn crashes if this is garbage collected.
const gpu = create([]);

test("every style of every kernel gives the same output", async () => {
  const { results, clock } = await bench(kernels);
  expect(clock).toBe("GPU timestamps");
  const mismatches = results.filter(r => r.mismatches.length);
  expect(mismatches.map(r => [r.kernel.id, r.mismatches])).toEqual([]);
}, 120_000);

test("the wall clock agrees with GPU timestamps", async () => {
  const some = kernels.filter(k => k.id === "kuwahara" || k.id === "array-16");
  const byTimestamp = (await bench(some)).results.map(speedup);
  const byWall = await bench(some, { useTimestamps: false });
  expect(byWall.clock).toBe("wall clock");
  for (const [i, result] of byWall.results.entries()) {
    const ratio = speedup(result) / byTimestamp[i];
    expect(ratio).toBeGreaterThan(0.6);
    expect(ratio).toBeLessThan(1.6);
  }
}, 120_000);

async function bench(some: Kernel[], options: BenchOptions = {}): Promise<BenchResult> {
  const adapter = (await gpu.requestAdapter())!;
  const device = await adapter.requestDevice({ requiredFeatures: benchFeatures(adapter) });
  const result = await runBench(device, some, { rounds: 5, ...options });
  device.destroy();
  return result;
}
