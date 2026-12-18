#!/usr/bin/env node
// Prints the harness results of run.sh as two Markdown tables: median GPU ms,
// and native code bytes and hash, with a row per variant and a column per N.
// `node table.ts webkit` prints the tables for the WebKit manifests.
// Usage: node table.ts [webkit]
import { readFileSync } from "node:fs";
import { sizes } from "./wgsl.ts";

interface Variant {
  name: string;
  codeBytes: number;
  codeHash: string;
  gpuMs: { median: number };
}

const suffix = process.argv[2] ? `-${process.argv[2]}` : "";
const runs = sizes.map(n => {
  const path = `gen/n${n}${suffix}.results.json`;
  const results: { variants: Variant[] } = JSON.parse(readFileSync(path, "utf8"));
  return new Map(results.variants.map(v => [v.name, v]));
});
const names = [...runs[0].keys()];
const header = `| Variant | ${sizes.join(" | ")} |\n| --- |${sizes.map(() => " ---: |").join("")}`;

console.log(header);
names.forEach(name => row(name, v => ms(v.gpuMs.median)));
console.log();
console.log(header);
names.forEach(name => row(name, v => `${v.codeBytes} \`${v.codeHash}\``));

function row(name: string, cell: (v: Variant) => string): void {
  console.log(`| ${name} | ${runs.map(r => cell(r.get(name)!)).join(" | ")} |`);
}

function ms(x: number): string {
  return x < 10 ? x.toFixed(2) : x.toFixed(1);
}
