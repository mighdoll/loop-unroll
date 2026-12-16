#!/usr/bin/env node
// Writes the SPIR-V that Dawn generates for each WGSL file, as Dawn's own
// disassembly, to <out dir>/<name>.spvasm. It needs Dawn's Vulkan backend, so
// it runs on Linux, such as in the Mesa container, with a Mesa driver through
// drm-shim or with Mesa's software driver (lavapipe). Dawn picks its toggles
// for the device it finds, so this checks tint-spv against Dawn itself.
// Usage: node dawn-spv.ts <out dir> gen/wgsl/*.wgsl
import { execFileSync } from "node:child_process";
import { mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { basename } from "node:path";

const marker = "/* Dumped SPIRV disassembly */\n";
const args = process.argv.slice(2);

if (args[0] === "--child") await dump(args[1]);
else args.slice(1).forEach(wgsl => writeSpirv(wgsl, args[0]));

/** Runs Dawn in a child process, because Dawn writes its log to the
 *  process's stdout, where this process can't separate it from other output. */
function writeSpirv(wgsl: string, outDir: string): void {
  const log = execFileSync(process.execPath, [import.meta.filename, "--child", wgsl], {
    encoding: "utf8",
  });
  const start = log.indexOf(marker);
  if (start < 0) throw new Error(`no SPIR-V in Dawn's log for ${wgsl}:\n${log}`);
  const end = log.indexOf("OpFunctionEnd\n", log.lastIndexOf("OpFunctionEnd"));
  mkdirSync(outDir, { recursive: true });
  const asm = log.slice(start + marker.length, end + "OpFunctionEnd\n".length);
  writeFileSync(`${outDir}/${basename(wgsl, ".wgsl")}.spvasm`, asm);
  console.log(log.slice(0, start).match(/adapter: .*/)?.[0] ?? "", wgsl);
}

/** Compiles one shader with dump_shaders on, so that Dawn logs its SPIR-V. */
async function dump(wgsl: string): Promise<void> {
  const { create } = await import("webgpu");
  const gpu = create(["backend=vulkan", "enable-dawn-features=dump_shaders"]);
  const adapter = await gpu.requestAdapter();
  console.log(`adapter: ${adapter.info.vendor} ${adapter.info.device} ${adapter.info.description}`);
  const device = await adapter.requestDevice();
  const module = device.createShaderModule({ code: readFileSync(wgsl, "utf8") });
  await device.createComputePipelineAsync({ layout: "auto", compute: { module } });
  process.exit(0);
}
