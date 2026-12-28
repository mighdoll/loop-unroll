import { expect, test } from "vitest";
import { create, globals } from "webgpu";
import { benchFeatures } from "../Bench.ts";
import { type Body, runStress, stressBodies, stressCounts } from "../Stress.ts";

Object.assign(globalThis, globals);
// Held for the whole run, because Dawn crashes if this is garbage collected.
const gpu = create([]);

const broken: Body = {
  id: "broken",
  label: "Fails to compile from 16 iterations on",
  step: n => (n < 16 ? "sum += v * f32(i);" : "sum += missing;"),
};
const simple: Body = { id: "simple", label: "Simple", step: () => "sum += v * f32(i);" };

test("every stress body unrolls to the same output", async () => {
  const results = await runStress(openDevice, { counts: [8, 32], rounds: 2 });
  expect(results).toHaveLength(stressBodies.length * 2);
  expect(results.filter(r => r.problem || r.mismatch)).toEqual([]);
  for (const { styles } of results) {
    expect(styles.loop?.timing?.median).toBeGreaterThan(0);
    expect(styles.let?.timing?.median).toBeGreaterThan(0);
  }
}, 60_000);

test("a failure skips longer loops with that body, and the test goes on", async () => {
  const results = await runStress(openDevice, { bodies: [broken, simple], counts: [8, 16, 32], rounds: 2 });
  const outcomes = results.map(r => [r.body, r.count, !!r.problem, !!r.skipped]);
  expect(outcomes).toEqual([
    ["broken", 8, false, false],
    ["broken", 16, true, false],
    ["broken", 32, false, true],
    ["simple", 8, false, false],
    ["simple", 16, false, false],
    ["simple", 32, false, false],
  ]);
  expect(results[1].problem).toContain("compiling the loop");
}, 60_000);

test("a lost device is a problem for one body only", async () => {
  let device: GPUDevice | undefined;
  const open = async () => (device = await openDevice());
  const onStep = ({ body }: { body: string }, step: string) => {
    if (body === "broken" && step.startsWith("timing")) device?.destroy();
  };
  const results = await runStress(open, { bodies: [broken, simple], counts: [8], rounds: 2, onStep });
  expect(results[0].problem).toContain("timing the loop");
  expect(results[1].problem).toBeUndefined();
}, 60_000);

test("a step that takes too long is a problem", async () => {
  const results = await runStress(openDevice, { bodies: [simple], counts: [8], timeout: 0 });
  expect(results[0].problem).toContain("no answer after 0 s");
});

test("a run continues from earlier results", async () => {
  const done = [{ body: "simple", count: 8, styles: {}, problem: "the page closed" }];
  const results = await runStress(openDevice, { bodies: [simple], counts: stressCounts, done });
  expect(results.map(r => r.count)).toEqual(stressCounts);
  expect(results.slice(1).every(r => r.skipped)).toBe(true);
});

async function openDevice(): Promise<GPUDevice> {
  const adapter = (await gpu.requestAdapter())!;
  return adapter.requestDevice({ requiredFeatures: benchFeatures(adapter) });
}
