/** Writes the test page's kernels as WGSL, one file per kernel and style, to
 *  the directory given as the first argument. `<id>-loop.wgsl` has the loops
 *  as written, and `<id>-let.wgsl` and `<id>-const.wgsl` are unrolled. */
import { mkdirSync, writeFileSync } from "node:fs";
import { kernels } from "../../web/src/Kernels.ts";
import { styles } from "../../web/src/Loops.ts";

const kernelIds = ["array-4", "array-8", "array-16", "array-32", "filter-8", "kuwahara", "noise-8"];

const outDir = process.argv[2] ?? "gen/wgsl";
mkdirSync(outDir, { recursive: true });
for (const id of kernelIds) {
  const kernel = kernels.find(k => k.id === id);
  if (!kernel) throw new Error(`no kernel ${id}`);
  for (const style of styles) writeFileSync(`${outDir}/${id}-${style}.wgsl`, kernel.wgsl(style));
}
