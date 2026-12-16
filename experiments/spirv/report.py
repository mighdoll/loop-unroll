#!/usr/bin/env python3
"""Summarizes the compiled code in gen/rga and gen/mesa.

Usage: report.py > results/checks.txt
Writes gen/results.json, with one record per compiled module, a table per
compiler and GPU to results/<compiler>-<gpu>.md, and the README's compact
tables to results/summary.md. Prints counts that check the main findings.

For AMD code, it builds the control flow graph from the ISA and counts its
natural loops: blocks that are the target of a branch from a block they
dominate. Counting backward branches instead would overcount, because LLPC's
structurizer adds backward jumps on the exit paths of some loops. For Intel
code it reads ANV's "Loops" statistic. The printed checks compare the AMD
count with the loops in RADV's NIR, and ANV's statistic with its `while`
instructions.
"""

import glob
import hashlib
import json
import os
import re

kernels = ["array-4", "array-8", "array-16", "array-32", "filter-8", "kuwahara", "noise-8"]
# Loop versions only, to find each compiler's limits.
probes = ["array-64", "array-256"]
variants = ["loop", "unroll", "dontunroll", "let", "const"]
generators = ["tint", "naga", "naga-nobound"]
# Loops that aren't counted loops, so stay in every version: the loop over
# `size` in array and noise, and the two pixel loops in filter and kuwahara.
# The array kernels take the defaults, 1 here and 2 in counted_loops.
other_loops = {"filter-8": 2, "kuwahara": 2, "noise-8": 1}
counted_loops = {"filter-8": 2, "kuwahara": 4, "noise-8": 1}

amd_branch = re.compile(r"^\s*(s_branch|s_cbranch_\w+)\s+(\w+)")
amd_label = re.compile(r"^(\w+):\s*$")
amd_encoding = {"rga": re.compile(r"//\s*[0-9A-F]+:\s*([0-9A-F ]+)$"),
                "radv": re.compile(r";\s*([0-9a-f ]+)$")}
amd_indirect = re.compile(r"^\s*(v_movrel\w*|s_movrel\w*|s_set_gpr_idx_on)")
amd_scratch = re.compile(r"^\s*scratch_(load|store)")
amd_select = re.compile(r"^\s*v_cndmask")
intel_select = re.compile(r"^(\(\S+\))?\s+c?sel ")


def main():
    records = rga_records() + mesa_records()
    os.makedirs("results", exist_ok=True)
    with open("gen/results.json", "w") as f:
        json.dump(records, f, indent=1)
    targets = sorted({r["target"] for r in records}, key=target_order)
    for target in targets:
        with open(f"results/{target}.md", "w") as f:
            f.write(table(target, [r for r in records if r["target"] == target]))
    with open("results/summary.md", "w") as f:
        for target in targets:
            f.write(f"### {target}\n\n")
            target_records = [r for r in records if r["target"] == target]
            f.write(summary_table(target, target_records) + "\n")
        f.write("### Longer loops\n\n" + limits_table(records, targets))
    print(checks(records, targets))


def target_order(target):
    order = ["rga-gfx1100", "rga-gfx1201", "radv-polaris10", "radv-navi21", "radv-navi31",
             "radv-gfx1201", "anv-skl", "anv-tgl", "anv-dg2", "anv-bmg"]
    return order.index(target) if target in order else len(order)


def rga_records():
    records = []
    for d in sorted(glob.glob("gen/rga/*/*/*")):
        target, gen, name = d.split("/")[-3:]
        isa_file = glob.glob(f"{d}/*_isa_comp.txt")
        if not isa_file:
            continue
        with open(isa_file[0]) as f:
            lines = f.read().splitlines()
        with open(glob.glob(f"{d}/*_stats_comp.csv")[0]) as f:
            header, row = [line.strip().split(",") for line in f.readlines()[:2]]
        stats = dict(zip(header, row))
        rec = record(f"rga-{target}", gen, name)
        rec.update(amd_code(lines, "rga"))
        rec.update(vgprs=int(stats["USED_VGPRs"]), sgprs=int(stats["USED_SGPRs"]),
                   scratch=int(stats["SCRATCH_MEM"]), bytes=int(stats["ISA_SIZE"]))
        records.append(rec)
    return records


