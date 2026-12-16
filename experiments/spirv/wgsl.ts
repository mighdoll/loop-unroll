#!/usr/bin/env node
// Writes the test page's kernels as WGSL to gen/wgsl/<kernel>-<style>.wgsl,
// in each style: the loops as written, and unrolled with `let` or `const`.
// It also writes array-64 and array-256, as loops only, to find the
// compilers' limits for unrolling by themselves, and <kernel>-u32, the loop
// version with a `u32` counter, because Tint writes the increment of an `i32`
// counter with bitcasts.
// Usage: node wgsl.ts
import { mkdirSync, writeFileSync } from "node:fs";
import { kernels } from "../../web/src/Kernels.ts";
import { styles } from "../../web/src/Loops.ts";

const ids = ["array-4", "array-8", "array-16", "array-32", "filter-8", "kuwahara", "noise-8"];

mkdirSync("gen/wgsl", { recursive: true });
for (const id of ids) {
  const kernel = kernels.find(k => k.id === id);
  if (!kernel) throw new Error(`no kernel ${id}`);
  for (const style of styles) {
    writeFileSync(`gen/wgsl/${id}-${style}.wgsl`, kernel.wgsl(style));
  }
}
for (const n of [64, 256]) {
  writeFileSync(`gen/wgsl/array-${n}-loop.wgsl`, longerArrays(n));
}
for (const id of ids) {
  const wgsl = kernels.find(k => k.id === id)!.wgsl("loop");
  writeFileSync(`gen/wgsl/${id}-u32-loop.wgsl`, unsignedCounters(wgsl));
}

/** @return array-32's loop version with n iterations and arrays of n. The
 *  test page's generator for it isn't exported, so this edits its output. */
function longerArrays(n: number): string {
  const wgsl = kernels.find(k => k.id === "array-32")!.wgsl("loop");
  const edits: [string, string][] = [
    ["array<f32, 32>", `array<f32, ${n}>`],
    ["array<vec4f, 32>", `array<vec4f, ${n}>`],
    ["(i + 16) % 32", `(i + ${n / 2}) % ${n}`],
    ["i < 32", `i < ${n}`],
  ];
  return edits.reduce((text, [from, to]) => {
    if (!text.includes(from)) throw new Error(`array-32 has no ${from}`);
    return text.replaceAll(from, to);
  }, wgsl);
}

/** @return the WGSL with each counted loop's counter declared as `u32` */
function unsignedCounters(wgsl: string): string {
  const loop = /for \(var i = 0; i < (\d+); i\+\+\)/g;
  if (!loop.test(wgsl)) throw new Error("no counted loop");
  return wgsl.replace(loop, "for (var i = 0u; i < $1u; i++)");
}
