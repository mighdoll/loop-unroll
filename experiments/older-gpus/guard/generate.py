"""Writes the loop guard kernels and a harness manifest for each iteration
count given, as harness/examples/guard/Generate.swift does for 8, 16, and 32.
usage: python3 generate.py N...   (run from any directory; writes next to this
file)

The templates are copied from Generate.swift, so that the MSL for 8, 16, and 32
matches harness/examples/guard byte for byte. A variant name is main loop :
init and sum loops : loop guard.
"""
import os, sys
from string import Template

body = "{ float q = v.x * float(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N/2) % N] += v.yxwz * w[i]; }"

guards = {
    "naga": "{ int i = 0; uint2 lb = uint2(4294967295u); bool first = true;\n${hint}while (true) { if (metal::all(lb == uint2(0u))) { break; } lb -= uint2(lb.y == 0u, 1u); if (!first) { i = as_type<int>(as_type<uint>(i) + 1u); } first = false; if (!(i < N)) { break; } ${body} } }",
    "tint": "{ int i = 0;\n${hint}while (true) { if (i < N) { } else { break; } ${body} { i = as_type<int>(as_type<uint>(i) + as_type<uint>(1)); } } }",
    "none": "${hint}for (int i = 0; i < N; i++) ${body}",
}

src = """#include <metal_stdlib>
using namespace metal;
constant int N = $n;
kernel void k(device const float4* in [[buffer(0)]], device float4* out [[buffer(1)]], constant uint& steps [[buffer(2)]], uint id [[thread_position_in_grid]]) {
  float w[N]; float4 c[N];
  $init
  for (uint s = 0; s < steps; s++) {
    float4 v = in[(id + s) & 0xffff];
    $main
  }
  float4 r = float4(0);
  $sum
  out[id] = r;
}"""

variants = [
    "rolled:rolled:none", "full:rolled:none", "full:full:none",
    "manual:manual:none", "rolled:rolled:tint", "full:full:tint",
    "rolled:rolled:naga", "full:full:naga",
]

# as in Generate.swift, apart from the iteration count
manifest = """{
  "threads": [262144],
  "threadgroup": [64],
  "entry": "k",
  "tolerance": { "rel": 1e-5 },
  "resources": [
    { "name": "in", "buffer": "f32", "count": 262144, "binding": 0, "random": { "seed": 1 } },
    { "name": "out", "buffer": "f32", "count": 1048576, "binding": 1, "output": true },
    { "name": "steps", "buffer": "u32", "values": [256], "binding": 2 }
  ],
  "variants": [
$variants
  ]
}
"""


def loop(n, style, guard, b):
    """@return MSL for one loop: rolled, hinted with unroll(full), or manual."""
    if style == "manual":
        return "\n".join(f"{{ const int i = {k}; {b} }}" for k in range(n))
    hint = "#pragma clang loop unroll(full)\n" if style == "full" else ""
    return Template(guards[guard]).substitute(hint=hint, body=b)


def kernel(n, variant):
    main, other, guard = variant.split(":")
    return Template(src).substitute(
        n=n,
        init=loop(n, other, guard, "{ w[i] = 0; c[i] = float4(0); }"),
        main=loop(n, main, guard, body),
        sum=loop(n, other, guard, "{ r += c[i] / max(w[i], 1e-5f); }"),
    )


def write(n, here):
    os.makedirs(os.path.join(here, f"n{n}"), exist_ok=True)
    for v in variants:
        with open(os.path.join(here, f"n{n}", v.replace(":", "-") + ".metal"), "w") as f:
            f.write(kernel(n, v))
    vs = ",\n".join(
        f'    {{ "name": "{v}", "source": "n{n}/{v.replace(":", "-")}.metal" }}' for v in variants
    )
    with open(os.path.join(here, f"guard-{n}.json"), "w") as f:
        f.write(Template(manifest).substitute(variants=vs))


if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    for n in map(int, sys.argv[1:]):
        write(n, os.path.dirname(os.path.abspath(__file__)))
