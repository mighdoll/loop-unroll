// Writes the loop guard kernels from the probe (probe/GuardSweep.swift) and
// one manifest per iteration count, to reproduce the probe's results.
// Run from this directory: swift Generate.swift
//
// A variant name is main loop : init and sum loops : loop guard, as in the
// probe. A loop is rolled, hinted with unroll(full), or manually unrolled. The
// guard is none, or the loop form that Tint or naga emits.
//
// `body`, `loop`, and `src` are copied unchanged from the probe, so that the
// MSL matches it byte for byte and the native code hashes can be compared.
import Foundation

let body = "{ float q = v.x * float(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N/2) % N] += v.yxwz * w[i]; }"

func loop(_ n: Int, _ style: String, _ guardKind: String, _ body: String) -> String {
  if style == "manual" { return (0..<n).map { "{ const int i = \($0); \(body) }" }.joined(separator: "\n") }
  let hint = style == "full" ? "#pragma clang loop unroll(full)\n" : ""
  switch guardKind {
  case "naga": return "{ int i = 0; uint2 lb = uint2(4294967295u); bool first = true;\n\(hint)while (true) { if (metal::all(lb == uint2(0u))) { break; } lb -= uint2(lb.y == 0u, 1u); if (!first) { i = as_type<int>(as_type<uint>(i) + 1u); } first = false; if (!(i < N)) { break; } \(body) } }"
  case "nagaCounter": return "{ int i = 0; uint2 lb = uint2(4294967295u);\n\(hint)while (true) { if (metal::all(lb == uint2(0u))) { break; } lb -= uint2(lb.y == 0u, 1u); if (!(i < N)) { break; } \(body) i = as_type<int>(as_type<uint>(i) + 1u); } }"
  case "nagaInit": return "{ int i = 0; bool first = true;\n\(hint)while (true) { if (!first) { i = as_type<int>(as_type<uint>(i) + 1u); } first = false; if (!(i < N)) { break; } \(body) } }"
  case "tint": return "{ int i = 0;\n\(hint)while (true) { if (i < N) { } else { break; } \(body) { i = as_type<int>(as_type<uint>(i) + as_type<uint>(1)); } } }"
  case "webkit": return "{ volatile uint32_t fp = 0; if (!fp)\n\(hint)for (int i = 0; i < N; i++) { if (++fp == 4294967295u) break; \(body) } }"
  default: return "\(hint)for (int i = 0; i < N; i++) \(body)"
  }
}
func src(_ n: Int, _ variant: String) -> String {
  let p = variant.split(separator: ":").map(String.init) // main:other:guard
  let g = p[2]
  return """
#include <metal_stdlib>
using namespace metal;
constant int N = \(n);
kernel void k(device const float4* in [[buffer(0)]], device float4* out [[buffer(1)]], constant uint& steps [[buffer(2)]], uint id [[thread_position_in_grid]]) {
  float w[N]; float4 c[N];
  \(loop(n, p[1], g, "{ w[i] = 0; c[i] = float4(0); }"))
  for (uint s = 0; s < steps; s++) {
    float4 v = in[(id + s) & 0xffff];
    \(loop(n, p[0], g, body))
  }
  float4 r = float4(0);
  \(loop(n, p[1], g, "{ r += c[i] / max(w[i], 1e-5f); }"))
  out[id] = r;
}
"""
}

let variants = [
  "rolled:rolled:none", "full:rolled:none", "full:full:none",
  "manual:manual:none", "rolled:rolled:tint", "full:full:tint",
  "rolled:rolled:naga", "full:full:naga",
]

// The resources and dispatch are the probe's: 2^16 random float4 inputs from
// srand48(1), 2^18 float4 outputs, steps = 256, and 64 thread threadgroups.
// Variants differ only in the last bits of the output (fast math), hence the
// tolerance.
func manifest(_ n: Int) -> String {
  let vs = variants.map { v in
    "    { \"name\": \"\(v)\", \"source\": \"n\(n)/\(v.replacingOccurrences(of: ":", with: "-")).metal\" }"
  }
  return """
    {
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
    \(vs.joined(separator: ",\n"))
      ]
    }

    """
}

for n in [8, 16, 32] {
  let dir = "n\(n)"
  try FileManager.default.createDirectory(atPath: dir, withIntermediateDirectories: true)
  for v in variants {
    let file = v.replacingOccurrences(of: ":", with: "-") + ".metal"
    try src(n, v).write(toFile: "\(dir)/\(file)", atomically: true, encoding: .utf8)
  }
  try manifest(n).write(toFile: "guard-\(n).json", atomically: true, encoding: .utf8)
}