def mesa_records():
    records = []
    for d in sorted(glob.glob("gen/mesa/*/*/*")):
        target, gen, name = d.split("/")[-3:]
        stats = read_stats(f"{d}/stats.txt")
        if not stats:
            continue
        rec = record(target, gen, name)
        rec["driver"] = stats["driver"]
        with open(f"{d}/{stats['assembly']}") as f:
            lines = f.read().splitlines()
        if target.startswith("radv"):
            with open(f"{d}/{stats['nir']}") as f:
                rec["nir_loops"] = len(re.findall(r"^\s*(?:con |div )?loop\b", f.read(), re.M))
            rec.update(amd_code(lines, "radv"))
            rec.update(vgprs=int(stats["VGPRs"]), sgprs=int(stats["SGPRs"]),
                       scratch=int(stats["Scratch size"]), bytes=int(stats["Code size"]),
                       instructions=int(stats["Instructions"]),
                       latency=int(stats["Latency"]),
                       throughput=int(stats["Inverse Throughput"]))
        else:
            rec.update(intel_code(lines))
            rec.update(loops=int(stats["Loops"]), instructions=int(stats["Instructions"]),
                       cycles=int(stats["Cycles"]), spills=int(stats["Spills"]),
                       fills=int(stats["Fills"]), scratch=int(stats["Scratch Memory Size"]),
                       bytes=int(stats["Code size"]), simd=stats["simd"])
        records.append(rec)
    return records


def record(target, gen, name):
    kernel, variant = name.rsplit("-", 1)
    return {"target": target, "generator": gen, "kernel": kernel, "variant": variant}


def read_stats(path):
    """@return a vkpipe statistics file as a dict, with the file names of the
    final assembly under "assembly" and of RADV's NIR under "nir", and the
    subgroup size under "simd" """
    stats = {}
    with open(path) as f:
        for line in f:
            parts = line.rstrip("\n").split("\t")
            if parts[0] == "representation" and parts[1] in ("Assembly", "GEN Assembly"):
                stats["assembly"] = os.path.basename(parts[2])
            elif parts[0] == "representation" and parts[1] == "NIR Shader(s)":
                stats["nir"] = os.path.basename(parts[2])
            elif parts[0] == "executable":
                stats["simd"] = re.search(r"subgroup (\d+)", parts[1]).group(1)
            elif len(parts) == 2:
                stats[parts[0]] = parts[1]
    return stats


def amd_code(lines, tool):
    """@return loop count, instruction counts, and a hash of the encodings,
    from AMD ISA text in RGA's or RADV's format"""
    insts, words = [], []
    for line in lines:
        label = amd_label.match(line)
        if label:
            insts.append(("label", label.group(1)))
            continue
        enc = amd_encoding[tool].search(line)
        if enc and line.startswith(("\t", " ")):
            insts.append(("inst", line.strip()))
            words.append(enc.group(1).strip().lower())
    body = [i[1] for i in insts if i[0] == "inst"]
    if tool == "radv":
        # RADV pads the code with s_code_end after s_endpgm.
        body = [i for i in body if not i.startswith("s_code_end")]
    return {
        "loops": natural_loops(insts),
        "instructions": len(body),
        "indirect": sum(1 for i in body if amd_indirect.match(i)),
        "scratch_ops": sum(1 for i in body if amd_scratch.match(i)),
        "selects": sum(1 for i in body if amd_select.match(i)),
        "hash": hashlib.sha1(" ".join(words).encode()).hexdigest()[:8],
    }


def natural_loops(insts):
    """@return the number of distinct loop headers in AMD ISA: blocks that
    are the target of a branch from a block they dominate"""
    blocks, labels, current = [], {}, None
    for kind, text in insts:
        if kind == "label":
            current = {"insts": []}
            blocks.append(current)
            labels[text] = len(blocks) - 1
            continue
        if current is None or (current["insts"] and is_terminator(current["insts"][-1])):
            current = {"insts": []}
            blocks.append(current)
        current["insts"].append(text)
    succs = []
    for i, block in enumerate(blocks):
        last = block["insts"][-1] if block["insts"] else ""
        branch = amd_branch.match(last)
        out = []
        if branch:
            out.append(labels[branch.group(2)])
        if not last.startswith(("s_branch", "s_endpgm")) and i + 1 < len(blocks):
            out.append(i + 1)
        succs.append(out)
    doms = dominators(succs)
    return len({t for s, out in enumerate(succs) for t in out if t in doms[s]})


def is_terminator(inst):
    return inst.startswith(("s_branch", "s_cbranch", "s_endpgm"))


