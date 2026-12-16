#!/usr/bin/env python3
"""Tabulates the Mali Offline Compiler's reports from arm/compile.sh.

Usage: report.py <reports dir> <output dir>
Reads <reports dir>/<core>/<generator>/<kernel>-<variant>.json, and writes
a table per core to <output dir>/<core>.md, a summary to
<output dir>/summary.md, and checks to stdout.

malioc reports no machine code, so a loop's unrolling is judged from the
report.
- "Total instruction cycles" counts every instruction once, whatever the
  control flow, so it grows with unrolled copies as code size does.
- A rolled loop that indexes a local array with its counter needs the
  array in memory or in registers with dynamic indexing. Stack alloca bytes
  show the first.
- Two versions whose reports agree in every number probably have the same
  code, but the report doesn't show it.
"""

import glob
import json
import os
import sys

kernels = ["array-4", "array-8", "array-16", "array-32", "filter-8", "kuwahara", "noise-8"]
# Loop versions only: longer loops, and loops with a u32 counter.
probes = ["array-64", "array-256"] + [f"{k}-u32" for k in kernels]
variants = ["loop", "unroll", "dontunroll", "let", "const"]
generators = ["tint-arm", "tint-arm-noreconv", "tint", "tint-noreconv", "naga", "naga-nobound"]


def main():
    reports, out = sys.argv[1:]
    records = read_reports(reports)
    os.makedirs(out, exist_ok=True)
    cores = sorted({r["core"] for r in records}, key=core_order)
    for core in cores:
        with open(f"{out}/{core}.md", "w") as f:
            f.write(table(core, [r for r in records if r["core"] == core]))
    with open(f"{out}/records.json", "w") as f:
        json.dump(records, f, indent=1)
    with open(f"{out}/summary.md", "w") as f:
        f.write(summary(records, cores))
    print(checks(records, cores))


def core_order(core):
    order = ["Mali-G52", "Mali-G76", "Mali-G57", "Mali-G78", "Mali-G710", "Mali-G715",
             "Mali-G725", "Immortalis-G925", "Mali_G1"]
    return order.index(core) if core in order else len(order)


def read_reports(reports):
    records = []
    for path in sorted(glob.glob(f"{reports}/*/*/*.json")):
        core, gen, name = path.split("/")[-3:]
        with open(path) as f:
            shader = json.load(f)["shaders"][0]
        variant = shader["variants"][0]
        perf = variant["performance"]
        props = {p["name"]: p["value"] for p in variant["properties"]}
        kernel, version = name[: -len(".json")].rsplit("-", 1)
        records.append({
            "core": core, "generator": gen, "kernel": kernel, "variant": version,
            "driver": shader["driver"], "architecture": shader["hardware"]["architecture"],
            "warnings": shader.get("warnings", []),
            "total": cycles(perf, "total_cycles"),
            "shortest": cycles(perf, "shortest_path_cycles"),
            "longest": cycles(perf, "longest_path_cycles"),
            "registers": props["work_registers_used"],
            "occupancy": props["thread_occupancy"],
            "alloca": props.get("stack_alloca_bytes", 0),
            "spill": props.get("stack_spill_bytes", 0),
            # Every number in the report, to compare two versions.
            "fingerprint": json.dumps([perf, variant["properties"]], sort_keys=True),
        })
    return records


def cycles(perf, row):
    """@return a report row's cycles by pipeline, with Bifrost's arithmetic
    pipeline under the name of Valhall's total, arith_total"""
    counts = dict(zip(perf["pipelines"], perf[row]["cycle_count"]))
    if "arithmetic" in counts:
        counts["arith_total"] = counts.pop("arithmetic")
    return counts


def cell(rec, same):
    total = rec["total"]
    parts = [f"A {total['arith_total']:.2f}", f"LS {total['load_store']:.2f}",
             f"{rec['registers']}r"]
    if rec["alloca"]:
        parts.append(f"alloca {rec['alloca']}")
    if rec["spill"]:
        parts.append(f"spill {rec['spill']}")
    text = " ".join(parts)
    return f"{text} ={same}" if same else text


