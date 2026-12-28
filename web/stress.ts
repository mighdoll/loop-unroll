import { benchFeatures } from "./src/Bench.ts";
import { byId, describeMachine, requestAdapter, showReport, showStatus } from "./src/Page.ts";
import type { Machine } from "./src/Report.ts";
import { type CaseResult, runStress, stressBodies, stressCounts } from "./src/Stress.ts";
import { caseCells, stressReportText } from "./src/StressReport.ts";

/** A run's progress. It's kept in local storage, because a driver problem can
 *  close the tab or the browser. */
interface Saved {
  machine: Machine;
  results: CaseResult[];
  /** the case that was running, and its step, until the run ends */
  current?: { result: CaseResult; step: string };
}

const storageKey = "loop-unroll-stress";
const runButton = byId<HTMLButtonElement>("run");
/** results of an interrupted run, to continue from */
let earlier: CaseResult[] = [];

runButton.addEventListener("click", run);
showInterrupted();

async function run(): Promise<void> {
  runButton.disabled = true;
  showStatus("Starting");
  try {
    await runAndShow();
    showStatus("Done");
  } catch (e) {
    showStatus(e instanceof Error ? e.message : String(e), true);
  } finally {
    earlier = [];
    runButton.disabled = false;
    runButton.textContent = "Run again";
  }
}

async function runAndShow(): Promise<void> {
  const saved: Saved = { machine: describeMachine(await requestAdapter()), results: earlier };
  const total = stressBodies.length * stressCounts.length;
  const openDevice = async () => {
    const adapter = await requestAdapter();
    return adapter.requestDevice({ requiredFeatures: benchFeatures(adapter) });
  };
  const onStep = (result: CaseResult, step: string) => {
    save({ ...saved, current: { result, step } });
    const label = stressBodies.find(b => b.id === result.body)?.label;
    showStatus(`${saved.results.length + 1} of ${total}: ${label}, ${result.count} iterations, ${step}`);
  };
  const onResult = (results: CaseResult[]) => {
    saved.results = [...results];
    save(saved);
    show(saved);
  };
  saved.results = await runStress(openDevice, { done: earlier, onStep, onResult });
  save(saved);
  show(saved);
}

/** Shows the results of a run that never ended, and offers to continue. The
 *  step that it stopped in counts as a problem. */
function showInterrupted(): void {
  const saved = load();
  if (!saved?.current) return;
  const { result, step } = saved.current;
  const problem = `${step}: the page closed or stopped here`;
  earlier = [...saved.results, { ...result, problem }];
  const rest: Saved = { machine: saved.machine, results: earlier };
  byId<HTMLInputElement>("machine").value = saved.machine.name;
  show(rest);
  showStatus("The last run didn't finish. Continue skips the shader that it stopped at.", true);
  runButton.textContent = "Continue";
}

function show({ results, machine }: Saved): void {
  byId("rows").replaceChildren(...results.map(resultRow));
  showReport(stressReportText(results, machine));
}

function resultRow(result: CaseResult): HTMLTableRowElement {
  const row = document.createElement("tr");
  const label = stressBodies.find(b => b.id === result.body)?.label ?? result.body;
  for (const text of [label, ...caseCells(result).slice(1)]) row.insertCell().textContent = text;
  return row;
}

function save(saved: Saved): void {
  try {
    localStorage.setItem(storageKey, JSON.stringify(saved));
  } catch {
    // Without storage, a crash loses the results, and the test still runs.
  }
}

function load(): Saved | undefined {
  try {
    return JSON.parse(localStorage.getItem(storageKey) ?? "null") ?? undefined;
  } catch {
    return undefined;
  }
}