def dominators(succs):
    """@return for each block, the set of blocks that dominate it, with
    block 0 as the entry. Unreachable blocks get an empty set."""
    n = len(succs)
    preds = [[] for _ in range(n)]
    for s, out in enumerate(succs):
        for t in out:
            preds[t].append(s)
    reachable, stack = {0}, [0]
    while stack:
        for t in succs[stack.pop()]:
            if t not in reachable:
                reachable.add(t)
                stack.append(t)
    doms = [set(reachable) for _ in range(n)]
    doms[0] = {0}
    changed = True
    while changed:
        changed = False
        for b in sorted(reachable - {0}):
            new = set.intersection(*[doms[p] for p in preds[b] if p in reachable]) | {b}
            if new != doms[b]:
                doms[b], changed = new, True
    return [doms[b] if b in reachable else set() for b in range(n)]


def intel_code(lines):
    """@return the number of indirectly addressed register operands, and a
    hash of the assembly text"""
    body = [line for line in lines[2:] if line.strip() and "ERROR:" not in line]
    return {
        "while_count": sum(1 for line in body if re.match(r"^(\(\S+\))?\s+while ", line)),
        "indirect": sum(1 for line in body if "[a0" in line),
        "selects": sum(1 for line in body if intel_select.match(line)),
        "hash": hashlib.sha1("\n".join(body).encode()).hexdigest()[:8],
    }


def counted_left(rec):
    """@return how many of the kernel's counted loops remain in the code"""
    return rec["loops"] - other_loops.get(rec["kernel"], 1)


def cell(rec, same):
    """@return a table cell: counted loops left, instructions, and the
    measures that show how arrays are indexed"""
    parts = [f"{counted_left(rec)}L", f"{rec['instructions']}i"]
    if "vgprs" in rec:
        parts.append(f"{rec['vgprs']}v")
    if "cycles" in rec:
        parts.append(f"{rec['cycles']}c")
    if "throughput" in rec:
        parts.append(f"{rec['throughput']}t")
    parts += array_notes(rec)
    text = " ".join(parts)
    return f"{text} ={same}" if same else text


def array_notes(rec):
    """@return notes on select chains, scratch memory, relative register
    moves, and spills, where the code has any"""
    notes = []
    if rec.get("selects"):
        notes.append(f"{rec['selects']} sel")
    if rec.get("scratch"):
        notes.append(f"scratch {rec['scratch']}")
    if rec.get("indirect"):
        notes.append(f"{rec['indirect']} ind")
    if rec.get("spills") or rec.get("fills"):
        notes.append(f"spill {rec['spills']}/{rec['fills']}")
    return notes


def table(target, records):
    by_key = {(r["generator"], r["kernel"], r["variant"]): r for r in records}
    first = records[0]
    lines = [f"# {target}", ""]
    if "driver" in first:
        lines += [f"Driver: {first['driver']}", ""]
    lines += [legend(target), "",
              "| kernel | generator | " + " | ".join(variants) + " |",
              "| --- | --- |" + " --- |" * len(variants)]
    for kernel in kernels + probes:
        for gen in generators:
            row = [by_key.get((gen, kernel, v)) for v in variants]
            if not any(row):
                continue
            cells = []
            for v, rec in zip(variants, row):
                if not rec:
                    cells.append("")
                    continue
                same = [w[0] for w, other in zip(variants, row)
                        if other and other is not rec and variants.index(w) < variants.index(v)
                        and other["hash"] == rec["hash"]]
                cells.append(cell(rec, same[0] if same else ""))
            lines.append(f"| {kernel} | {gen} | " + " | ".join(cells) + " |")
    return "\n".join(lines) + "\n"


def legend(target):
    text = ("Each cell gives the counted loops left in the machine code (L), "
            "the instruction count (i)")
    if target.startswith("rga"):
        text += ", and the VGPRs used (v)"
    if target.startswith("radv"):
        text += ", the VGPRs used (v), and ACO's estimate of inverse throughput in cycles (t)"
    if target.startswith("anv"):
        text += ", and the compiler's cycle estimate (c)"
    text += (". sel counts select instructions (v_cndmask, sel, or csel). A loop "
             "that indexes an array in registers compares the index with each "
             "element's position and selects, so it has many. scratch is "
             "scratch memory in bytes, ind counts relative register moves "
             "(AMD) or indirectly addressed operands (Intel), and spill gives "
             "spills and fills. \"=l\" means the code is identical to the "
             "column whose name starts with l, \"=u\" to unroll, and so on.")
    return text


