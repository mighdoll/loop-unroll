/** Measures from DXC's disassembly (`dxc -Fc`) of a compute shader whose
 *  entry point is `main`. */
export interface DxilStats {
  /** loops left in `main`, counted by their headers */
  loops: number;
  /** loop hints that DXC left on back edges, such as `unroll.full` */
  hints: string[];
  /** arrays left in memory. DXIL splits an array of vectors into one array
   *  per component, so `array<vec4f, 8>` makes 4. */
  allocas: number;
  /** array accesses with an index that isn't constant */
  dynamicGeps: number;
  /** instructions in `main` */
  instructions: number;
  /** float adds, subtracts, multiplies, and fused multiply-adds */
  floatOps: { add: number; mul: number; mad: number };
  /** the instructions with comments dropped and phi operands sorted, so that
   *  two functions compare equal when they differ only in phi operand order */
  normalized: string;
}

/** @return measures of `main` in the disassembly `ll` */
export function dxilStats(ll: string): DxilStats {
  const body = mainBody(ll);
  const backEdges = findBackEdges(blocks(body));
  const hints = backEdges.flatMap(({ branch }) => {
    const id = branch.match(/!llvm\.loop !(\d+)/)?.[1];
    return id ? loopStrings(ll, id) : [];
  });
  const instructions = body.filter(line => /^ {2}\S/.test(line));
  const count = (re: RegExp) => instructions.filter(line => re.test(line)).length;
  return {
    loops: new Set(backEdges.map(e => e.header)).size,
    hints: [...new Set(hints)],
    allocas: count(/= alloca /),
    dynamicGeps: count(/getelementptr .*, i32 %/),
    instructions: instructions.length,
    floatOps: {
      add: count(/= f(add|sub) /),
      mul: count(/= fmul /),
      mad: count(/@dx\.op\.tertiary\.f32\(i32 46,/),
    },
    normalized: instructions.map(normalize).join("\n"),
  };
}

/** @return the lines of `define void @main()`, without the braces */
function mainBody(ll: string): string[] {
  const lines = ll.split("\n");
  const start = lines.findIndex(line => line.startsWith("define void @main("));
  const end = lines.findIndex((line, i) => i > start && line === "}");
  if (start < 0 || end < 0) throw new Error("no main function");
  return lines.slice(start + 1, end);
}

interface Block {
  id: string;
  successors: string[];
  /** the block's terminator, which holds any `!llvm.loop` metadata */
  branch: string;
}

/** @return the basic blocks of a function body, in order. The entry block
 *  has no label line, and LLVM numbers it %0 in a function without
 *  arguments. */
function blocks(body: string[]): Block[] {
  const result: Block[] = [{ id: "0", successors: [], branch: "" }];
  for (const line of body) {
    const label = line.match(/^; <label>:(\d+)/)?.[1];
    if (label) result.push({ id: label, successors: [], branch: "" });
    else if (/^ {2}(br|switch) /.test(line)) {
      const block = result[result.length - 1];
      block.successors = [...line.matchAll(/label %(\d+)/g)].map(m => m[1]);
      block.branch = line;
    }
  }
  return result;
}

/** @return the edges whose target dominates their source. Each such target
 *  is the header of a natural loop. */
function findBackEdges(cfg: Block[]): { header: string; branch: string }[] {
  const dominators = findDominators(cfg);
  return cfg.flatMap(block =>
    block.successors
      .filter(s => dominators.get(block.id)?.has(s))
      .map(header => ({ header, branch: block.branch })),
  );
}

/** @return each block's dominators, by the iterative data flow method */
function findDominators(cfg: Block[]): Map<string, Set<string>> {
  const ids = cfg.map(b => b.id);
  const preds = new Map(ids.map(id => [id, cfg.filter(b => b.successors.includes(id)).map(b => b.id)]));
  const dom = new Map(ids.map(id => [id, new Set(id === "0" ? ["0"] : ids)]));
  let changed = true;
  while (changed) {
    changed = false;
    for (const id of ids.slice(1)) {
      const sets = (preds.get(id) ?? []).map(p => dom.get(p)!);
      const meet = sets.length ? ids.filter(d => sets.every(s => s.has(d))) : [];
      const next = new Set([...meet, id]);
      if (next.size !== dom.get(id)!.size) {
        dom.set(id, next);
        changed = true;
      }
    }
  }
  return dom;
}

/** @return the `llvm.loop.*` strings in metadata node `id` and the nodes
 *  it refers to, without the `llvm.loop.` prefix */
function loopStrings(ll: string, id: string, seen = new Set<string>()): string[] {
  if (seen.has(id)) return [];
  seen.add(id);
  const node = ll.match(new RegExp(`^!${id} = (.*)$`, "m"))?.[1] ?? "";
  const own = [...node.matchAll(/!"llvm\.loop\.([\w.]+)"/g)].map(m => m[1]);
  const refs = [...node.matchAll(/!(\d+)/g)].map(m => m[1]);
  return [...own, ...refs.flatMap(r => loopStrings(ll, r, seen))];
}

function normalize(line: string): string {
  const code = line.replace(/\s*;.*$/, "").replace(/, !dbg !\d+/, "");
  const phi = code.match(/^(.*= phi \w+ )(.*)$/);
  if (!phi) return code;
  const incoming = phi[2].match(/\[[^\]]*\]/g) ?? [];
  return phi[1] + incoming.sort().join(", ");
}
