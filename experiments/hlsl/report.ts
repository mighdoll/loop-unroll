/** Prints the result tables, in markdown, from the DXIL and WGSL that run.sh
 *  writes to the directory given as the first argument (usually gen/). */
import { existsSync, readFileSync } from "node:fs";
import { type DxilStats, dxilStats } from "./Dxil.ts";
import { kernels } from "../../web/src/Kernels.ts";

type Result = DxilStats | "error";

const genDir = process.argv[2] ?? "gen";
const ids = kernels.map(k => k.id).filter(id => existsSync(wgslPath(id)));
const variants = ["loop", "unroll", "unroll-n", "rolled", "let", "const"];
const variantLabels = ["as generated", "`[unroll]`", "`[unroll(n)]`", "`[loop]`", "`let`", "`const`"];

console.log(sections().join("\n\n"));

function sections(): string[] {
  return [
    "## Loops left / arrays in memory / instructions",
    "### Tint's HLSL, compiled with Dawn's arguments\n\n" + overview("tint"),
    "### naga's HLSL, compiled with wgpu's arguments\n\n" + overview("naga"),
    "## Counted loops that DXC unrolled without a hint\n\n" + unaided(),
    "## Hints on rewritten naga loops\n\n" + nagaForms(),
    "## Hinted against unrolled in WGSL\n\n" + equivalence(),
    "## Arrays in memory\n\n" + checkArrays(),
  ];
}

/** @return a table of loops, allocas, and instructions for each variant */
function overview(config: string): string {
  const header = ["Kernel", "loops", ...variantLabels];
  const rows = ids.map(id => {
    const cells = variants.map(v => {
      const r = load(config, id, v);
      if (!r) return "";
      return r === "error" ? "error" : `${r.loops} / ${r.allocas} / ${r.instructions}`;
    });
    const { total, counted } = loopCounts(id);
    return [id, `${total} (${counted} counted)`, ...cells];
  });
  return table(header, rows);
}

/** @return a table of how many counted loops DXC unrolled by itself */
function unaided(): string {
  const configs = { tint: "Tint, Dawn", naga: "naga, wgpu", "naga-nobound": "naga without counter" };
  const header = ["Kernel", ...Object.values(configs)];
  const rows = ids.map(id => {
    const { total, counted } = loopCounts(id);
    const cells = Object.keys(configs).map(config => {
      const r = load(config, id, "loop");
      if (!r || r === "error") return String(r);
      return `${total - r.loops} of ${counted}`;
    });
    return [id, ...cells];
  });
  return table(header, rows);
}

/** @return a table of each hint's effect on naga's loops, with parts of
 *  naga's loop form rewritten by forms.ts */
function nagaForms(): string {
  const forms = [
    ["naga", "yes", "copy", "yes"],
    ["naga-nogate", "yes", "copy", "no"],
    ["naga-fold", "yes", "direct", "yes"],
    ["naga-fold-nogate", "yes", "direct", "no"],
    ["naga-nobound", "no", "copy", "yes"],
    ["naga-nobound-nogate", "no", "copy", "no"],
    ["naga-nobound-fold", "no", "direct", "yes"],
    ["naga-nobound-fold-nogate", "no", "direct", "no"],
  ];
  const header = ["Loop counter", "Exit test", "`loop_init` flag", "`[unroll]`", "`[unroll(n)]`"];
  const rows = forms.map(([config, ...form]) => [
    ...form,
    hintEffect(config, "unroll"),
    hintEffect(config, "unroll-n"),
  ]);
  return table(header, rows);
}

/** @return the effect of a hint across the kernels, such as "unrolled (7)" */
function hintEffect(config: string, variant: string): string {
  const effects = ids.map(id => {
    const hinted = load(config, id, variant);
    const plain = load(config, id, "loop");
    if (!hinted || !plain || plain === "error") return "missing";
    if (hinted === "error") return "compile error";
    const { total, counted } = loopCounts(id);
    if (hinted.loops === total - counted && hinted.allocas === 0) return "unrolled";
    const left = hinted.hints.length ? `, DXIL keeps ${hinted.hints.join(", ")}` : "";
    if (sameCode(hinted, plain)) return `no effect${left}`;
    if (hinted.loops === plain.loops) return `not unrolled, code changed${left}`;
    return `partly unrolled${left}`;
  });
  const counts = new Map<string, number>();
  for (const e of effects) counts.set(e, (counts.get(e) ?? 0) + 1);
  return [...counts].map(([e, n]) => `${e} (${n})`).join(", ");
}

