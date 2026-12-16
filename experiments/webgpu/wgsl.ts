#!/usr/bin/env node
// Writes the probe kernel (probe/GuardSweep.swift) in WGSL to wgsl/, rolled
// and with all three array loops manually unrolled, for each N.
// Usage: node wgsl.ts
import { mkdirSync, writeFileSync } from "node:fs";

export const sizes = [8, 16, 24, 32];

const accumulate =
  "let q = v.x * f32(i) + v.y; w[i] += q * q; c[i] += v * q; " +
  "c[(i + N / 2) % N] += v.yxwz * w[i];";

if (import.meta.main) {
  mkdirSync("wgsl", { recursive: true });
  for (const n of sizes) {
    for (const style of ["rolled", "manual"]) {
      writeFileSync(`wgsl/n${n}-${style}.wgsl`, kernel(n, style === "manual"));
    }
  }
}

/** @return the probe kernel. variants.ts finds the array loops in generated
 *  MSL by their index `i`, and the steps loop by its read of `steps`. */
function kernel(n: number, manual: boolean): string {
  const loop = (body: string) => arrayLoop(n, manual, body);
  return `const N = ${n};

@group(0) @binding(0) var<storage, read> src: array<vec4f>;
@group(0) @binding(1) var<storage, read_write> dst: array<vec4f>;
@group(0) @binding(2) var<uniform> steps: u32;

@compute @workgroup_size(64)
fn k(@builtin(global_invocation_id) gid: vec3u) {
  let id = gid.x;
  var w: array<f32, N>;
  var c: array<vec4f, N>;
${loop("w[i] = 0.0; c[i] = vec4f(0.0);")}
  for (var s = 0u; s < steps; s++) {
    let v = src[(id + s) & 0xffffu];
${loop(accumulate).replace(/^/gm, "  ")}
  }
  var r = vec4f(0.0);
${loop("r += c[i] / max(w[i], 1e-5);")}
  dst[id] = r;
}
`;
}

/** A manual copy declares `i` as a const, as the probe's `const int i` does,
 *  so that generators see constant indices and need no bounds checks. */
function arrayLoop(n: number, manual: boolean, body: string): string {
  if (!manual) return `  for (var i = 0; i < N; i++) { ${body} }`;
  const copies = Array.from({ length: n }, (_, i) => `  { const i = ${i}; ${body} }`);
  return copies.join("\n");
}
