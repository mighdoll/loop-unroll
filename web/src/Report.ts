import type { BenchResult, KernelResult } from "./Bench.ts";

/** What the page knows about the machine it runs on. */
export interface Machine {
  /** typed in by the person running the page */
  name: string;
  adapter: string;
  userAgent: string;
}

/** @return how many times faster the unrolled kernel is than the loop. It uses
 *  the `let` style, which is the safer form for a tool to generate. */
export function speedup({ timings }: KernelResult): number {
  return timings.loop.median / timings.let.median;
}

/** @return the results as Markdown, for pasting into an issue or a message */
export function reportText({ clock, results }: BenchResult, machine: Machine): string {
  const rows = results.map(r => {
    const { loop, let: withLet, const: withConst } = r.timings;
    const times = [loop, withLet, withConst].map(t => formatMs(t.median));
    const spread = formatMs(loop.p90 - loop.p10);
    const check = r.mismatches.length ? `differs: ${r.mismatches.join(", ")}` : "ok";
    return `| ${[r.kernel.id, ...times, `${speedup(r).toFixed(2)}x`, spread, check].join(" | ")} |`;
  });
  return [
    `GPU: ${[machine.name, machine.adapter].filter(Boolean).join(", ") || "not reported"}`,
    `Browser: ${machine.userAgent}`,
    `Timed with: ${clock}`,
    "",
    "| kernel | loop | unrolled let | unrolled const | speedup | loop p10 to p90 | output |",
    "| --- | --- | --- | --- | --- | --- | --- |",
    ...rows,
    "",
    "Times are median ms per million threads. The speedup is loop / unrolled let.",
  ].join("\n");
}

/** @return `ms` with three significant digits */
export function formatMs(ms: number): string {
  return ms >= 100 ? ms.toFixed(0) : ms.toPrecision(3);
}