def summary_table(target, records):
    """@return a compact table for the README: instructions for Tint's and
    naga's loop and `let` versions, and Tint's DontUnroll version"""
    by_key = {(r["generator"], r["kernel"], r["variant"]): r for r in records}
    lines = [f"| kernel | Tint loop | Tint `let` | naga loop | naga `let` | Tint DontUnroll |",
             "| --- | --: | --: | --: | --: | --: |"]
    for kernel in kernels:
        cells = []
        for gen, variant in [("tint", "loop"), ("tint", "let"), ("naga", "loop"),
                             ("naga", "let"), ("tint", "dontunroll")]:
            rec = by_key[(gen, kernel, variant)]
            notes = [str(rec["instructions"])]
            if variant == "loop" and rec["hash"] == by_key[(gen, kernel, "let")]["hash"]:
                notes.append("same")
            if counted_left(rec):
                notes.append(f"{counted_left(rec)} loop{'s' if counted_left(rec) > 1 else ''}")
            notes += [n for n in array_notes(rec) if not n.startswith("spill")]
            if rec.get("spills"):
                notes.append("spills")
            cells.append(", ".join(notes))
        lines.append(f"| {kernel} | " + " | ".join(cells) + " |")
    return "\n".join(lines) + "\n"


def limits_table(records, targets):
    """@return a table of the counted loops left in array-64 and array-256,
    as loop / Unroll / DontUnroll, for Tint's and naga's SPIR-V"""
    by_key = {(r["target"], r["generator"], r["kernel"], r["variant"]): r for r in records}
    cols = [(k, g) for k in probes for g in ["tint", "naga"]]
    lines = ["| target | " + " | ".join(f"{k} {g}" for k, g in cols) + " |",
             "| --- |" + " --- |" * len(cols)]
    for target in targets:
        cells = []
        for kernel, gen in cols:
            recs = [by_key.get((target, gen, kernel, v)) for v in ["loop", "unroll", "dontunroll"]]
            cells.append(" / ".join(str(counted_left(r)) if r else "-" for r in recs))
        lines.append(f"| {target} | " + " | ".join(cells) + " |")
    return "\n".join(lines) + "\n"


def checks(records, targets):
    """@return a line per target and generator, counting the kernels where
    the Unroll hint left the code unchanged, where DontUnroll kept every
    counted loop, where the loop version has no counted loop left, and where
    it is identical to the `let` version"""
    out = []
    for target in targets:
        for gen in generators:
            recs = {(r["kernel"], r["variant"]): r for r in records
                    if r["target"] == target and r["generator"] == gen}
            ks = [k for k in kernels if (k, "loop") in recs]
            unroll_same = sum(recs[k, "unroll"]["hash"] == recs[k, "loop"]["hash"] for k in ks)
            kept = sum(counted_left(recs[k, "dontunroll"]) == counted_loops.get(k, 2) for k in ks)
            unrolled = sum(counted_left(recs[k, "loop"]) == 0 for k in ks)
            let_same = sum(recs[k, "let"]["hash"] == recs[k, "loop"]["hash"] for k in ks)
            out.append(f"{target} {gen}: of {len(ks)} kernels, loop unrolled {unrolled}, "
                       f"Unroll unchanged {unroll_same}, DontUnroll kept all {kept}, "
                       f"loop = let {let_same}")
        hashes = {(r["generator"], r["kernel"], r["variant"]): r["hash"]
                  for r in records if r["target"] == target}
        pairs = [(k, h) for k, h in hashes.items() if k[0] == "tint-noreconv"]
        same = sum(h == hashes.get(("tint",) + k[1:]) for k, h in pairs)
        out.append(f"{target}: maximal reconvergence changed the code of "
                   f"{len(pairs) - same} of {len(pairs)} Tint modules")
    radv = [r for r in records if "nir_loops" in r]
    anv = [r for r in records if "while_count" in r]
    out.append(f"RADV: the loop count from the ISA matches the loops in NIR for "
               f"{sum(r['loops'] == r['nir_loops'] for r in radv)} of {len(radv)} modules")
    out.append(f"ANV: the Loops statistic matches the while instructions for "
               f"{sum(r['loops'] == r['while_count'] for r in anv)} of {len(anv)} modules")
    return "\n".join(out)


if __name__ == "__main__":
    main()
