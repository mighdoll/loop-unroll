/** Rewrites the loops in naga's HLSL, to find which parts of naga's loop
 *  form block a hint. For each `<id>-loop.hlsl` in the input directory, it
 *  writes a copy to the output directory with these changes:
 *
 *  - `fold` makes the exit test read the index directly, as
 *    `if ((i < int(8)))`, in place of naga's copy into a temporary,
 *    `int _e21 = i; if ((_e21 < int(8)))`.
 *  - `nogate` moves each loop's continuing block, such as `i = i + 1`, from
 *    the top of the loop body, where naga guards it with a `loop_init` flag,
 *    to the end of the body. It leaves loops that contain `continue` as they
 *    are, because a `continue` would then skip the continuing block. In these
 *    kernels, only loops with bounds from a uniform contain `continue`.
 *
 *  Usage: node forms.ts <in dir> <out dir> fold|nogate...
 */
import { mkdirSync, readdirSync, readFileSync, writeFileSync } from "node:fs";

const [inDir, outDir, ...changes] = process.argv.slice(2);
mkdirSync(outDir, { recursive: true });
for (const file of readdirSync(inDir).filter(f => f.endsWith("-loop.hlsl"))) {
  let hlsl = readFileSync(`${inDir}/${file}`, "utf8");
  if (changes.includes("fold")) hlsl = foldExitTests(hlsl);
  if (changes.includes("nogate")) hlsl = moveContinuing(hlsl);
  writeFileSync(`${outDir}/${file}`, hlsl);
}

function foldExitTests(hlsl: string): string {
  const exitTest = /int (_e\d+) = (\w+);\n\s*if \(\(\1 < (int\(\d+\))\)\) \{/g;
  return hlsl.replace(exitTest, "if (($2 < $3)) {");
}

/** @return `hlsl` with each `loop_init` guarded block moved to the end of
 *  its loop, in loops without `continue`. naga writes a loop as below, with
 *  the loop's closing brace at the indent of `while`.
 *
 *      bool loop_init = true;
 *      while(true) {
 *          (loop counter lines, if any)
 *          if (!loop_init) {
 *              (continuing block)
 *          }
 *          loop_init = false;
 *          (body)
 *      }
 */
function moveContinuing(hlsl: string): string {
  const lines = hlsl.split("\n");
  const out: string[] = [];
  const open: { indent: string; continuing: string[] }[] = [];
  for (let i = 0; i < lines.length; i++) {
    const line = lines[i];
    const loop = line.match(/^(\s*)while\(true\) \{$/);
    const isGate = /^\s*bool loop_init\w* = true;$/.test(line);
    if (isGate && !hasContinue(lines, i + 1)) continue;
    if (!loop) {
      const isClose = open.length && line === `${open[open.length - 1].indent}}`;
      out.push(...(isClose ? open.pop()!.continuing : []), line);
      continue;
    }
    out.push(line);
    const continuing: string[] = [];
    if (!hasContinue(lines, i)) {
      while (/^\s*(if \(all\(loop_bound|loop_bound)/.test(lines[i + 1])) out.push(lines[++i]);
      const gate = lines[i + 1].match(/^\s*if \(!(loop_init\w*)\) \{$/);
      if (gate) {
        i++;
        while (lines[i + 1].trim() !== "}") continuing.push(lines[++i]);
        i += 2; // the guard's closing brace, then `loop_init = false;`
        if (lines[i].trim() !== `${gate[1]} = false;`) throw new Error(`unexpected ${lines[i]}`);
      }
    }
    open.push({ indent: loop[1], continuing });
  }
  return out.join("\n");
}

/** @return whether the loop whose `while` is at `lines[start]` contains
 *  `continue`, in its own body or a nested loop's */
function hasContinue(lines: string[], start: number): boolean {
  const indent = lines[start].match(/^\s*/)![0];
  const end = lines.findIndex((l, i) => i > start && l === `${indent}}`);
  return lines.slice(start, end).some(l => l.trim() === "continue;");
}
