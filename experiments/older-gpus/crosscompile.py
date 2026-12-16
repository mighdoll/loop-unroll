#!/usr/bin/env -S python3 -I
"""Compiles Metal kernels offline for several Apple GPU architectures, and
reports each one's native code size and hash, the loops left in its AIR, and,
for G13 (M1) code, instruction counts from dougallj/applegpu's disassembler.

usage: crosscompile.py [options] KERNEL...

KERNEL is a harness manifest (.json), whose variants are compiled with their
names, entry points, mathMode, and languageVersion, or a .metal file. Append
:ENTRY to a .metal file to pick the entry point. Without it, the file's only
kernel is used.

options:
  --arch ARCH       architecture to compile for, such as g16g or applegpu_g16g.
                    Repeatable. Default: the M1 to M5 Mac architectures.
  --macos VERSION   deployment target, such as 15.0, or default for the
                    tools' own default. Repeatable, and each target is a
                    separate run. Default: default. The toolchain picks its
                    back end by target (see README.md).
  --applegpu DIR    a clone of https://github.com/dougallj/applegpu, to
                    disassemble G13 code
  --runtime-check   also compile each kernel at run time with the harness, from
                    MSL and from the offline .metallib, and compare with
                    metal-tt's code for this machine's architecture, for the
                    default target
  --out DIR         build directory (default: out/ next to this script)
  --json PATH       full results (default: OUT/results.json)
  -j N              parallel metal-tt jobs (default 4)
"""
import contextlib, hashlib, io, json, os, re, struct, subprocess, sys
from concurrent.futures import ThreadPoolExecutor

here = os.path.dirname(os.path.abspath(__file__))
macArchs = "g13g g13s g13d g14g g14s g14d g15g g15s g15d g16g g16s g17g g17s g17d".split()
harnessBin = os.path.join(here, "..", "..", "harness", "build", "harness")

# applegpu mnemonics by category. Branch targets are parsed from the operands.
floatOps = {"fadd16", "fadd32", "fmul16", "fmul32", "fmadd16", "fmadd32", "rcp", "rsqrt",
            "rsqrt_special", "exp2", "log2", "sin_pt_1", "sin_pt_2", "floor", "ceil", "trunc", "rint"}
cmpselOps = {"icmpsel", "fcmpsel"}
stackOps = {"stack_load", "stack_store"}


def main(argv):
    o = parseArgs(argv)
    kernels = [k for a in o["kernels"] for k in expandKernel(a)]
    os.makedirs(o["out"], exist_ok=True)
    runs = [compileTarget(t, kernels, o) for t in o["targets"]]
    if o["runtimeCheck"]:
        runtimeCheck(kernels, runs[o["targets"].index(None)], o)
    if o["applegpu"]:
        for run in runs:
            disassembleG13(run, o["applegpu"])
    for run in runs:
        printRun(run)
    with open(o["json"], "w") as f:
        json.dump({"toolchain": toolchainVersion(), "sdk": sdkVersion(), "os": osVersion(),
                   "kernels": kernels, "runs": runs}, f, indent=1)
    print(f"wrote {o['json']}", file=sys.stderr)


def parseArgs(argv):
    o = {"archs": [], "targets": [], "applegpu": None, "runtimeCheck": False,
         "out": os.path.join(here, "out"), "json": None, "jobs": 4, "kernels": []}
    it = iter(argv)
    for a in it:
        if a == "--arch": o["archs"].append(archName(next(it)))
        elif a == "--macos": o["targets"].append(None if (v := next(it)) == "default" else v)
        elif a == "--applegpu": o["applegpu"] = os.path.abspath(next(it))
        elif a == "--runtime-check": o["runtimeCheck"] = True
        elif a == "--out": o["out"] = os.path.abspath(next(it))
        elif a == "--json": o["json"] = os.path.abspath(next(it))
        elif a == "-j": o["jobs"] = int(next(it))
        elif a.startswith("-"): sys.exit(f"unknown option {a}\n{__doc__}")
        else: o["kernels"].append(a)
    if not o["kernels"]:
        sys.exit(__doc__)
    o["archs"] = o["archs"] or [archName(a) for a in macArchs]
    o["targets"] = o["targets"] or [None]  # None: no flag, so each tool uses its default
    if o["runtimeCheck"] and None not in o["targets"]:
        sys.exit("--runtime-check compares with the default target, so add --macos default")
    o["json"] = o["json"] or os.path.join(o["out"], "results.json")
    return o


