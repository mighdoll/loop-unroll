import { formatMs, type Machine } from "./Report.ts";
import type { CaseResult, StyleResult } from "./Stress.ts";

/** @return a case as text cells: body, iterations, speedup, and the loop's and
 *  the unrolled version's run and compile times, and what happened */
export function caseCells(result: CaseResult): string[] {
  const { loop, let: unrolled } = result.styles;
  const speedup =
    loop?.timing && unrolled?.timing
      ? `${(loop.timing.median / unrolled.timing.median).toFixed(1)}x`
      : "-";
  const run = (s?: StyleResult) => (s?.timing ? formatMs(s.timing.median) : "-");
  const compile = (s?: StyleResult) => (s ? `${s.compile.toFixed(0)} + ${s.firstRun.toFixed(0)}` : "-");
  return [
    result.body,
    String(result.count),
    speedup,
    run(loop),
    run(unrolled),
    compile(loop),
    compile(unrolled),
    outcome(result),
  ];
}

/** @return the results as Markdown, for pasting into an issue or a message */
export function stressReportText(results: CaseResult[], machine: Machine): string {
  return [
    `GPU: ${[machine.name, machine.adapter].filter(Boolean).join(", ") || "not reported"}`,
    `Browser: ${machine.userAgent}`,
    `Timed with: ${[...new Set(results.flatMap(r => r.clock ?? []))].join(", ") || "nothing"}`,
    "",
    "| body | iterations | speedup | loop | unrolled | compile loop | compile unrolled | result |",
    "| --- | --- | --- | --- | --- | --- | --- | --- |",
    ...results.map(r => `| ${caseCells(r).map(c => c.replaceAll("|", "/")).join(" | ")} |`),
    "",
    "Run times are median ms per million threads. Compile times are ms to create the",
    "pipeline + ms for a first small dispatch. The speedup is loop / unrolled.",
  ].join("\n");
}

function outcome({ problem, skipped, mismatch }: CaseResult): string {
  if (problem) return problem;
  if (skipped) return "skipped, after the problem above";
  return mismatch ? "output differs" : "ok";
}
