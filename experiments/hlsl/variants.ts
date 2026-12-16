/** Writes copies of a generator's HLSL with a loop attribute before each
 *  counted loop. For each `<id>-loop.hlsl` in the directory given as the first
 *  argument, it writes `<id>-unroll.hlsl` with `[unroll]`, `<id>-unroll-n.hlsl`
 *  with `[unroll(n)]` for a loop of n iterations, and `<id>-rolled.hlsl` with
 *  `[loop]`.
 *
 *  A counted loop is one that `counted()` in web/src/Loops.ts writes,
 *  `for (var i = 0; i < n; i++)`. Other loops have bounds from a uniform,
 *  which no compiler can unroll fully. Both generators write each WGSL loop as
 *  one `while(true)` in the same order, so the kth `while(true)` in the HLSL
 *  comes from the kth `for` in the WGSL.
 *
 *  Usage: node variants.ts <hlsl dir> [wgsl dir]
 */
import { readdirSync, readFileSync, writeFileSync } from "node:fs";

const [hlslDir, wgslDir = "gen/wgsl"] = process.argv.slice(2);
const attributes: Record<string, (n: number) => string> = {
  unroll: () => "[unroll]",
  "unroll-n": n => `[unroll(${n})]`,
  rolled: () => "[loop]",
};

for (const file of readdirSync(hlslDir).filter(f => f.endsWith("-loop.hlsl"))) {
  const id = file.replace(/-loop\.hlsl$/, "");
  const hlsl = readFileSync(`${hlslDir}/${file}`, "utf8");
  const counts = loopCounts(readFileSync(`${wgslDir}/${id}-loop.wgsl`, "utf8"));
  for (const [name, attribute] of Object.entries(attributes)) {
    const marked = markLoops(hlsl, counts, attribute, file);
    writeFileSync(`${hlslDir}/${id}-${name}.hlsl`, marked);
  }
}

/** @return the iteration count of each `for` loop in `wgsl`, in source
 *  order, or undefined for a loop that isn't counted */
function loopCounts(wgsl: string): (number | undefined)[] {
  const loops = [...wgsl.matchAll(/for \((.*?)\)/g)];
  return loops.map(m => {
    const count = m[1].match(/^var i = 0; i < (\d+); i\+\+$/)?.[1];
    return count ? Number(count) : undefined;
  });
}

/** @return `hlsl` with an attribute on the line before each counted loop */
function markLoops(
  hlsl: string,
  counts: (number | undefined)[],
  attribute: (n: number) => string,
  file: string,
): string {
  let k = 0;
  const lines = hlsl.split("\n").flatMap(line => {
    if (!/^\s*while\(true\) \{$/.test(line)) return [line];
    const count = counts[k++];
    if (count === undefined) return [line];
    return [line.replace(/while.*/, attribute(count)), line];
  });
  if (k !== counts.length) {
    throw new Error(`${file}: ${k} loops in HLSL, ${counts.length} in WGSL`);
  }
  return lines.join("\n");
}