def archName(a):
    return a if a.startswith("applegpu_") else "applegpu_" + a


def expandKernel(arg):
    """@return the kernels an argument names: one per variant of a harness
    manifest, or the one .metal file, as dicts of label, source, entry, and
    compile options."""
    if arg.endswith(".json"):
        with open(arg) as f:
            m = json.load(f)
        base = os.path.dirname(os.path.abspath(arg))
        stem = os.path.splitext(os.path.basename(arg))[0]
        return [{"label": f"{stem}/{v['name']}", "source": os.path.join(base, v["source"]),
                 "entry": v.get("entry") or m.get("entry"), "mathMode": v.get("mathMode"),
                 "languageVersion": v.get("languageVersion")} for v in m["variants"]]
    path, _, entry = arg.partition(":") if re.search(r"\.metal(lib)?:", arg) else (arg, "", "")
    path = os.path.abspath(path)
    label = os.path.basename(os.path.dirname(path)) + "/" + os.path.splitext(os.path.basename(path))[0]
    label += f":{entry}" if entry else ""
    return [{"label": label, "source": path, "entry": entry or None, "mathMode": None, "languageVersion": None}]


def compileTarget(target, kernels, o):
    """Builds every kernel for one deployment target, and translates each to
    native code for every requested architecture the target supports.
    @return the run: target, architectures, and per kernel results."""
    version = target or sdkVersion()  # metal-tt defaults to the SDK version
    supported = set(sh("xcrun", "metal-config", "--native-archs-supported=macos", version).split())
    archs = [a for a in o["archs"] if a in supported]
    if o["runtimeCheck"] and target is None and localArch() not in archs:
        archs.append(localArch())
    skipped = [a for a in o["archs"] if a not in supported]
    if skipped:
        print(f"macOS {version}: skipping {' '.join(skipped)}, not supported for this target", file=sys.stderr)
    tdir = os.path.join(o["out"], "macos-" + (target or "default"))
    results = [buildAir(k, os.path.join(tdir, fileName(k["label"])), target) for k in kernels]
    jobs = [(r, a) for r in results for a in archs]
    with ThreadPoolExecutor(o["jobs"]) as pool:
        codes = list(pool.map(lambda j: translate(j[0], j[1], target), jobs))
    for (r, a), c in zip(jobs, codes):
        r["code"][a] = c
    return {"macos": target or "default", "archs": archs, "results": results}


def buildAir(k, dir, target):
    """Compiles a kernel's MSL to AIR and a .metallib, and reads the loops left
    in the AIR. A .metallib source is used as it is, without AIR."""
    os.makedirs(dir, exist_ok=True)
    r = {"label": k["label"], "dir": dir, "code": {}, "air": None}
    lib = os.path.join(dir, "k.metallib")
    if k["source"].endswith(".metallib"):
        subprocess.run(["cp", k["source"], lib], check=True)
    else:
        air, ll = os.path.join(dir, "k.air"), os.path.join(dir, "k.ll")
        sh("xcrun", "-sdk", "macosx", "metal", "-c", *frontFlags(k, target), k["source"], "-o", air)
        sh("xcrun", "-sdk", "macosx", "metallib", air, "-o", lib)
        sh("xcrun", "-sdk", "macosx", "metal-opt", "-S", air, "-o", ll)
        with open(ll) as f:
            text = f.read()
        r["entry"] = k["entry"] or onlyKernel(text, k["label"])
        r["air"] = airLoops(text, r["entry"])
    r["entry"] = r.get("entry") or k["entry"]
    if not r["entry"]:
        sys.exit(f"{k['label']}: give an entry point for a .metallib")
    with open(os.path.join(dir, "k.mtlp-json"), "w") as f:
        json.dump({"pipelines": {"compute_pipelines": [{"compute_function": r["entry"]}]}}, f)
    return r


