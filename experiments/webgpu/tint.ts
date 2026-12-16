#!/usr/bin/env node
// Writes the MSL that Dawn passes to Metal for each WGSL file, to
// gen/tint/<name>.metal. With --renamed, Dawn renames symbols as it does by
// default, and the output goes to gen/tint-renamed/.
// Usage: node tint.ts [--renamed] wgsl/*.wgsl
import { execFileSync } from "node:child_process";
import { mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { basename } from "node:path";
import { webgpuPackage } from "./Dawn.ts";

const marker = "/* Dumped generated MSL */\n";
const args = process.argv.slice(2);
const isChild = args[0] === "--child";
const isRenamed = args.includes("--renamed");
const files = args.filter(a => !a.startsWith("--"));

if (isChild) await dump(files[0], isRenamed);
else files.forEach(f => writeMsl(f, isRenamed));

/** Runs Dawn in a child process, because Dawn writes its log to the
 *  process's stdout, where this process can't separate it from other output. */
function writeMsl(wgsl: string, renamed: boolean): void {
  const childArgs = [import.meta.filename, "--child", wgsl];
  if (renamed) childArgs.push("--renamed");
  const log = execFileSync(process.execPath, childArgs, { encoding: "utf8" });
  const start = log.indexOf(marker);
  if (start < 0) throw new Error(`no MSL in Dawn's log for ${wgsl}:\n${log}`);
  const dir = renamed ? "gen/tint-renamed" : "gen/tint";
  mkdirSync(dir, { recursive: true });
  const msl = log.slice(start + marker.length).trimEnd() + "\n";
  writeFileSync(`${dir}/${basename(wgsl, ".wgsl")}.metal`, msl);
}

/** Compiles one shader with dump_shaders on, so that Dawn logs its MSL. */
async function dump(wgsl: string, renamed: boolean): Promise<void> {
  const { create } = await import(webgpuPackage);
  const toggles = renamed ? "dump_shaders" : "dump_shaders,disable_symbol_renaming";
  const gpu = create([`enable-dawn-features=${toggles}`]);
  const device = await (await gpu.requestAdapter()).requestDevice();
  const module = device.createShaderModule({ code: readFileSync(wgsl, "utf8") });
  await device.createComputePipelineAsync({ layout: "auto", compute: { module } });
  process.exit(0);
}
