#!/usr/bin/env node
// Prints the end-to-end table, after e2e.sh has timed the WGSL kernels
// through Dawn, wgpu, and WebKit, and the same MSL in the harness. For each
// kernel and implementation it shows both timings and whether the outputs are
// identical to the harness's for the same MSL. It also shows whether the MSL
// that wgpu logged equals gen/naga's.
// Usage: node e2e-report.ts
import { existsSync, readFileSync } from "node:fs";
import type { Timing } from "./Timing.ts";
import { sizes } from "./wgsl.ts";

interface HarnessVariant {
  name: string;
  codeHash: string;
  gpuMs: { median: number };
}

const dawn = timings("gen/e2e-dawn/timings.json");
const wgpu = timings("gen/e2e-wgpu/timings.json");
const webkit = timings("gen/e2e-webkit/timings.json");
const header = [
  ...["kernel", "Dawn ms", "harness ms", "same out", "wgpu ms", "harness ms", "same out", "same MSL"],
  ...["WebKit ms", "harness ms", "same out"],
];
console.log(header.map(h => h.padStart(10)).join(" "));
for (const n of sizes) {
  const harness = harnessVariants(`gen/e2e-n${n}.results.json`);
  for (const style of ["rolled", "manual"]) {
    const kernel = `n${n}-${style}`;
    const tint = harness.get(`n${n} tint ${style}`)!;
    const naga = harness.get(`n${n} naga ${style}`)!;
    const wk = harness.get(`n${n} webkit ${style}`)!;
    const sameMsl = read(`gen/e2e-wgpu/${kernel}.metal`).equals(read(`gen/naga/${kernel}.metal`));
    const row = [
      kernel,
      ms(dawn.get(kernel)!.median),
      ms(tint.gpuMs.median),
      sameFile(`gen/e2e-dawn/${kernel}.out.bin`, `gen/e2e-harness/n${n}-tint-${style}.out.bin`),
      ms(wgpu.get(kernel)!.median),
      ms(naga.gpuMs.median),
      sameFile(`gen/e2e-wgpu/${kernel}.out.bin`, `gen/e2e-harness/n${n}-naga-${style}.out.bin`),
      sameMsl ? "yes" : "NO",
      ms(webkit.get(kernel)!.median),
      ms(wk.gpuMs.median),
      sameFile(`gen/e2e-webkit/${kernel}.out.bin`, `gen/e2e-harness/n${n}-webkit-${style}.out.bin`),
    ];
    console.log(row.map(c => c.padStart(10)).join(" "));
  }
}

function timings(path: string): Map<string, Timing> {
  const rows: Timing[] = JSON.parse(readFileSync(path, "utf8"));
  return new Map(rows.map(t => [t.name, t]));
}

function harnessVariants(path: string): Map<string, HarnessVariant> {
  const results: { variants: HarnessVariant[] } = JSON.parse(readFileSync(path, "utf8"));
  return new Map(results.variants.map(v => [v.name, v]));
}

function sameFile(a: string, b: string): string {
  if (!existsSync(a) || !existsSync(b)) return "-";
  return read(a).equals(read(b)) ? "yes" : "NO";
}

function read(path: string): Buffer {
  return readFileSync(path);
}

function ms(x: number): string {
  return x.toFixed(3);
}
