import { benchFeatures, type KernelResult, runBench } from "./src/Bench.ts";
import { kernels } from "./src/Kernels.ts";
import { byId, describeMachine, requestAdapter, showReport, showStatus } from "./src/Page.ts";
import { formatMs, reportText, speedup } from "./src/Report.ts";

const runButton = byId<HTMLButtonElement>("run");

runButton.addEventListener("click", run);

async function run(): Promise<void> {
  runButton.disabled = true;
  byId("results").hidden = true;
  showStatus("Starting");
  try {
    await runAndShow();
    showStatus("Done");
  } catch (e) {
    showStatus(e instanceof Error ? e.message : String(e), true);
  } finally {
    runButton.disabled = false;
    runButton.textContent = "Run again";
  }
}

async function runAndShow(): Promise<void> {
  const adapter = await requestAdapter();
  const device = await adapter.requestDevice({ requiredFeatures: benchFeatures(adapter) });
  const lost = device.lost.then(info => {
    throw new Error(`The GPU stopped responding, so the test ended. ${info.message}`);
  });
  const onProgress = (done: number, total: number, label: string) =>
    showStatus(`Testing ${Math.min(done + 1, total)} of ${total}: ${label}`);
  const bench = await Promise.race([runBench(device, kernels, { onProgress }), lost]);

  byId("rows").replaceChildren(...bench.results.map(resultRow));
  showReport(reportText(bench, describeMachine(adapter)));
}

function resultRow(result: KernelResult): HTMLTableRowElement {
  const { loop, let: withLet, const: withConst } = result.timings;
  const times = [loop, withLet, withConst].map(t => formatMs(t.median));
  const row = document.createElement("tr");
  for (const text of [result.kernel.label, `${speedup(result).toFixed(1)}x`, ...times]) {
    row.insertCell().textContent = text;
  }
  return row;
}