def frontFlags(k, target):
    """@return metal flags matching the harness's runtime compile options."""
    # The runtime MSL compiler keeps LLVM value names, and the back end's
    # code can depend on them. Without this flag, 13 of the 15 Kuwahara
    # kernels get native code of the same size but different bytes.
    flags = ["-fno-discard-value-names"]
    flags += [f"-mmacosx-version-min={target}"] if target else []
    if k.get("mathMode"):
        flags.append(f"-fmetal-math-mode={k['mathMode']}")
    if v := k.get("languageVersion"):  # -std takes macos-metal2.4 and earlier, then metal3.0
        flags.append(f"-std={'macos-' if int(v.split('.')[0]) < 3 else ''}metal{v}")
    return flags


def translate(r, arch, target):
    """Runs metal-tt for one architecture. @return native code size and SHA-1."""
    out = os.path.join(r["dir"], arch.removeprefix("applegpu_"))
    tflags = ["-macos-version-min", target] if target else []
    sh("xcrun", "-sdk", "macosx", "metal-tt", "-arch", arch, *tflags, "-o", out + ".gpubin",
       os.path.join(r["dir"], "k.mtlp-json"), os.path.join(r["dir"], "k.metallib"))
    with open(out + ".gpubin", "rb") as f:
        code = nativeCode(f.read())
    with open(out + ".bin", "wb") as f:
        f.write(code)
    return {"bytes": len(code), "sha1": hashlib.sha1(code).hexdigest(), "file": out + ".bin"}


def airLoops(ll, entry):
    """@return how many loops the entry function's AIR still has, and how many
    carry each llvm.loop.unroll hint. A loop is a distinct !llvm.loop node on a
    branch. Loops in functions the entry calls are not counted."""
    nodes = dict(re.findall(r"^(![0-9]+) = (?:distinct )?!\{(.*)\}$", ll, re.M))
    body = re.search(rf"^define [^\n]*@{re.escape(entry)}\(.*?^\}}", ll, re.M | re.S)
    if not body:
        sys.exit(f"no function {entry} in the AIR")
    loops = set(re.findall(r"!llvm\.loop (![0-9]+)", body.group(0)))
    hints = {}
    for l in loops:
        for op in re.findall(r"![0-9]+", nodes.get(l, "")):
            m = re.match(r'!"(llvm\.loop\.unroll\.[a-z.]+)"', nodes.get(op, ""))
            if m:
                hints[m.group(1)] = hints.get(m.group(1), 0) + 1
    return {"loops": len(loops), "hints": hints}


def onlyKernel(ll, label):
    """@return the name of the AIR module's only kernel, from !air.kernel."""
    m = re.search(r"^!air\.kernel = !\{(.*)\}$", ll, re.M)
    ids = re.findall(r"![0-9]+", m.group(1)) if m else []
    names = [re.search(r"@([\w$.]+)", re.search(rf"^{i} = .*$", ll, re.M).group(0)).group(1) for i in ids]
    if len(names) != 1:
        sys.exit(f"{label}: give an entry point, the kernels are {names}")
    return names[0]


def nativeCode(b):
    """@return the GPU instructions in metal-tt's output: the __text section
    of a Mach-O nested in the __compute section, as the harness reads them
    from a binary archive."""
    for s in slices(b):
        for name, d in sections(s):
            if name == "__compute":
                texts = [t for n, t in sections(d) if n == "__text"]
                if texts:
                    return texts[-1]
    raise ValueError("no GPU code found")


