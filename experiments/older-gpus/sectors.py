"""Writes copies of the Kuwahara kernel (experiments/kuwahara, commit 34c1fdf,
hinted-inner variant) whose innermost sector loop runs K iterations rather
than 8, for K = 2, 4, 6, and 8, and a manifest for crosscompile.py.
usage: python3 -I sectors.py   (writes out/sectors/ next to this file)

Each K gets three variants: the loop hinted with unroll(full), the loop with
unroll(disable), and the loop expanded by hand into K blocks that each set
k. If the hint unrolls the loop, the hinted code grows with K about as fast
as the expanded code, while the disabled loop's code stays the same size.
The kernels compute something else for K < 8, which doesn't matter because
they are only compiled. The output keeps the source's Blender license
header, and git ignores it.
"""
import json, os, re

here = os.path.dirname(os.path.abspath(__file__))
source = os.path.join(here, "..", "kuwahara", "34c1fdf", "hinted-inner.metal")
loopHead = "#pragma clang loop unroll(full)\n      for (int k = 0; k < 8 /* number_of_sectors */; k++) {"


def main():
    with open(source) as f:
        src = f.read()
    assert src.count(loopHead) == 1, "the inner sector loop changed in " + source
    start = src.index(loopHead)
    end = closingBrace(src, start + len(loopHead) - 1)
    body = src[start + len(loopHead):end]
    out = os.path.join(here, "out", "sectors")
    os.makedirs(out, exist_ok=True)
    variants = []
    for k in (2, 4, 6, 8):
        head = loopHead.replace("k < 8", f"k < {k}")
        loops = {
            "hinted": head + body + "}",
            "disabled": head.replace("unroll(full)", "unroll(disable)") + body + "}",
            "manual": "".join(f"{{ const int k = {i};{body}}}" for i in range(k)),
        }
        for name, loop in loops.items():
            file = f"{name}-{k}.metal"
            with open(os.path.join(out, file), "w") as f:
                f.write(src[:start] + loop + src[end + 1:])
            variants.append({"name": f"{name}-{k}", "source": file, "languageVersion": "2.2"})
    manifest = {"threads": [1], "threadgroup": [1], "entry": "kuwahara_anisotropic",
                "resources": [], "variants": variants}
    with open(os.path.join(out, "sectors.json"), "w") as f:
        json.dump(manifest, f, indent=1)


def closingBrace(s, open):
    """@return the index of the brace that closes the one at `open`."""
    depth = 0
    for m in re.finditer(r"[{}]", s[open:]):
        depth += 1 if m.group() == "{" else -1
        if depth == 0:
            return open + m.start()
    raise ValueError("unbalanced braces")


if __name__ == "__main__":
    main()
