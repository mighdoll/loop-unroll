import { benchFeatures, type KernelResult, runBench } from "./src/Bench.ts";
import { kernels } from "./src/Kernels.ts";
import { formatMs, reportText, speedup } from "./src/Report.ts";

const runButton = byId<HTMLButtonElement>("run");
const copyButton = byId<HTMLButtonElement>("copy");
const report = byId<HTMLTextAreaElement>("report");
const status = byId("status");

runButton.addEventListener("click", run);
copyButton.addEventListener("click", copyReport);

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
  if (!navigator.gpu) throw new Error("This browser doesn't support WebGPU.");
  const adapter = await navigator.gpu.requestAdapter({ powerPreference: "high-performance" });
  if (!adapter) throw new Error("WebGPU is available, but no GPU was found.");
  const device = await adapter.requestDevice({ requiredFeatures: benchFeatures(adapter) });
  const lost = device.lost.then(info => {
    throw new Error(`The GPU stopped responding, so the test ended. ${info.message}`);
  });
  const onProgress = (done: number, total: number, label: string) =>
    showStatus(`Testing ${Math.min(done + 1, total)} of ${total}: ${label}`);
  const bench = await Promise.race([runBench(device, kernels, { onProgress }), lost]);

  const { vendor, architecture, device: model, description } = adapter.info;
  const machine = {
    name: byId<HTMLInputElement>("machine").value.trim(),
    // Safari repeats the vendor in every field.
    adapter: [...new Set([vendor, architecture, model, description])].filter(Boolean).join(" "),
    userAgent: navigator.userAgent,
  };
  byId("rows").replaceChildren(...bench.results.map(resultRow));
  report.value = reportText(bench, machine);
  copyButton.textContent = "Copy results";
  byId("results").hidden = false;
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

async function copyReport(): Promise<void> {
  try {
    await navigator.clipboard.writeText(report.value);
    copyButton.textContent = "Copied";
  } catch {
    // Clipboard access needs https or permission, so leave the text selected.
    report.select();
    copyButton.textContent = "Press copy on your keyboard";
  }
}

function showStatus(text: string, isError = false): void {
  status.textContent = text;
  status.classList.toggle("error", isError);
}

function byId<T extends HTMLElement = HTMLElement>(id: string): T {
  const element = document.getElementById(id);
  if (!element) throw new Error(`missing element: ${id}`);
  return element as T;
}