def slices(b):
    """@return each architecture slice of a fat binary, or [b] for a thin one."""
    for e in "><":
        if struct.unpack_from(e + "I", b, 0)[0] in (0xCAFEBABE, 0xCBFEBABE):
            entries = [struct.unpack_from(e + "5I", b, 8 + 20 * i) for i in range(struct.unpack_from(e + "I", b, 4)[0])]
            return [b[off:off + size] for _, _, off, size, _ in entries]
    return [b]


def sections(b):
    """@return (section name, bytes) for each section of a 64 bit Mach-O."""
    out, p = [], 32
    for _ in range(struct.unpack_from("<I", b, 16)[0]):
        cmd, size = struct.unpack_from("<II", b, p)
        if cmd == 0x19:  # LC_SEGMENT_64
            for j in range(struct.unpack_from("<I", b, p + 64)[0]):
                q = p + 72 + 80 * j
                _, n, off = struct.unpack_from("<QQI", b, q + 32)
                out.append((b[q:q + 16].rstrip(b"\0").decode(), b[off:off + n]))
        p += size
    return out


def runtimeCheck(kernels, run, o):
    """Compiles each kernel at run time with the harness (--code-only, so
    nothing runs on the GPU), once from its MSL and once from the offline
    .metallib, and records whether both match metal-tt's code for this
    machine's architecture."""
    arch, variants = localArch(), []
    for k, r in zip(kernels, run["results"]):
        opts = {x: k[x] for x in ("mathMode", "languageVersion") if k.get(x)}
        variants.append({"name": r["label"] + ":msl", "source": k["source"], "entry": r["entry"], **opts})
        variants.append({"name": r["label"] + ":metallib", "source": os.path.join(r["dir"], "k.metallib"), "entry": r["entry"]})
    manifest = os.path.join(o["out"], "runtime.json")
    with open(manifest, "w") as f:
        json.dump({"threads": [1], "threadgroup": [1], "resources": [], "variants": variants}, f, indent=1)
    out = os.path.join(o["out"], "runtime.results.json")
    sh(harnessBin, "--code-only", "--json", out, manifest)
    with open(out) as f:
        byName = {v["name"]: v["codeSha1"] for v in json.load(f)["variants"]}
    for r in run["results"]:
        tt = r["code"][arch]["sha1"]
        r["runtime"] = {"arch": arch, "msl": byName[r["label"] + ":msl"], "metallib": byName[r["label"] + ":metallib"]}
        r["runtime"]["matches"] = r["runtime"]["msl"] == tt == r["runtime"]["metallib"]


def disassembleG13(run, applegpu):
    """Disassembles each distinct G13 code with applegpu and counts backward
    branches, compare/select, float, and stack instructions. Code for another
    architecture that is byte-identical gets the same counts."""
    sys.path.insert(0, applegpu)
    import disassemble  # applegpu's, from the clone

    disassemble.STOP_ON_STOP = False  # decode every byte, to count what fails
    for r in run["results"]:
        counts = {}
        for a, c in r["code"].items():
            if a.startswith("applegpu_g13") and c["sha1"] not in counts:
                with open(c["file"], "rb") as f:
                    counts[c["sha1"]] = instructionCounts(disassemble, f.read())
        for c in r["code"].values():
            if c["sha1"] in counts:
                c["g13"] = counts[c["sha1"]]


def instructionCounts(disassemble, code):
    """@return instruction counts by category and by mnemonic for G13 code. A
    backward branch is a jump to its own address or an earlier one, so each
    loop left in the code has at least one."""
    buf = io.StringIO()
    with contextlib.redirect_stdout(buf):
        disassemble.disassemble(code)
    ops, back, failed = {}, 0, 0
    for line in buf.getvalue().splitlines():
        m = re.match(r"\s*([0-9a-f]+): [0-9a-f]+\s+(\S+)(.*)", line)
        if not m:
            continue
        pc, op, rest = int(m.group(1), 16), m.group(2), m.group(3)
        if op == "<disassembly":
            failed += 1
            continue
        ops[op] = ops.get(op, 0) + 1
        target = re.search(r"0x([0-9a-f]+)\s*$", rest, re.I)
        if (op.startswith("jmp_") or op == "call") and target and int(target.group(1), 16) <= pc:
            back += 1
    total = sum(ops.values())
    count = lambda names: sum(n for op, n in ops.items() if op in names)
    return {"backBranches": back, "cmpsel": count(cmpselOps), "float": count(floatOps),
            "stack": count(stackOps), "instructions": total, "undecoded": failed, "ops": ops}


