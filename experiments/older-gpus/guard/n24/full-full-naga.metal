#include <metal_stdlib>
using namespace metal;
constant int N = 24;
kernel void k(device const float4* in [[buffer(0)]], device float4* out [[buffer(1)]], constant uint& steps [[buffer(2)]], uint id [[thread_position_in_grid]]) {
  float w[N]; float4 c[N];
  { int i = 0; uint2 lb = uint2(4294967295u); bool first = true;
#pragma clang loop unroll(full)
while (true) { if (metal::all(lb == uint2(0u))) { break; } lb -= uint2(lb.y == 0u, 1u); if (!first) { i = as_type<int>(as_type<uint>(i) + 1u); } first = false; if (!(i < N)) { break; } { w[i] = 0; c[i] = float4(0); } } }
  for (uint s = 0; s < steps; s++) {
    float4 v = in[(id + s) & 0xffff];
    { int i = 0; uint2 lb = uint2(4294967295u); bool first = true;
#pragma clang loop unroll(full)
while (true) { if (metal::all(lb == uint2(0u))) { break; } lb -= uint2(lb.y == 0u, 1u); if (!first) { i = as_type<int>(as_type<uint>(i) + 1u); } first = false; if (!(i < N)) { break; } { float q = v.x * float(i) + v.y; w[i] += q * q; c[i] += v * q; c[(i + N/2) % N] += v.yxwz * w[i]; } } }
  }
  float4 r = float4(0);
  { int i = 0; uint2 lb = uint2(4294967295u); bool first = true;
#pragma clang loop unroll(full)
while (true) { if (metal::all(lb == uint2(0u))) { break; } lb -= uint2(lb.y == 0u, 1u); if (!first) { i = as_type<int>(as_type<uint>(i) + 1u); } first = false; if (!(i < N)) { break; } { r += c[i] / max(w[i], 1e-5f); } } }
  out[id] = r;
}