/** @return a table comparing each working hint with unrolling in WGSL */
function equivalence(): string {
  const pairs = [
    ["Tint, Dawn: `[unroll]`", "tint", "unroll", "tint", "let"],
    ["Tint, fast math: `[unroll]`", "tint-fast", "unroll", "tint-fast", "let"],
    ["naga, exit test direct: `[unroll(n)]`", "naga-fold", "unroll-n", "naga", "let"],
    ["naga, all three rewritten: `[unroll]`", "naga-nobound-fold-nogate", "unroll", "naga-nobound", "let"],
  ];
  const header = ["Kernel", ...pairs.map(p => p[0])];
  const rows = ids.map(id => {
    const cells = pairs.map(([, config, variant, baseConfig, baseVariant]) => {
      const a = load(config, id, variant);
      const b = load(baseConfig, id, baseVariant);
      if (!a || !b || a === "error" || b === "error") return "n/a";
      return compare(a, b);
    });
    return [id, ...cells];
  });
  return table(header, rows);
}

/** @return how `a` differs from `b` */
function compare(a: DxilStats, b: DxilStats): string {
  if (a.normalized === b.normalized) return "identical";
  if (sameCode(a, b)) return "same instructions, reordered";
  const ops = (s: DxilStats) => `${s.floatOps.add}+ ${s.floatOps.mul}x ${s.floatOps.mad}mad`;
  return `${a.instructions} vs ${b.instructions} (${ops(a)} vs ${ops(b)})`;
}

/** @return a check that every array left in memory is indexed dynamically */
function checkArrays(): string {
  const configs = ["tint", "tint-fast", "naga", "naga-nobound"];
  const exceptions = configs.flatMap(config =>
    ids.flatMap(id =>
      variants.flatMap(v => {
        const r = load(config, id, v);
        if (!r || r === "error" || r.allocas === 0 || r.dynamicGeps > 0) return [];
        return [`${config}/${id}-${v}`];
      }),
    ),
  );
  if (!exceptions.length) return "Every result with an `alloca` also indexes it dynamically.";
  return `Results with an \`alloca\` and no dynamic index: ${exceptions.join(", ")}`;
}

/** @return whether two results have the same instructions, ignoring their
 *  order and value numbers */
function sameCode(a: DxilStats, b: DxilStats): boolean {
  const key = (s: DxilStats) => s.normalized.replace(/%\d+/g, "%").split("\n").sort().join("\n");
  return key(a) === key(b);
}

function load(config: string, id: string, variant: string): Result | undefined {
  const base = `${genDir}/dxil/${config}/${id}-${variant}`;
  if (!existsSync(`${base}.log`)) return undefined;
  if (/^exit /m.test(readFileSync(`${base}.log`, "utf8"))) return "error";
  return dxilStats(readFileSync(`${base}.ll`, "utf8"));
}

/** @return the number of loops in a kernel, and how many are counted */
function loopCounts(id: string): { total: number; counted: number } {
  const loops = [...readFileSync(wgslPath(id), "utf8").matchAll(/for \((.*?)\)/g)];
  const counted = loops.filter(m => /^var i = 0; i < \d+; i\+\+$/.test(m[1])).length;
  return { total: loops.length, counted };
}

function wgslPath(id: string): string {
  return `${genDir}/wgsl/${id}-loop.wgsl`;
}

function table(header: string[], rows: string[][]): string {
  const line = (cells: string[]) => `| ${cells.join(" | ")} |`;
  return [line(header), line(header.map(() => "---")), ...rows.map(line)].join("\n");
}