def printRun(run):
    """Prints a size table and a hash table with one column per group of
    architectures whose code is identical for every kernel, then the G13
    instruction counts."""
    groups = archGroups(run)
    names = ["=".join(a.removeprefix("applegpu_") for a in g) for g in groups]
    width = max(len(r["label"]) for r in run["results"])
    print(f"\nmacOS {run['macos']}")
    print("columns: " + "  ".join(f"[{i}] {n}" for i, n in enumerate(names)))
    head = f"{'AIR loops':>9}  " + "  ".join(f"{f'[{i}]':>8}" for i in range(len(groups)))
    for kind in ("bytes", "hash"):
        print(f"\n{'code ' + kind:<{width}}  {head}")
        for r in run["results"]:
            cells = [r["code"][g[0]]["bytes"] if kind == "bytes" else r["code"][g[0]]["sha1"][:8] for g in groups]
            print(f"{r['label']:<{width}}  {airCell(r['air']):>9}  " + "  ".join(f"{c:>8}" for c in cells))
    g13 = [(r, c) for r in run["results"] for a, c in r["code"].items() if a.startswith("applegpu_g13") and "g13" in c]
    if g13:
        print(f"\n{'G13 code':<{width + 10}} back-br  cmpsel  float  stack  instrs  undecoded")
        seen = set()
        for r, c in g13:
            if (r["label"], c["sha1"]) in seen:
                continue
            seen.add((r["label"], c["sha1"]))
            n = c["g13"]
            print(f"{r['label']:<{width}} {c['sha1'][:8]} {n['backBranches']:>7} {n['cmpsel']:>7} {n['float']:>6} "
                  f"{n['stack']:>6} {n['instructions']:>7} {n['undecoded']:>10}")
    rt = [r for r in run["results"] if "runtime" in r]
    if rt:
        bad = [r["label"] for r in rt if not r["runtime"]["matches"]]
        print(f"\nruntime check on {rt[0]['runtime']['arch']}: {len(rt) - len(bad)} of {len(rt)} kernels match"
              + (f", mismatches: {' '.join(bad)}" if bad else ""))


def archGroups(run):
    """@return the architectures grouped so that each group's code is
    identical for every kernel, in the order given."""
    groups = []
    for a in run["archs"]:
        key = [r["code"][a]["sha1"] for r in run["results"]]
        for g in groups:
            if [r["code"][g[0]]["sha1"] for r in run["results"]] == key:
                g.append(a)
                break
        else:
            groups.append([a])
    return groups


def airCell(air):
    """@return loops in the AIR, with the unroll(full) count after a slash."""
    if air is None:
        return "-"
    return f"{air['loops']}/{air['hints'].get('llvm.loop.unroll.full', 0)}"


def fileName(s):
    return re.sub(r"[^A-Za-z0-9._-]", "-", s)


def sh(*cmd):
    p = subprocess.run(cmd, capture_output=True, text=True)
    if p.returncode != 0:
        sys.exit(f"failed: {' '.join(cmd)}\n{p.stderr}")
    return p.stdout


def sdkVersion():
    return sh("xcrun", "-sdk", "macosx", "--show-sdk-version").strip()


def localArch():
    return sh("xcrun", "metal-arch", "-default").strip()


def osVersion():
    return " ".join(sh("sw_vers", f"-{k}").strip() for k in ("productVersion", "buildVersion"))


def toolchainVersion():
    return sh("xcrun", "metal", "--version").splitlines()[0]


if __name__ == "__main__":
    main(sys.argv[1:])