def table(core, records):
    first = records[0]
    by_key = {(r["generator"], r["kernel"], r["variant"]): r for r in records}
    lines = [f"# {core}", "", f"{first['architecture']}, driver {first['driver']}", "",
             "Total instruction cycles for the arithmetic (A) and load/store (LS) "
             "pipelines, work registers (r), and stack bytes for arrays (alloca) "
             "and for spilled registers (spill). \"=l\" means every number in the "
             "report matches the column whose name starts with l, \"=u\" unroll, "
             "and so on.", "",
             "| kernel | generator | " + " | ".join(variants) + " |",
             "| --- | --- |" + " --- |" * len(variants)]
    for kernel in kernels + probes:
        for gen in generators:
            row = [by_key.get((gen, kernel, v)) for v in variants]
            if not any(row):
                continue
            cells = []
            for i, rec in enumerate(row):
                if not rec:
                    cells.append("")
                    continue
                same = [variants[j][0] for j in range(i)
                        if row[j] and row[j]["fingerprint"] == rec["fingerprint"]]
                cells.append(cell(rec, same[0] if same else ""))
            lines.append(f"| {kernel} | {gen} | " + " | ".join(cells) + " |")
    return "\n".join(lines) + "\n"


def summary(records, cores):
    """@return per core, the arithmetic total cycles and stack alloca bytes
    of each kernel's loop versions, next to its `let` version"""
    by_key = {(r["core"], r["generator"], r["kernel"], r["variant"]): r for r in records}
    cols = [("tint-arm", "", "loop"), ("tint-arm", "", "unroll"), ("tint-arm", "-u32", "loop"),
            ("tint-arm-noreconv", "", "loop"), ("tint-arm-noreconv", "", "unroll"),
            ("tint-arm-noreconv", "", "dontunroll"), ("naga", "", "loop"),
            ("naga-nobound", "", "loop"), ("tint-arm", "", "let")]
    head = ["Tint loop", "Tint Unroll", "Tint u32 loop", "no MR loop", "no MR Unroll",
            "no MR DontUnroll", "naga loop", "naga-nobound loop", "`let`"]
    lines = ["Each cell gives total arithmetic cycles, and stack bytes for arrays "
             "after a slash when there are any. Tint is tint-arm, the SPIR-V that "
             "Dawn writes for Arm's driver on Android. \"no MR\" is the same "
             "SPIR-V without maximal reconvergence (tint-arm-noreconv).", ""]
    for core in cores:
        lines += [f"### {core}", "", "| kernel | " + " | ".join(head) + " |",
                  "| --- |" + " --: |" * len(head)]
        for kernel in kernels + ["array-64", "array-256"]:
            cells = []
            for gen, suffix, variant in cols:
                rec = by_key.get((core, gen, kernel + suffix, variant))
                if not rec:
                    cells.append("")
                    continue
                text = f"{rec['total']['arith_total']:.2f}"
                cells.append(f"{text} / {rec['alloca']}" if rec["alloca"] else text)
            lines.append(f"| {kernel} | " + " | ".join(cells) + " |")
        lines.append("")
    return "\n".join(lines)


def checks(records, cores):
    """@return a line per core and generator, counting the kernels whose
    Unroll and DontUnroll reports match the loop report in every number,
    and the loop versions that keep an array on the stack where the `let`
    version doesn't"""
    out = [f"warnings in {sum(bool(r['warnings']) for r in records)} of {len(records)} reports"]
    for core in cores:
        for gen in generators:
            recs = {(r["kernel"], r["variant"]): r for r in records
                    if r["core"] == core and r["generator"] == gen}
            ks = [k for k in kernels + probes if (k, "loop") in recs]
            if not ks:
                continue
            loop = {k: recs[k, "loop"]["fingerprint"] for k in ks}
            unroll = sum(recs[k, "unroll"]["fingerprint"] == loop[k] for k in ks)
            dont = sum(recs[k, "dontunroll"]["fingerprint"] == loop[k] for k in ks)
            stack = [k for k in kernels
                     if recs[k, "loop"]["alloca"] > recs[k, "let"]["alloca"]]
            out.append(f"{core} {gen}: of {len(ks)} kernels, Unroll = loop {unroll}, "
                       f"DontUnroll = loop {dont}; loop keeps arrays on the stack in "
                       f"{', '.join(stack) or 'none'}")
    return "\n".join(out)


if __name__ == "__main__":
    main()
