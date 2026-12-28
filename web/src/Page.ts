import type { Machine } from "./Report.ts";

/** @return the element with this id, which must exist */
export function byId<T extends HTMLElement = HTMLElement>(id: string): T {
  const element = document.getElementById(id);
  if (!element) throw new Error(`missing element: ${id}`);
  return element as T;
}

export async function requestAdapter(): Promise<GPUAdapter> {
  if (!navigator.gpu) throw new Error("This browser doesn't support WebGPU.");
  const adapter = await navigator.gpu.requestAdapter({ powerPreference: "high-performance" });
  if (!adapter) throw new Error("WebGPU is available, but no GPU was found.");
  return adapter;
}

/** @return the machine's name from the page's text field, and what the browser
 *  tells about the GPU */
export function describeMachine(adapter: GPUAdapter): Machine {
  const { vendor, architecture, device, description } = adapter.info;
  return {
    name: byId<HTMLInputElement>("machine").value.trim(),
    // Safari repeats the vendor in every field.
    adapter: [...new Set([vendor, architecture, device, description])].filter(Boolean).join(" "),
    userAgent: navigator.userAgent,
  };
}

export function showStatus(text: string, isError = false): void {
  const status = byId("status");
  status.textContent = text;
  status.classList.toggle("error", isError);
}

/** Shows the results section, with `text` ready to copy. */
export function showReport(text: string): void {
  const report = byId<HTMLTextAreaElement>("report");
  const copyButton = byId<HTMLButtonElement>("copy");
  report.value = text;
  copyButton.textContent = "Copy results";
  copyButton.onclick = () => copyText(report, copyButton);
  byId("results").hidden = false;
}

async function copyText(report: HTMLTextAreaElement, copyButton: HTMLButtonElement): Promise<void> {
  try {
    await navigator.clipboard.writeText(report.value);
    copyButton.textContent = "Copied";
  } catch {
    // Clipboard access needs https or permission, so leave the text selected.
    report.select();
    copyButton.textContent = "Press copy on your keyboard";
  }
}
