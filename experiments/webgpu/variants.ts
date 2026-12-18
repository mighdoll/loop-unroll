#!/usr/bin/env node
// Writes the MSL variants and harness manifests, after wgsl.ts, tint.ts,
// naga.sh, and webkit-msl have written gen/tint, gen/naga, gen/naga-nobound,
// gen/naga-fix, and gen/webkit.
//  - gen/hand: the probe's hand-written kernel (probe/GuardSweep.swift)
//  - gen/<dir>/n<N>-hinted.metal: the rolled MSL with the unroll hint before
//    each of the three array loops
//  - gen/naga-folded, gen/naga-nobound-folded: naga's MSL with each array
//    loop's exit test written as `if (i < N)`, without naga's temporary
//  - gen/naga-u32, gen/naga-u64: gen/naga-folded with a scalar loop counter
//    in place of naga's uint2 counter
//  - gen/n<N>.json: a manifest comparing them all
//  - gen/n<N>-u32.json: the u32 counter with and without the hint. The hinted
//    one crashes Metal's compiler service, so it can't join the main manifest.
//  - gen/n<N>-renamed.json: Tint's MSL with and without Dawn's symbol renaming
//  - gen/webkit-nocounter: WebKit's MSL without the counter on its array loops
//  - gen/webkit-older: WebKit's MSL with the counter that it writes for Apple
//    GPU families below 9
//  - gen/n<N>-webkit.json: WebKit's MSL and its rewrites, with Tint's for
//    comparison
//  - gen/e2e-n<N>.json: the MSL that Dawn, wgpu, and WebKit compile for the
//    rolled and manual WGSL, to compare with dawn-time.ts, wgpu-time, and
//    webkit-time
// Usage: node variants.ts
import { mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { sizes } from "./wgsl.ts";

const pragma = "#pragma clang loop unroll(full)";

/** The start of an array loop in WebKit's MSL for Apple GPU family 9 and
 *  later: the counter, the `for` with its constant bound, and the counter's
 *  check. The steps loop doesn't match, because its bound isn't a constant. */
const webkitArrayLoop =
  /volatile uint32_t __wgslEnsureForwardProgress = 0; if \(!__wgslEnsureForwardProgress\) (for \(int local\d+ = 0; \(local\d+ < \d+\); local\d+ \+= 1u\) \{) if \(\+\+__wgslEnsureForwardProgress == 4294967295u\) break; /g;

/** How a manifest variant binds and compiles a generator's MSL. */
interface Target {
  entry: string;
  /** buffer sizes in bytes, and the slot of the buffer that holds them */
  sizes: { values: number[]; binding: number };
  languageVersion?: string;
}

// Dawn sets no language version, so Metal's default applies (4.1 on macOS
// 27.2). On macOS 15 and later it sets no math mode either, and starts its MSL
// with `#pragma METAL fp math_mode(relaxed)` instead (ShaderModuleMTL.mm).
const dawn: Target = {
  entry: "dawn_entry_point",
  sizes: { values: [1048576, 4194304, 0, 0], binding: 30 },
};
// wgpu sets MSL 4.0 on macOS 26 and later, and no math mode, so Metal's
// default, fast, applies (wgpu-hal/src/metal/adapter.rs and device.rs).
const wgpu: Target = {
  entry: "k",
  sizes: { values: [1048576, 4194304], binding: 3 },
  languageVersion: "4.0",
};

// WebKit sets relaxed math and no language version (`compileOptions` in
// Source/WebGPU/WebGPU/ShaderModule.mm). It passes a bind group as an argument
// buffer. For this kernel the buffer has a member per binding, and then the
// byte lengths of the two storage buffers (`Device::createBindGroup` in
// BindGroup.mm).
const webkit = {
  mathMode: "relaxed",
  argumentBuffer: { binding: 0, resources: { in: 0, out: 1, steps: 2 }, lengths: { in: 3, out: 4 } },
};

/** Rewrites of naga's MSL that separate the causes: dir, source dir, rewrite */
const rewrites: [string, string, (msl: string) => string][] = [
  ["naga-folded", "naga", foldExitTests],
  ["naga-nobound-folded", "naga-nobound", foldExitTests],
  ["naga-u32", "naga", msl => scalarCounter(foldExitTests(msl), 32)],
  ["naga-u64", "naga", msl => scalarCounter(foldExitTests(msl), 64)],
  ["webkit-nocounter", "webkit", dropArrayCounters],
  ["webkit-older", "webkit", olderCounters],
];

mkdirSync("gen/hand", { recursive: true });
for (const n of sizes) {
  for (const style of ["for", "hint", "manual"]) {
    writeFileSync(`gen/hand/n${n}-${style}.metal`, handKernel(n, style));
  }
  for (const [dir, from, rewrite] of rewrites) {
    mkdirSync(`gen/${dir}`, { recursive: true });
    const rolled = readFileSync(`gen/${from}/n${n}-rolled.metal`, "utf8");
    writeFileSync(`gen/${dir}/n${n}-rolled.metal`, rewrite(rolled));
  }
  const dirs = ["tint", "naga", "naga-nobound", "naga-fix", "webkit", ...rewrites.map(r => r[0])];
  dirs.forEach(dir => writeHinted(dir, n));
  writeFileSync(`gen/n${n}.json`, manifest(n));
  writeFileSync(`gen/n${n}-webkit.json`, webkitManifest(n));
  writeFileSync(`gen/n${n}-u32.json`, u32Manifest(n));
  writeFileSync(`gen/n${n}-renamed.json`, renamedManifest(n));
  writeFileSync(`gen/e2e-n${n}.json`, e2eManifest(n));
}

/** @return naga's MSL with each `int _eN = i; if (_eN < K) {` exit test
 *  written as `if (i < K) {`. Checks that it rewrites the 3 array loops. */
function foldExitTests(msl: string): string {
  const re = /int (_e\d+) = (i\w*);\n\s*if \(\1 < (\d+)\) \{/g;
  const count = msl.match(re)?.length ?? 0;
  if (count !== 3) throw new Error(`${count} exit tests to fold, expected 3`);
  return msl.replace(re, "if ($2 < $3) {");
}

/** @return naga's MSL with each uint2 loop counter replaced by a 32 or 64
 *  bit scalar that counts down from its maximum. Either still bounds every
 *  loop, to 2^32 or 2^64 iterations. */
function scalarCounter(msl: string, bits: number): string {
  const [type, suffix] = bits === 32 ? ["uint", "u"] : ["ulong", "ul"];
  const max = bits === 32 ? "4294967295" : "18446744073709551615";
  const rules: [RegExp, string][] = [
    [/uint2 (loop_bound\w*) = uint2\(4294967295u\);/g, `${type} $1 = ${max}${suffix};`],
    [/if \(metal::all\((loop_bound\w*) == uint2\(0u\)\)\)/g, `if ($1 == 0${suffix})`],
    [/(loop_bound\w*) -= uint2\(loop_bound\w*\.y == 0u, 1u\);/g, `$1 -= 1${suffix};`],
  ];
  const counts = rules.map(([re]) => msl.match(re)?.length ?? 0);
  if (new Set(counts).size !== 1) throw new Error(`uneven counter rewrites: ${counts}`);
  return rules.reduce((s, [re, to]) => s.replace(re, to), msl);
}

/** @return WebKit's MSL with no counter on the 3 array loops. The steps loop
 *  keeps its counter. */
function dropArrayCounters(msl: string): string {
  expectCount(msl, webkitArrayLoop, 3, "array loops");
  return msl.replace(webkitArrayLoop, "$1 ");
}

/** @return WebKit's MSL with every loop's counter written as WebKit writes it
 *  for Apple GPU families below 9 (`declareForwardProgress` and
 *  `checkForwardProgress` in Source/WebGPU/WGSL/Metal/MetalFunctionWriter.cpp).
 *  That counter isn't volatile, and nothing increments it. */
function olderCounters(msl: string): string {
  const declare = /volatile uint32_t __wgslEnsureForwardProgress = 0; if \(!__wgslEnsureForwardProgress\) /g;
  const check = /if \(\+\+__wgslEnsureForwardProgress == 4294967295u\) break;/g;
  expectCount(msl, declare, 4, "counters");
  expectCount(msl, check, 4, "counter checks");
  return msl
    .replace(declare, "uint32_t __wgslEnsureForwardProgress = 0; ")
    .replace(check, "if (__wgslEnsureForwardProgress == 4294967295u) break;");
}

function expectCount(text: string, re: RegExp, count: number, what: string): void {
  const found = text.match(re)?.length ?? 0;
  if (found !== count) throw new Error(`${found} ${what}, expected ${count}`);
}

/** @return the probe's kernel for one N. The text matches the probe's
 *  byte for byte, so that native code hashes can be compared with its
 *  results. `style` is for (rolled), hint (all three loops hinted), or
 *  manual. */
function handKernel(n: number, style: string): string {
  const body =
    "{ float q = v.x * float(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N/2) % N] += v.yxwz * w[i]; }";
  const loop = (b: string) => handLoop(n, style, b);
  return `#include <metal_stdlib>
using namespace metal;
constant int N = ${n};
kernel void k(device const float4* in [[buffer(0)]], device float4* out [[buffer(1)]], constant uint& steps [[buffer(2)]], uint id [[thread_position_in_grid]]) {
  float w[N]; float4 c[N];
  ${loop("{ w[i] = 0; c[i] = float4(0); }")}
  for (uint s = 0; s < steps; s++) {
    float4 v = in[(id + s) & 0xffff];
    ${loop(body)}
  }
  float4 r = float4(0);
  ${loop("{ r += c[i] / max(w[i], 1e-5f); }")}
  out[id] = r;
}`;
}

function handLoop(n: number, style: string, body: string): string {
  if (style === "manual") {
    return Array.from({ length: n }, (_, i) => `{ const int i = ${i}; ${body} }`).join("\n");
  }
  const hint = style === "hint" ? pragma + "\n" : "";
  return `${hint}for (int i = 0; i < N; i++) ${body}`;
}

/** Writes gen/<dir>/n<N>-hinted.metal, and checks that it hints 3 loops. */
function writeHinted(dir: string, n: number): void {
  const rolled = readFileSync(`gen/${dir}/n${n}-rolled.metal`, "utf8");
  const { msl, count } = insertHints(rolled);
  if (count !== 3) throw new Error(`gen/${dir}/n${n}: ${count} hints, expected 3`);
  writeFileSync(`gen/${dir}/n${n}-hinted.metal`, msl);
}

/** @return `msl` with the unroll pragma before each loop that doesn't
 *  mention `steps`. Those are the three array loops, since the steps loop
 *  contains the accumulate loop. */
function insertHints(msl: string): { msl: string; count: number } {
  if (msl.includes("__wgslEnsureForwardProgress")) return insertWebKitHints(msl);
  const lines = msl.split("\n");
  const loopStarts = lines.flatMap((l, i) => (/^\s*(while\s*\(true\)|for\s*\()/.test(l) ? [i] : []));
  const arrayLoops = loopStarts.filter(i => !/\bsteps\b/.test(loopText(lines, i)));
  for (const i of arrayLoops.reverse()) {
    lines.splice(i, 0, lines[i].match(/^\s*/)![0] + pragma);
  }
  return { msl: lines.join("\n"), count: arrayLoops.length };
}

/** @return WebKit's MSL with the unroll pragma before the `for` of each array
 *  loop. WebKit writes a loop's counter and its `for` on one line, and the
 *  pragma needs a line of its own, so this breaks the line before the `for`. */
function insertWebKitHints(msl: string): { msl: string; count: number } {
  const arrayFor = / ?(for \(int local\d+ = 0; \(local\d+ < \d+\);)/g;
  const count = msl.match(arrayFor)?.length ?? 0;
  return { msl: msl.replace(arrayFor, `\n${pragma}\n$1`), count };
}

/** @return the loop starting at line `start`, through its closing brace */
function loopText(lines: string[], start: number): string {
  let depth = 0;
  for (let i = start; i < lines.length; i++) {
    for (const ch of lines[i]) {
      if (ch === "{") depth++;
      else if (ch === "}" && --depth === 0) return lines.slice(start, i + 1).join("\n");
    }
  }
  throw new Error(`unclosed loop at line ${start + 1}`);
}

function manifest(n: number): string {
  const tint = (name: string, file: string) => variant(name, `tint/n${n}-${file}`, dawn);
  const naga = (name: string, dir: string, file: string) =>
    variant(name, `${dir}/n${n}-${file}`, wgpu);
  const nagaPair = (name: string, dir: string) => [
    naga(name, dir, "rolled"),
    naga(`${name}+hint`, dir, "hinted"),
  ];
  const variants = [
    { name: "hand for", source: `hand/n${n}-for.metal` },
    { name: "hand for+hint", source: `hand/n${n}-hint.metal` },
    { name: "hand manual", source: `hand/n${n}-manual.metal` },
    tint("tint", "rolled"),
    tint("tint+hint", "hinted"),
    tint("tint manual", "manual"),
    ...nagaPair("naga", "naga"),
    naga("naga manual", "naga", "manual"),
    ...nagaPair("naga folded", "naga-folded"),
    naga("u32 folded", "naga-u32", "rolled"),
    ...nagaPair("u64 folded", "naga-u64"),
    ...nagaPair("nobound", "naga-nobound"),
    naga("nobound manual", "naga-nobound", "manual"),
    ...nagaPair("nobound folded", "naga-nobound-folded"),
    ...nagaPair("fix", "naga-fix"),
  ];
  return manifestJson(variants);
}

/** Tint's variants come first, so that Tint's loop is the reference for the
 *  outputs, and its times come from the same run. */
function webkitManifest(n: number): string {
  const tint = (name: string, file: string) => variant(name, `tint/n${n}-${file}`, dawn);
  const wk = (name: string, dir: string, file: string) => ({
    name,
    source: `${dir}/n${n}-${file}.metal`,
    ...webkit,
  });
  const wkPair = (name: string, dir: string) => [
    wk(name, dir, "rolled"),
    wk(`${name}+hint`, dir, "hinted"),
  ];
  const variants = [
    tint("tint", "rolled"),
    tint("tint+hint", "hinted"),
    tint("tint manual", "manual"),
    ...wkPair("webkit", "webkit"),
    wk("webkit manual", "webkit", "manual"),
    ...wkPair("webkit no counter", "webkit-nocounter"),
    ...wkPair("webkit older", "webkit-older"),
  ];
  return manifestJson(variants);
}

function u32Manifest(n: number): string {
  const variants = ["rolled", "hinted"].map(file =>
    variant(`u32 folded ${file}`, `naga-u32/n${n}-${file}`, wgpu),
  );
  return manifestJson(variants);
}

function renamedManifest(n: number): string {
  const variants = ["rolled", "manual"].flatMap(style => [
    variant(`tint ${style}`, `tint/n${n}-${style}`, dawn),
    variant(`tint ${style} renamed`, `tint-renamed/n${n}-${style}`, dawn),
  ]);
  return manifestJson(variants);
}

/** Variant names start with n<N>, so that output files from every N can
 *  share one directory. */
function e2eManifest(n: number): string {
  const variants = [
    { name: `n${n} hand for`, source: `hand/n${n}-for.metal` },
    ...["rolled", "manual"].flatMap(style => [
      variant(`n${n} tint ${style}`, `tint-renamed/n${n}-${style}`, dawn),
      variant(`n${n} naga ${style}`, `naga/n${n}-${style}`, wgpu),
      { name: `n${n} webkit ${style}`, source: `webkit/n${n}-${style}.metal`, ...webkit },
    ]),
  ];
  return manifestJson(variants);
}

function variant(name: string, path: string, target: Target): object {
  const { entry, sizes, languageVersion } = target;
  const constants = [{ buffer: "u32", ...sizes }];
  return { name, source: `${path}.metal`, entry, constants, languageVersion };
}

/** The probe's resources and dispatch: 2^16 random float4 inputs from
 *  srand48(1), 2^18 float4 outputs, steps = 256, and 64 thread threadgroups.
 *  Variants differ in the last bits of the output (fast and relaxed math),
 *  hence the tolerance. */
function manifestJson(variants: object[]): string {
  const manifest = {
    threads: [262144],
    threadgroup: [64],
    tolerance: { rel: 1e-4 },
    resources: [
      { name: "in", buffer: "f32", count: 262144, binding: 0, random: { seed: 1 } },
      { name: "out", buffer: "f32", count: 1048576, binding: 1, output: true },
      { name: "steps", buffer: "u32", values: [256], binding: 2 },
    ],
    variants,
  };
  return JSON.stringify(manifest, null, 2) + "\n";
}
